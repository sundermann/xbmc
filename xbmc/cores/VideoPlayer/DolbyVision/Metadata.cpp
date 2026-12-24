/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Hevc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numeric>
#include <string_view>

#include <libdovi/rpu_parser.h>

namespace KODI::VIDEO::DOVI
{
namespace
{
template<typename T>
auto DoviPtr(T* value, void (*release)(T*))
{
  return std::unique_ptr<T, decltype(release)>(value, release);
}

struct Curve
{
  const DoviReshapingCurve& mapping;
  double scale;
  std::array<int, 9> pivots;

  Curve(const DoviReshapingCurve& curve, double scale) : mapping(curve), scale(scale)
  {
    const auto& deltas = mapping.pivots;
    if (deltas.len < 2 || deltas.len > pivots.size())
      Invalid("Invalid RPU reshaping curve");
    std::partial_sum(deltas.data, deltas.data + deltas.len, pivots.begin());
  }

  double Evaluate(size_t component, double y, double u, double v) const
  {
    const std::array values{y, u, v, y * u, y * v, u * v, y * u * v};
    const double input = values[component];
    const auto first = pivots.begin() + 1;
    const auto last = pivots.begin() + mapping.pivots.len - 1;
    const size_t piece = std::upper_bound(first, last, input * 1024) - first;

    double result;
    if (const auto* poly = mapping.polynomial)
    {
      const auto& integers = *poly->poly_coef_int.list[piece];
      const auto& fractions = *poly->poly_coef.list[piece];
      const double x = std::clamp(input, pivots.front() / 1024.0, *last / 1024.0);
      result = integers.data[0] + scale * fractions.data[0];
      double power = 1;
      for (size_t i = 1; i < integers.len; ++i)
      {
        power *= x;
        result += (integers.data[i] + scale * fractions.data[i]) * power;
      }
    }
    else
    {
      const auto& mmr = *mapping.mmr;
      const auto& integers = *mmr.mmr_coef_int.list[piece];
      const auto& fractions = *mmr.mmr_coef.list[piece];
      result = mmr.mmr_constant_int.data[piece] + scale * mmr.mmr_constant.data[piece];
      for (size_t j = 0; j < values.size(); ++j)
      {
        double power = 1;
        for (size_t i = 0; i < integers.len; ++i)
        {
          power *= values[j];
          result += (integers.list[i]->data[j] + scale * fractions.list[i]->data[j]) * power;
        }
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

std::optional<std::array<Weight, 3>> PredictionWeights(const DoviRpuDataHeader& header,
                                                       const DoviRpuDataMapping& mapping)
{
  if (!header.el_type || std::string_view(header.el_type) != "FEL" || !mapping.nlq)
    return std::nullopt;

  const auto& nlq = *mapping.nlq;
  const double scale = std::ldexp(1.0, -static_cast<int>(header.coefficient_log2_denom));
  std::array<Weight, 3> weights;
  for (size_t i = 0; i < weights.size(); ++i)
  {
    const double maximum = nlq.vdr_in_max_int[i] + scale * nlq.vdr_in_max[i];
    const double slope = nlq.linear_deadzone_slope_int[i] + scale * nlq.linear_deadzone_slope[i];
    if (nlq.nlq_offset[i] != 512 || nlq.linear_deadzone_threshold_int[i] != 0 ||
        nlq.linear_deadzone_threshold[i] != 0 || slope > 1.0 / 1024 || maximum < 511.5 * slope)
      return std::nullopt;
    weights[i] = Prediction(Curve(mapping.curves[i], scale), i, slope);
  }
  return weights;
}

Bytes WriteRpu(DoviRpuOpaque* rpu)
{
  const auto data = DoviPtr(dovi_write_unspec62_nalu(rpu), dovi_data_free);
  if (!data)
    Invalid("Failed to write Dolby Vision RPU");

  Bytes nal{0, 0, 0, 1};
  nal.insert(nal.end(), data->data, data->data + data->len);
  return nal;
}
} // namespace

Metadata Metadata::Parse(ByteView nal, bool allowBaseOnly)
{
  constexpr size_t MAX_RPU_NAL_SIZE = 96 * 1024;
  if (nal.size() > MAX_RPU_NAL_SIZE)
    Invalid("RPU too large");

  const auto rpu = DoviPtr(dovi_parse_unspec62_nalu(nal.data(), nal.size()), dovi_rpu_free);
  if (!rpu || dovi_rpu_get_error(rpu.get()))
    Invalid("Invalid Dolby Vision RPU");

  const auto header = DoviPtr(dovi_rpu_get_header(rpu.get()), dovi_rpu_free_header);
  if (!header || (header->guessed_profile != 7 && header->guessed_profile != 8) ||
      header->use_prev_vdr_rpu_flag || header->coefficient_data_type != 0 ||
      header->coefficient_log2_denom < 13)
    Unsupported("Unsupported Dolby Vision RPU header");

  const auto mapping = DoviPtr(dovi_rpu_get_data_mapping(rpu.get()), dovi_rpu_free_data_mapping);
  if (!mapping || mapping->num_x_partitions_minus1 || mapping->num_y_partitions_minus1)
    Unsupported("Missing or partitioned RPU mapping");

  for (const auto& curve : mapping->curves)
  {
    if (curve.polynomial && curve.mmr)
      Unsupported("Mixed RPU mapping methods");
  }

  Metadata result;
  result.weights = PredictionWeights(*header, *mapping);
  if (!result.weights && !allowBaseOnly)
    Unsupported("No supported full enhancement layer");

  constexpr uint8_t PROFILE_81_KEEP_MAPPING = 5;
  if (dovi_convert_rpu_with_mode(rpu.get(), PROFILE_81_KEEP_MAPPING) != 0)
    Unsupported("Cannot convert RPU to profile 8.1");
  result.baseRpu = WriteRpu(rpu.get());

  if (result.weights && std::ranges::any_of(*result.weights, &Weight::identity))
  {
    for (size_t i = 0; i < result.weights->size(); ++i)
    {
      if ((*result.weights)[i].identity && dovi_rpu_remove_mapping_component(rpu.get(), i) != 0)
        Invalid("Failed to reset RPU mapping");
    }
    result.compositeRpu = WriteRpu(rpu.get());
  }
  return result;
}
} // namespace KODI::VIDEO::DOVI
