/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Hevc.h"
#include "utils/Crc32.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace KODI::VIDEO::DOVI
{
namespace
{
uint32_t Checksum(ByteView data)
{
  Crc32 crc;
  crc.Compute(reinterpret_cast<const char*>(data.data()), data.size());
  return crc;
}

double Coefficient(CBitReader& reader, unsigned int precision, bool isSigned)
{
  const double integer = isSigned ? static_cast<double>(reader.ReadSE()) : reader.ReadUE();
  return integer +
         std::ldexp(static_cast<double>(reader.ReadBits(precision)), -static_cast<int>(precision));
}

struct BitRange
{
  size_t first;
  size_t end;
};

struct Piece
{
  double constant;
  unsigned int terms;
  unsigned int order;
  std::array<std::array<double, 7>, 3> coefficients;
};

struct Curve
{
  unsigned int count;
  std::array<int, 9> pivots;
  std::array<Piece, 8> pieces;
  BitRange pivotBits;
  BitRange mappingBits;

  void ReadPivots(CBitReader& reader)
  {
    pivotBits.first = reader.Position();
    count = reader.ReadUE(7) + 1;
    int pivot = 0;
    for (unsigned int i = 0; i <= count; ++i)
    {
      pivot += reader.ReadBits(10);
      pivots[i] = pivot;
    }
    pivotBits.end = reader.Position();
  }

  void ReadMapping(CBitReader& reader, unsigned int precision)
  {
    mappingBits.first = reader.Position();
    for (Piece& piece : std::span(pieces).first(count))
    {
      const bool mmr = reader.ReadUE(1) != 0;
      piece.terms = mmr ? 7 : 1;
      piece.order = (mmr ? reader.ReadBits(2) : reader.ReadUE(1)) + 1;
      if (reader.Error() || piece.order > 3)
        Invalid("Invalid RPU mapping order");
      if (!mmr && piece.order == 1 && reader.ReadBits(1))
        Unsupported("Interpolated RPU mapping");
      piece.constant = Coefficient(reader, precision, true);
      for (auto& row : std::span(piece.coefficients).first(piece.order))
        for (auto& coefficient : std::span(row).first(piece.terms))
          coefficient = Coefficient(reader, precision, true);
    }
    mappingBits.end = reader.Position();
  }

  double Evaluate(size_t component, double y, double u, double v) const
  {
    std::array values{y, u, v, y * u, y * v, u * v, y * u * v};
    const double input = values[component];
    const auto first = pivots.begin() + 1;
    const auto end = std::upper_bound(first, pivots.begin() + count, input * 1024);
    const Piece& piece = pieces[end - first];
    if (piece.terms == 1)
      values[0] = std::clamp(input, pivots[0] / 1024.0, pivots[count] / 1024.0);

    double result = piece.constant;
    for (unsigned int j = 0; j < piece.terms; ++j)
    {
      double power = 1;
      for (unsigned int i = 0; i < piece.order; ++i)
      {
        power *= values[j];
        result += piece.coefficients[i][j] * power;
      }
    }
    return std::clamp(result, 0.0, 1.0);
  }

  double ChromaSlope(size_t component, double y) const
  {
    constexpr double STEP = 1.0 / 32;
    const double u = component == 1 ? STEP : 0;
    const double v = component == 2 ? STEP : 0;
    return (Evaluate(component, y, 0.5 + u, 0.5 + v) - Evaluate(component, y, 0.5 - u, 0.5 - v)) /
           (2 * STEP);
  }
};

Weight Quantize(double base, double residual, double center, bool identity)
{
  const int w0 = static_cast<int>(std::nearbyint(base));
  // The two prediction offsets must be able to center the enhancement signal.
  const int w1 =
      std::min(static_cast<int>(std::nearbyint(residual)), 128 + static_cast<int>(center / 4) - w0);
  const int offset = static_cast<int>(std::nearbyint((center - 4 * (w0 + w1)) / 2));
  const int left = std::max(-128, offset >> 1);
  return {w0, w1, {left, offset - left}, identity};
}

// SHVC applies the residual before the RPU mapping. Compensate for the local
// slope of that mapping when choosing the two prediction weights.
Weight Prediction(const Curve& curve, size_t component, double slope)
{
  const double gain = slope * 1024;
  if (component == 0)
  {
    const double gradient =
        (curve.Evaluate(0, 0.85, 0, 0) - curve.Evaluate(0, 0.0625, 0, 0)) / 0.7875;
    return Quantize(128, 128 * gain / (gradient > 0.2 ? gradient : 1), 512, false);
  }

  constexpr auto luma = [](size_t index) { return (index + 2) / 32.0; };
  constexpr auto distance = [](double value) { return std::abs(value - 0.5) * 1024; };
  std::array<double, 23> neutral;
  for (size_t i = 0; i < neutral.size(); ++i)
    neutral[i] = curve.Evaluate(component, luma(i), 0.5, 0.5);

  if (std::ranges::all_of(neutral, [&](double v) { return distance(v) <= 24; }))
    return Quantize(128, 128 * gain / std::clamp(curve.ChromaSlope(component, 0.3), 0.5, 2.0), 512,
                    false);
  if (gain <= 0.5)
    return Quantize(128, 128 * gain, 512, false);

  // Approximate strong chroma shifts with a line through the neutral samples.
  // An identity mapping in the output RPU prevents applying that line twice.
  const bool near = std::ranges::any_of(neutral, [&](double v) { return distance(v) <= 6; });
  double center = 0;
  double gradient = 0;
  int samples = 0;
  for (size_t i = 0; i < (near ? neutral.size() : 12); ++i)
  {
    if (near && distance(neutral[i]) > 6)
      continue;
    center += neutral[i];
    gradient += curve.ChromaSlope(component, luma(i));
    ++samples;
  }
  return Quantize(128 * std::clamp(gradient / samples, 0.0, 1.0), 128 * gain,
                  1024 * center / samples, true);
}

void CopyDisplayMetadata(CBitWriter& output, ByteView payload, size_t start)
{
  CBitReader reader(payload);
  reader.SkipBits(start);
  for (int i = 0; i < 3; ++i)
    reader.SkipUE();
  reader.SkipBits(509);

  // Re-align each group of metadata blocks after changing the mapping length.
  do
  {
    const uint32_t count = reader.ReadUE();
    output.Copy(payload, start, reader.Position());
    output.Align();
    reader.ByteAlign();
    start = reader.Position();
    for (uint32_t i = 0; i < count && !reader.Error(); ++i)
    {
      const size_t length = reader.ReadUE();
      if (length >= reader.BitsLeft() / 8)
        Invalid("Truncated RPU metadata block");
      reader.SkipBits((length + 1) * 8);
    }
    output.Copy(payload, start, reader.Position());
    start = reader.Position();
  } while (!reader.Error() && reader.BitsLeft() >= 16);

  if (reader.Error())
    Invalid("Invalid RPU display metadata");
}

struct Mapping
{
  std::array<Curve, 3> curves;
  size_t flags;
  size_t mappingStart;
  size_t metadataStart;
  unsigned int precision;
  bool displayMetadata;

  Bytes Profile8(ByteView payload, std::span<const Weight> weights = {}) const
  {
    CBitWriter output;
    output.Write(0x19, 8);
    output.Copy(payload, 0, flags);
    output.Write(1, 2); // Disable residual processing in the display.
    output.Copy(payload, flags + 2, mappingStart);
    for (size_t i = 0; i < curves.size(); ++i)
    {
      if (!weights.empty() && weights[i].identity)
      {
        output.WriteUE(0);
        output.Write(0, 10);
        output.Write(1023, 10);
      }
      else
        output.Copy(payload, curves[i].pivotBits.first, curves[i].pivotBits.end);
    }
    output.WriteUE(0);
    output.WriteUE(0);
    for (size_t i = 0; i < curves.size(); ++i)
    {
      if (!weights.empty() && weights[i].identity)
      {
        output.WriteUE(0);
        output.WriteUE(0);
        output.Flag(false);
        output.WriteSE(0);
        output.Write(0, precision);
        output.WriteSE(1);
        output.Write(0, precision);
      }
      else
        output.Copy(payload, curves[i].mappingBits.first, curves[i].mappingBits.end);
    }
    if (displayMetadata)
      CopyDisplayMetadata(output, payload, metadataStart);
    output.Align();
    output.Write(Checksum(output.Data().subspan(1)), 32);
    output.Write(0x80, 8);
    return std::move(output).Take();
  }
};
} // namespace

Metadata Metadata::Parse(ByteView rbsp, bool allowBaseOnly)
{
  if (rbsp.size() < 7 || rbsp.front() != 0x19 || rbsp.back() != 0x80)
    Invalid("Invalid RPU framing");
  const auto payload = rbsp.subspan(1, rbsp.size() - 6);
  if (Checksum(payload) != CBitReader(rbsp.last(5)).ReadBits(32))
    Invalid("RPU checksum mismatch");

  CBitReader reader(payload);
  if (reader.ReadBits(6) != 2)
    Unsupported("Unknown RPU type");
  reader.SkipBits(19);
  if (!reader.ReadBits(1))
    Unsupported("Missing RPU sequence information");
  reader.SkipBits(1);
  if (reader.ReadBits(2))
    Unsupported("Floating point RPU coefficients");
  Mapping mapping;
  mapping.precision = reader.ReadUE(32);
  if (mapping.precision < 13)
    Invalid("Invalid RPU coefficient precision");
  reader.SkipBits(3);
  if (reader.ReadUE() != 2 || (reader.ReadUE() & 255) != 2)
    Unsupported("Expected 10-bit Dolby Vision");
  reader.SkipUE();
  reader.SkipBits(1);
  if (reader.ReadBits(3))
    Unsupported("Compressed RPU metadata");
  mapping.flags = reader.Position();
  reader.SkipBits(1);
  const bool residual = !reader.ReadBits(1);
  mapping.displayMetadata = reader.ReadBits(1);
  if (reader.ReadBits(1))
    Unsupported("RPU references a previous mapping");
  for (int i = 0; i < 3; ++i)
    reader.SkipUE();
  mapping.mappingStart = reader.Position();
  for (auto& curve : mapping.curves)
    curve.ReadPivots(reader);
  if (residual)
    reader.SkipBits(23);
  if (reader.ReadUE() || reader.ReadUE())
    Unsupported("Partitioned RPU mapping");
  for (auto& curve : mapping.curves)
    curve.ReadMapping(reader, mapping.precision);

  std::array<double, 3> slopes{};
  std::string_view reason = residual ? "" : "No residual";
  if (residual)
  {
    for (auto& slope : slopes)
    {
      const auto center = reader.ReadBits(10);
      const double maximum = Coefficient(reader, mapping.precision, false);
      slope = Coefficient(reader, mapping.precision, false);
      const double threshold = Coefficient(reader, mapping.precision, false);
      if (center == 0 && slope == 0 && threshold == 0)
        reason = "Minimal enhancement layer";
      else if (reason.empty() &&
               (center != 512 || threshold != 0 || slope > 1.0 / 1024 || maximum < 511.5 * slope))
        reason = "Unsupported residual scaling";
    }
  }
  if (reader.Error())
    Invalid("Truncated RPU");
  if (!reason.empty() && !allowBaseOnly)
    Unsupported(reason);

  mapping.metadataStart = reader.Position();
  Metadata result;
  result.baseRpu = mapping.Profile8(payload);
  if (reason.empty())
  {
    auto& weights = result.weights.emplace();
    for (size_t i = 0; i < weights.size(); ++i)
      weights[i] = Prediction(mapping.curves[i], i, slopes[i]);
    if (std::ranges::any_of(weights, &Weight::identity))
      result.compositeRpu = mapping.Profile8(payload, weights);
  }
  return result;
}
} // namespace KODI::VIDEO::DOVI
