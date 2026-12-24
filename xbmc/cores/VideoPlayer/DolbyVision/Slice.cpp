/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Hevc.h"
#include "utils/BitStream/NalUnits.h"

#include <algorithm>
#include <bit>
#include <utility>

namespace KODI::VIDEO::DOVI
{
namespace
{
constexpr size_t MAX_HEADER = 2048;
constexpr size_t MAX_SLICES = 600;

void SkipWeights(CBitReader& reader, std::span<const unsigned int> counts)
{
  reader.SkipUE();
  reader.SkipSE();
  for (auto count : counts)
  {
    const auto luma = reader.ReadBits(count);
    const auto chroma = reader.ReadBits(count);
    while (count > 0)
    {
      const auto mask = 1u << --count;
      if (luma & mask)
      {
        reader.SkipSE();
        reader.SkipSE();
      }
      if (chroma & mask)
        for (int i = 0; i < 4; ++i)
          reader.SkipSE();
    }
  }
}

void SkipPrediction(CBitReader& reader,
                    const PictureParameters& pps,
                    const CReferenceSet& references,
                    bool temporalMvp,
                    bool bidirectional)
{
  auto refs = pps.refs;
  const auto counts = std::span(refs).first(bidirectional ? 2 : 1);
  if (reader.ReadBits(1))
    for (auto& count : counts)
      count = reader.ReadUE(14) + 1;

  if (pps.listsModified)
  {
    const auto used = std::ranges::count_if(references.Entries(), &Reference::used);
    if (used > 1)
      for (const auto count : counts)
        if (reader.ReadBits(1))
          reader.SkipBits(count * std::bit_width(static_cast<unsigned int>(used - 1)));
  }
  if (bidirectional)
    reader.SkipBits(1);
  if (pps.cabacInit)
    reader.SkipBits(1);
  if (temporalMvp)
  {
    const bool list1 = bidirectional && !reader.ReadBits(1);
    if (refs[list1] > 1)
      reader.SkipUE();
  }
  if (pps.weighted[bidirectional])
    SkipWeights(reader, counts);
  reader.SkipUE();
}

void SkipFilters(CBitReader& reader, const PictureParameters& pps, bool sao)
{
  reader.SkipSE();
  if (pps.chromaQp)
  {
    reader.SkipSE();
    reader.SkipSE();
  }
  bool disabled = pps.deblockOff;
  if (pps.deblockOverride && reader.ReadBits(1))
  {
    disabled = reader.ReadBits(1);
    if (!disabled)
    {
      reader.SkipSE();
      reader.SkipSE();
    }
  }
  if (pps.filterAcross && (sao || !disabled))
    reader.SkipBits(1);
}

CReferenceSet ReadReferences(CBitReader& reader, const Sequence& sps)
{
  if (!reader.ReadBits(1))
    return CReferenceSet::Read(reader, sps.references, true);
  if (sps.references.empty())
    Invalid("Missing short-term reference set");
  const auto index = reader.ReadBits(std::bit_width(sps.references.size() - 1));
  if (index >= sps.references.size())
    Invalid("Invalid short-term reference set");
  return sps.references[index];
}

// The last alignment bit keeps the first byte of slice data independent of
// the rewritten header. Copy the escaped CABAC payload without decoding it.
ByteView SlicePayload(ByteView escaped, size_t headerSize)
{
  unsigned int zeros = 0;
  while (headerSize)
  {
    if (escaped.empty())
      Invalid("Truncated slice header");
    const auto byte = escaped.front();
    escaped = escaped.subspan(1);
    if (zeros < 2 || byte != 3)
      --headerSize;
    zeros = byte == 0 ? zeros + 1 : 0;
  }
  return escaped;
}
} // namespace

bool Picture::Uses(unsigned int index) const
{
  return std::ranges::find(slices, index, &Slice::pps) != slices.end();
}

void CLayer::ReadSlice(ByteView nal, Frame& frame, std::deque<Frame>& queued)
{
  const auto payload = nal.subspan(2);
  Slice slice{};
  UTILS::BITSTREAM::RemoveEmulationPrevention(
      payload.first(std::min(payload.size(), MAX_HEADER * 3 / 2)), 0, slice.header);
  CBitReader reader(ByteView(slice.header).first(std::min(slice.header.size(), MAX_HEADER)));
  Picture& picture = frame.pictures[m_id];
  slice.first = reader.ReadBits(1);
  if (slice.first)
  {
    if (picture.type >= 0)
      Invalid("Multiple pictures in one access unit");
    picture.type = (nal[0] >> 1) & 63;
    picture.temporalId = (nal[1] & 7) - 1;
    if (!m_numbered && !picture.IsKey())
      return;
    if (picture.IsKey() && picture.type < IDR_W_RADL)
      Unsupported("Broken link access picture");
    if (m_restarted && m_numbered && !picture.IsIdr())
      Unsupported("Sequence restart without IDR");
    m_restarted = false;
  }
  else if (!m_numbered)
    return;
  else if (picture.slices.empty())
    Invalid("Missing first slice");

  const bool noOutput = picture.IsKey() && reader.ReadBits(1);
  slice.pps = ResolvePps(reader.ReadUE(63), picture, queued);
  const auto& pps = m_parameters[slice.pps];
  const auto& sps = *m_sequence;
  if (!slice.first)
  {
    slice.dependent = pps.dependent && reader.ReadBits(1);
    slice.address = reader.ReadBits(sps.AddressBits());
  }

  slice.from = reader.Position();
  uint32_t lsb = 0;
  if (!slice.dependent)
  {
    reader.SkipBits(pps.extraBits);
    slice.type = reader.ReadUE(2);
    const bool output = !pps.output || reader.ReadBits(1);
    CReferenceSet references;
    bool temporalMvp = false;
    if (!picture.IsIdr())
    {
      lsb = reader.ReadBits(sps.pocBits);
      references = ReadReferences(reader, sps);
      temporalMvp = sps.temporalMvp && reader.ReadBits(1);
    }
    slice.from = reader.Position();
    const bool sao = sps.sao && reader.ReadBits(2);
    if (slice.type != 2)
      SkipPrediction(reader, pps, references, temporalMvp, slice.type == 0);
    SkipFilters(reader, pps, sao);
    if (slice.first)
    {
      picture.noOutput = noOutput;
      picture.output = output;
      picture.temporalMvp = temporalMvp;
      picture.references = references;
    }
  }
  if (pps.wavefront)
  {
    const auto entries = reader.ReadUE();
    if (entries)
    {
      const auto width = reader.ReadUE(31) + 1;
      if (entries > reader.BitsLeft() / width)
        Invalid("Truncated entry point offsets");
      reader.SkipBits(entries * width);
    }
  }

  slice.to = reader.Position();
  if (!reader.ReadBits(1) || reader.ReadBits(-reader.Position() % 8) || reader.Error())
    Invalid("Invalid slice header");
  if (picture.slices.size() == MAX_SLICES)
    Unsupported("Too many slices");
  if (slice.first)
    SetPoc(picture, lsb, queued);
  slice.header.resize(reader.Position() / 8);
  const auto data = SlicePayload(payload, slice.header.size());
  slice.payload.assign(data.begin(), data.end());
  frame.size += nal.size();
  picture.slices.push_back(std::move(slice));
}

void CLayer::SetPoc(Picture& picture, uint32_t lsb, std::deque<Frame>& queued)
{
  int64_t full = 0;
  if (picture.IsIdr())
  {
    m_base = m_top + 1;
    m_previous = 0;
  }
  else
  {
    const int64_t range = int64_t{1} << m_sequence->pocBits;
    full = (m_previous & -range) + lsb;
    if (full - m_previous >= range / 2)
      full -= range;
    else if (m_previous - full > range / 2)
      full += range;
    const bool leading = picture.type >= RADL_N && picture.type <= RASL_R;
    if (!picture.temporalId && !leading && (picture.IsKey() || picture.type % 2))
      m_previous = full;
  }

  if (picture.type == IDR_W_RADL)
    m_afterIdr = m_numbered;
  else if (picture.type != RADL_N && picture.type != RADL_R)
    m_afterIdr = false;
  else if (m_afterIdr)
  {
    // Each additional leading picture moves the queued IDR one place later.
    ++m_base;
    ++m_top;
    for (auto it = queued.rbegin(); it != queued.rend(); ++it)
    {
      auto& previous = it->pictures[m_id];
      ++previous.poc;
      if (previous.IsKey())
        break;
    }
  }
  if (!m_numbered)
    m_base = -full;
  picture.poc = m_base + full;
  m_top = m_numbered ? std::max(m_top, picture.poc) : picture.poc;
  m_numbered = true;
}

void CLayer::Shift(std::deque<Frame>& frames, int64_t delta)
{
  m_base += delta;
  m_top += delta;
  for (auto& frame : frames)
    frame.pictures[m_id].poc += delta;
}

void CLayer::Prepare()
{
  m_allowNewSequence = false;
  m_skipSlice = EncodeSlice(*m_sequence, false);
  m_greySlice = EncodeSlice(*m_sequence, true);
}

void CLayer::Flush()
{
  held.clear();
  m_parameters.clear();
  m_order.clear();
  m_allowNewSequence = true;
  m_numbered = m_restarted = m_afterIdr = false;
  m_previous = 0;
}

void CLayer::WritePicture(Bytes& unit, const Picture& picture, Decoder decoder) const
{
  for (const auto& slice : picture.slices)
  {
    const auto& pps = m_parameters[slice.pps];
    const auto index = std::ranges::find(m_order, slice.pps) - m_order.begin();
    CBitWriter bits;
    bits.Flag(slice.first);
    if (picture.IsKey())
      bits.Flag(picture.noOutput);
    bits.WriteUE(MAX_PPS * m_id + index);
    if (!slice.first)
    {
      if (pps.dependent)
        bits.Flag(slice.dependent);
      bits.Write(slice.address, m_sequence->AddressBits());
    }
    if (!slice.dependent)
    {
      bits.WriteUE(slice.type);
      if (CanHide(m_id, decoder))
        bits.Flag(false);
      else if (pps.output)
        bits.Flag(picture.output);
      bits.Write(picture.poc, POC_BITS);
      bits.Flag(false);
      picture.references.Write(bits);
      if (m_sequence->temporalMvp)
        bits.Flag(picture.temporalMvp);
      if (m_id == BASE)
        bits.Flag(false); // Only composite slices use inter-layer prediction.
    }
    bits.Copy(slice.header, slice.from, slice.to);
    bits.EndRBSP();
    AppendNal(unit, picture.IsIdr() ? CRA : picture.type, m_id, picture.temporalId, bits.Data());
    unit.insert(unit.end(), slice.payload.begin(), slice.payload.end());
  }
}
} // namespace KODI::VIDEO::DOVI
