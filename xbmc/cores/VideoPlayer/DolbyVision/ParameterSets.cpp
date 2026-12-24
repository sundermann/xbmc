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
constexpr int WIDTH = 3840;
constexpr int HEIGHT = 2160;
constexpr unsigned int BASE_SPS = 2;

void SkipProfile(CBitReader& reader, unsigned int subLayers)
{
  reader.SkipBits(96);
  if (!subLayers)
    return;

  auto present = reader.ReadBits(16);
  for (unsigned int i = 0; i < subLayers; ++i, present <<= 2)
  {
    if (present & 0x8000)
      reader.SkipBits(88);
    if (present & 0x4000)
      reader.SkipBits(8);
  }
}

void SkipScalingLists(CBitReader& reader)
{
  for (int size = 0; size < 4; ++size)
  {
    for (int i = 0; i < (size == 3 ? 2 : 6); ++i)
    {
      if (!reader.ReadBits(1))
      {
        reader.SkipUE();
        continue;
      }
      const int coefficients = (size == 0 ? 16 : 64) + (size > 1);
      for (int j = 0; j < coefficients; ++j)
        reader.SkipSE();
    }
  }
}

void SkipVideoUsabilityInfo(CBitReader& reader)
{
  if (reader.ReadBits(1) && reader.ReadBits(8) == 255)
    reader.SkipBits(32);
  if (reader.ReadBits(1))
    reader.SkipBits(1);
  if (reader.ReadBits(1))
  {
    reader.SkipBits(4);
    if (reader.ReadBits(1))
      reader.SkipBits(24);
  }
  if (reader.ReadBits(1))
  {
    reader.SkipUE();
    reader.SkipUE();
  }
  reader.SkipBits(1);
  if (reader.ReadBits(1))
    Unsupported("Interlaced HEVC");
  reader.SkipBits(1);
  if (reader.ReadBits(1))
    for (int i = 0; i < 4; ++i)
      reader.SkipUE();
}
} // namespace

void CReferenceSet::Add(int64_t delta, bool used)
{
  if (m_size == m_refs.size())
    Invalid("Too many short-term references");

  // H.265 orders past pictures first, nearest to farthest in each direction.
  const auto end = m_refs.begin() + m_size;
  const auto pos = std::lower_bound(m_refs.begin(), end, delta,
                                    [](const Reference& ref, int64_t value)
                                    {
                                      if (value < 0)
                                        return ref.delta < 0 && ref.delta > value;
                                      return ref.delta < value;
                                    });
  std::move_backward(pos, end, end + 1);
  *pos = {delta, used};
  ++m_size;
}

CReferenceSet CReferenceSet::Read(CBitReader& reader,
                                  std::span<const CReferenceSet> previous,
                                  bool inSlice)
{
  CReferenceSet result;
  if (!previous.empty() && reader.ReadBits(1))
  {
    const auto offset = inSlice ? reader.ReadUE() : 0;
    const bool negative = reader.ReadBits(1);
    const int64_t distance = reader.ReadUE(32767) + 1;
    if (offset >= previous.size() || reader.Error())
      Invalid("Invalid predicted reference set");
    const auto source = previous[previous.size() - offset - 1].Entries();
    for (size_t i = 0; i <= source.size(); ++i)
    {
      const auto delta =
          (negative ? -distance : distance) + (i < source.size() ? source[i].delta : 0);
      const bool used = reader.ReadBits(1);
      if ((used || reader.ReadBits(1)) && delta != 0)
        result.Add(delta, used);
    }
  }
  else
  {
    const std::array counts{reader.ReadUE(16), reader.ReadUE(16)};
    for (size_t side = 0; side < counts.size(); ++side)
    {
      int64_t delta = 0;
      for (unsigned int i = 0; i < counts[side]; ++i)
      {
        const int64_t step = reader.ReadUE(32767) + 1;
        delta += side == 0 ? -step : step;
        result.Add(delta, reader.ReadBits(1));
      }
    }
  }
  if (reader.Error())
    Invalid("Invalid reference picture set");
  return result;
}

void CReferenceSet::Write(CBitWriter& writer) const
{
  const auto negative =
      std::ranges::count_if(Entries(), [](const auto& ref) { return ref.delta < 0; });
  writer.WriteUE(negative);
  writer.WriteUE(m_size - negative);
  int64_t previous = 0;
  for (const auto& [delta, used] : Entries())
  {
    if (previous < 0 && delta > 0)
      previous = 0;
    writer.WriteUE((delta < 0 ? previous - delta : delta - previous) - 1);
    writer.Flag(used);
    previous = delta;
  }
}

unsigned int Sequence::AddressBits() const
{
  const int padding = (1 << ctb) - 1;
  const unsigned int columns = (width + padding) >> ctb;
  const unsigned int rows = (height + padding) >> ctb;
  return std::bit_width(columns * rows - 1);
}

Sequence Sequence::Parse(const Bytes& data, LayerId layer)
{
  Sequence sps{};
  CBitReader reader(data);
  reader.SkipBits(4);
  sps.subLayers = reader.ReadBits(3);
  reader.SkipBits(1);
  if (sps.subLayers + 2 > TEMPORAL_LAYERS)
    Unsupported("No temporal layer available for composite pictures");
  if (data.size() < 2 || (data[1] & 31) != 2)
    Unsupported("Expected HEVC Main 10");
  SkipProfile(reader, sps.subLayers);
  sps.profileEnd = reader.Position();
  reader.SkipUE();
  sps.idEnd = reader.Position();
  if (reader.ReadUE() != 1)
    Unsupported("Expected 4:2:0 video");

  const auto width = reader.ReadUE();
  const auto height = reader.ReadUE();
  if (layer == BASE && (width != WIDTH || height != HEIGHT))
    Unsupported("Expected a 3840x2160 base layer");
  if (layer == RESIDUAL && (width < WIDTH / 2 || width >= WIDTH / 2 + 64 || height < HEIGHT / 2 ||
                            height >= HEIGHT / 2 + 64))
    Unsupported("Expected a half-resolution enhancement layer");
  sps.width = width;
  sps.height = height;
  if (reader.ReadBits(1))
  {
    const auto left = reader.ReadUE();
    const auto right = reader.ReadUE();
    const auto top = reader.ReadUE();
    const auto bottom = reader.ReadUE();
    if (left || top || (layer == BASE && (right || bottom)))
      Unsupported("Cropped picture");
  }
  if (reader.ReadUE() != 2 || reader.ReadUE() != 2)
    Unsupported("Expected 10-bit luma and chroma");

  sps.pocStart = reader.Position();
  sps.pocBits = reader.ReadUE(12) + 4;
  sps.orderInfo = reader.ReadBits(1);
  sps.ordering.resize(sps.orderInfo ? sps.subLayers + 1 : 1);
  for (auto& order : sps.ordering)
  {
    order.buffering = reader.ReadUE();
    order.reorder = reader.ReadUE();
    reader.SkipUE();
  }

  sps.blocksStart = reader.Position();
  sps.minBlock = reader.ReadUE(3) + 3;
  sps.ctb = sps.minBlock + reader.ReadUE(3);
  sps.minTransform = reader.ReadUE(3) + 2;
  sps.maxTransform = sps.minTransform + reader.ReadUE(3);
  reader.SkipUE();
  sps.intraDepth = reader.ReadUE(4);
  if (reader.Error() || sps.ctb < 4 || sps.ctb > 6 || sps.maxTransform > 5 ||
      ((width | height) & ((1U << sps.minBlock) - 1)))
    Invalid("Invalid HEVC block dimensions");

  sps.scaling = reader.ReadBits(1);
  sps.scalingStart = reader.Position();
  if (sps.scaling && reader.ReadBits(1))
    SkipScalingLists(reader);
  reader.SkipBits(1);
  sps.sao = reader.ReadBits(1);
  if (reader.ReadBits(1))
  {
    reader.SkipBits(8);
    sps.pcmMin = reader.ReadUE(2) + 3;
    sps.pcmMax = sps.pcmMin + reader.ReadUE(2);
    if (sps.pcmMax > 5)
      Invalid("Invalid PCM block size");
    reader.SkipBits(1);
  }
  sps.referencesStart = reader.Position();
  const auto count = reader.ReadUE(64);
  sps.references.reserve(count);
  for (unsigned int i = 0; i < count; ++i)
    sps.references.push_back(CReferenceSet::Read(reader, sps.references, false));

  sps.longTermStart = reader.Position();
  if (reader.ReadBits(1))
    Unsupported("Long-term pictures");
  sps.temporalMvp = reader.ReadBits(1);
  reader.SkipBits(1);
  sps.vui = reader.ReadBits(1);
  sps.vuiStart = reader.Position();
  if (sps.vui)
    SkipVideoUsabilityInfo(reader);
  sps.timingStart = reader.Position();
  if (reader.Error())
    Invalid("Truncated SPS");
  sps.raw = data;
  return sps;
}

PictureParameters PictureParameters::Parse(const Bytes& data)
{
  PictureParameters pps{};
  CBitReader reader(data);
  reader.SkipUE();
  pps.sequenceId = reader.ReadUE(15);
  pps.dependent = reader.ReadBits(1);
  pps.output = reader.ReadBits(1);
  pps.extraBits = reader.ReadBits(3);
  pps.suffix = reader.Position();
  reader.SkipBits(1);
  pps.cabacInit = reader.ReadBits(1);
  for (auto& count : pps.refs)
    count = reader.ReadUE(14) + 1;
  reader.SkipSE();
  reader.SkipBits(2);
  if (reader.ReadBits(1))
    reader.SkipUE();
  reader.SkipSE();
  reader.SkipSE();
  pps.chromaQp = reader.ReadBits(1);
  pps.weighted = {reader.ReadBits(1) != 0, reader.ReadBits(1) != 0};
  reader.SkipBits(1);
  if (reader.ReadBits(1))
    Unsupported("Tiled video");
  pps.wavefront = reader.ReadBits(1);
  pps.filterAcross = reader.ReadBits(1);
  if (reader.ReadBits(1))
  {
    pps.deblockOverride = reader.ReadBits(1);
    pps.deblockOff = reader.ReadBits(1);
    if (!pps.deblockOff)
    {
      reader.SkipSE();
      reader.SkipSE();
    }
  }
  if (reader.ReadBits(1))
    Unsupported("PPS scaling lists");
  pps.listsModified = reader.ReadBits(1);
  reader.SkipUE();
  if (reader.ReadBits(1) || reader.ReadBits(1))
    Unsupported("HEVC parameter extensions");
  if (reader.Error())
    Invalid("Truncated PPS");
  pps.raw = data;
  return pps;
}

void CLayer::StoreParameterSet(int type, ByteView payload)
{
  constexpr size_t MAX_SIZE = 4096;
  if (payload.size() > MAX_SIZE * 3 / 2)
    Unsupported("Oversize HEVC parameter set");
  Bytes rbsp;
  UTILS::BITSTREAM::RemoveEmulationPrevention(payload, 0, rbsp);
  if (rbsp.size() > MAX_SIZE)
    Unsupported("Oversize HEVC parameter set");
  CBitReader reader(rbsp);
  if (type == SPS)
  {
    reader.SkipBits(4);
    const auto subLayers = reader.ReadBits(3);
    reader.SkipBits(1);
    SkipProfile(reader, subLayers);
  }
  const auto id = reader.ReadUE(type == SPS ? 15 : 63);
  if (reader.Error())
    Invalid("Invalid parameter set ID");
  (type == SPS ? m_rawSps[id] : m_rawPps[id]) = std::move(rbsp);
}

// A disc can reuse a PPS ID for different contents. Keep the assigned output
// number until no queued slice references that version of the PPS.
unsigned int CLayer::ResolvePps(unsigned int id,
                                const Picture& picture,
                                const std::deque<Frame>& queued)
{
  if (id >= m_rawPps.size() || m_rawPps[id].empty())
    Invalid("Missing PPS");
  const auto& raw = m_rawPps[id];
  auto pos = std::ranges::find(m_parameters, raw, &PictureParameters::raw);
  if (pos == m_parameters.end())
  {
    auto parsed = PictureParameters::Parse(raw);
    if (m_parameters.size() < MAX_PPS)
    {
      m_parameters.push_back(std::move(parsed));
      pos = m_parameters.end() - 1;
    }
    else
    {
      for (auto it = m_parameters.begin(); it != m_parameters.end(); ++it)
      {
        const unsigned int index = it - m_parameters.begin();
        if (picture.Uses(index) ||
            std::ranges::any_of(queued, [&](const Frame& frame)
                                { return frame.pictures[m_id].Uses(index); }))
          continue;
        if (pos == m_parameters.end() || it->lastUse < pos->lastUse)
          pos = it;
      }
      if (pos == m_parameters.end())
        Unsupported("Too many active picture parameter sets");
      *pos = std::move(parsed);
    }
  }
  const Bytes& sequence = m_rawSps[pos->sequenceId];
  if (sequence.empty())
    Invalid("Missing SPS");
  if (!m_sequence || sequence != m_sequence->raw)
  {
    if (!m_allowNewSequence)
      Unsupported("Sequence changes during playback");
    m_sequence = Sequence::Parse(sequence, m_id);
  }
  m_allowNewSequence = false;
  pos->lastUse = ++m_useCount;
  return pos - m_parameters.begin();
}

void AppendNal(Bytes& unit, int type, LayerId layer, unsigned int temporalId, ByteView rbsp)
{
  unit.insert(unit.end(), {0, 0, 0, 1, static_cast<uint8_t>(type << 1),
                           static_cast<uint8_t>((layer << 3) | (temporalId + 1))});
  const auto start = unit.size();
  unit.insert(unit.end(), rbsp.begin(), rbsp.end());
  UTILS::BITSTREAM::AddEmulationPrevention(unit, start);
}

namespace
{
// Two 10-bit layers with inter-layer prediction. Only the residual dimensions
// and decoded picture buffer limits vary between streams and decoders.
constexpr uint8_t VPS_TEMPLATE[] = {
    0x0c, 0x18, 0xff, 0xff, 0x02, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x99, 0x00, 0x00, 0x88, 0x24, 0x41, 0x22, 0x09, 0x10, 0x48, 0x82, 0x41, 0x5b,
    0x7b, 0x00, 0x00, 0x10, 0x00, 0x04, 0x39, 0x3c, 0xe0, 0xf0, 0x00, 0x00, 0x00, 0x01,
    0xb1, 0x00, 0x00, 0x00, 0x00, 0x13, 0x20, 0x00, 0x15, 0x88, 0x1e, 0x00, 0x10, 0xe2,
    0x91, 0x7c, 0x3c, 0x00, 0x21, 0xc2, 0x91, 0x7f, 0xad, 0xf2, 0x11, 0x65, 0x2b, 0xcc,
    0x62, 0x66, 0x31, 0x7d, 0xff, 0xc8, 0x50, 0x10, 0x10, 0x16, 0x08,
};

constexpr unsigned int VX_BUFFERING = MAX_HELD + 1;

void WriteVps(Bytes& unit, const Sequence& residual, Decoder decoder)
{
  constexpr size_t RESOLUTION = 414;
  constexpr size_t DPB_START = 515;
  constexpr size_t DPB_END = 587;
  constexpr size_t VUI_FLAG_END = 593;
  constexpr size_t VUI_START = 600;
  constexpr size_t VUI_END = 644;
  CBitWriter bits;
  bits.Copy(VPS_TEMPLATE, 0, RESOLUTION);
  bits.Write(residual.width, 16);
  bits.Write(residual.height, 16);
  bits.Copy(VPS_TEMPLATE, RESOLUTION + 32, DPB_START);
  for (unsigned int i = 0; i < TEMPORAL_LAYERS; ++i)
  {
    if (i)
      bits.Flag(true);
    bits.WriteUE(5);
    bits.WriteUE(decoder == Decoder::VX ? VX_BUFFERING : 15);
    bits.WriteUE(0); // Composites already arrive in display order.
    bits.WriteUE(0);
  }
  bits.Copy(VPS_TEMPLATE, DPB_END, VUI_FLAG_END);
  bits.AlignWithOnes();
  bits.Copy(VPS_TEMPLATE, VUI_START, VUI_END);
  bits.EndRBSP();
  AppendNal(unit, VPS, RESIDUAL, 0, bits.Data());
}

void WriteSps(Bytes& unit,
              const Sequence& sequence,
              unsigned int id,
              Decoder decoder,
              unsigned int temporalId,
              FrameRate rate)
{
  const auto& raw = sequence.raw;
  CBitWriter bits;
  bits.Write(0, 4);
  if (id == BASE)
  {
    // The Annex F short form inherits the representation format from the VPS.
    bits.Write(7, 3);
    bits.WriteUE(id);
    bits.Flag(false);
    bits.WriteUE(POC_BITS - 4);
    bits.Copy(raw, sequence.blocksStart, sequence.scalingStart);
    if (sequence.scaling)
      bits.Flag(false);
    bits.Copy(raw, sequence.scalingStart, sequence.referencesStart);
  }
  else
  {
    bits.Write(temporalId, 3);
    bits.Flag(false);
    if (decoder == Decoder::VX)
    {
      bits.Copy(raw, 8, 96);
      bits.Write(180, 8); // Level 6 allows enough 4K reference pictures.
      bits.Copy(raw, 104, sequence.profileEnd);
    }
    else
      bits.Copy(raw, 8, sequence.profileEnd);
    if (!sequence.subLayers)
      bits.Write(0, 16);
    bits.WriteUE(id);
    bits.Copy(raw, sequence.idEnd, sequence.pocStart);
    bits.WriteUE(POC_BITS - 4);
    bits.Flag(sequence.orderInfo);
    for (unsigned int i = 0; i <= (sequence.orderInfo ? temporalId : 0); ++i)
    {
      const auto& order = sequence.ordering[std::min<size_t>(i, sequence.ordering.size() - 1)];
      if (id == BASE_SPS)
      {
        bits.WriteUE(decoder == Decoder::VX ? VX_BUFFERING : MAX_HELD - 1);
        bits.WriteUE(0);
      }
      else
      {
        bits.WriteUE(decoder == Decoder::VX ? MAX_HELD : std::min(order.buffering + 1, 5u));
        bits.WriteUE(order.reorder);
      }
      bits.WriteUE(0);
    }
    bits.Copy(raw, sequence.blocksStart, sequence.referencesStart);
  }

  bits.WriteUE(0); // Each slice carries its own reference set.
  bits.Copy(raw, sequence.longTermStart, sequence.vuiStart - 1);
  bits.Flag(sequence.vui || rate.numerator);
  if (sequence.vui)
    bits.Copy(raw, sequence.vuiStart, sequence.timingStart);
  else if (rate.numerator)
    bits.Write(0, 8);
  if (rate.numerator)
  {
    bits.Flag(true);
    bits.Write(rate.denominator, 32);
    bits.Write(rate.numerator, 32);
    bits.Write(0, 3);
  }
  else if (sequence.vui)
    bits.Write(0, 2);
  bits.Flag(false);
  bits.EndRBSP();
  AppendNal(unit, SPS, id == BASE ? BASE : RESIDUAL, 0, bits.Data());
}

void WriteResampling(CBitWriter& bits, const Sequence& residual)
{
  const int right = (residual.width - WIDTH / 2) / 2;
  const int bottom = (residual.height - HEIGHT / 2) / 2;
  bits.Write(0x40, 8); // pps_multilayer_extension_flag
  bits.Write(0, 2);
  bits.WriteUE(1);
  bits.Write(0, 7);
  bits.Flag(right || bottom);
  if (right || bottom)
  {
    bits.WriteSE(0);
    bits.WriteSE(0);
    bits.WriteSE(right);
    bits.WriteSE(bottom);
  }
  // Sample positions from ETSI GS CCM 001, Annex B.3, in HEVC phase units.
  bits.Flag(true);
  for (auto phase : {0, 8, 8, 16})
    bits.WriteUE(phase);
  bits.Flag(false);
}
} // namespace

Bytes SequenceHeaders(const Sequence& residual,
                      const Sequence& base,
                      Decoder decoder,
                      unsigned int temporalId,
                      FrameRate rate)
{
  Bytes unit;
  WriteVps(unit, residual, decoder);
  // LG reads the 4K buffer limits from a full SPS on layer zero.
  WriteSps(unit, base, BASE_SPS, decoder, temporalId, rate);
  WriteSps(unit, residual, RESIDUAL, decoder, temporalId, rate);
  WriteSps(unit, base, BASE, decoder, temporalId, rate);
  return unit;
}

Bytes CompositeHeaders(const Sequence& residual, Decoder decoder)
{
  Bytes unit;
  for (unsigned int id = COMPOSITE_PPS; id <= GREY_PPS; ++id)
  {
    const auto layer = id == COMPOSITE_PPS ? RESIDUAL : BASE;
    const bool blend = id == COMPOSITE_PPS + BASE;
    CBitWriter bits;
    bits.WriteUE(id);
    bits.WriteUE(layer == BASE ? BASE_SPS : RESIDUAL);
    bits.Flag(false);
    bits.Flag(id == GREY_PPS || (layer == RESIDUAL && CanHide(layer, decoder)));
    bits.Write(0, 5);
    bits.WriteUE(0);
    bits.WriteUE(0);
    bits.WriteSE(0);
    bits.Write(0, 3);
    bits.WriteSE(0);
    bits.WriteSE(0);
    bits.Write(0, 2);
    bits.Flag(blend); // weighted_bipred_flag
    bits.Write(0, 4);
    bits.Write(5, 3); // Disable the deblocking filter.
    bits.Flag(false);
    bits.Flag(blend);
    bits.WriteUE(0);
    bits.Flag(false);
    bits.Flag(blend);
    if (blend)
      WriteResampling(bits, residual);
    bits.EndRBSP();
    AppendNal(unit, PPS, layer, 0, bits.Data());
  }
  return unit;
}

void CLayer::WriteParameters(Bytes& unit, const Picture* picture, bool all, Decoder decoder)
{
  if (picture)
  {
    for (const auto& slice : picture->slices)
      if (std::ranges::find(m_order, slice.pps) == m_order.end())
        m_order.push_back(slice.pps);
  }
  for (size_t i = 0; i < m_order.size(); ++i)
  {
    auto& pps = m_parameters[m_order[i]];
    if (!all && (pps.sent || !picture || !picture->Uses(m_order[i])))
      continue;
    CBitWriter bits;
    bits.WriteUE(MAX_PPS * m_id + i);
    bits.WriteUE(m_id == BASE ? BASE_SPS : RESIDUAL);
    bits.Flag(pps.dependent);
    bits.Flag(CanHide(m_id, decoder) || pps.output);
    bits.Write(0, 3);
    bits.Copy(pps.raw, pps.suffix, pps.raw.size() * 8);
    AppendNal(unit, PPS, m_id, 0, bits.Data());
    pps.sent = true;
  }
}
} // namespace KODI::VIDEO::DOVI
