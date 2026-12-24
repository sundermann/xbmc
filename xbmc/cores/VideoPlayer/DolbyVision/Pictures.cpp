/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Hevc.h"

#include <algorithm>
#include <utility>

namespace KODI::VIDEO::DOVI
{
namespace
{
void WritePrediction(CBitWriter& bits, const std::array<Weight, 3>& weights)
{
  bits.Write(6, 4); // Select the inter-layer reference for list 1.
  bits.WriteUE(6); // Weights are in units of 1/64.
  bits.WriteSE(0);
  for (size_t list = 0; list < 2; ++list)
  {
    bits.Write(3, 2);
    for (size_t c = 0; c < weights.size(); ++c)
    {
      const auto& channel = weights[c];
      const int weight = list ? channel.residual : channel.base;
      const int offset = channel.offset[list];
      bits.WriteSE(weight - 64);
      bits.WriteSE(c == 0 ? offset : offset - 128 + 2 * weight);
    }
  }
}

void WriteReferences(CBitWriter& bits,
                     const Sequence& sps,
                     int64_t poc,
                     const CReferenceSet& refs,
                     LayerId layer,
                     bool interLayer)
{
  bits.Write(poc, POC_BITS);
  bits.Flag(false);
  refs.Write(bits);
  if (sps.temporalMvp)
    bits.Flag(false);
  if (layer == BASE)
    bits.Flag(interLayer);
  if (sps.sao)
    bits.Write(0, 2);
}

void FinishSlice(Bytes& unit,
                 CBitWriter&& bits,
                 int type,
                 LayerId layer,
                 unsigned int temporalId,
                 ByteView payload)
{
  bits.WriteSE(0);
  bits.EndRBSP();
  auto rbsp = std::move(bits).Take();
  rbsp.insert(rbsp.end(), payload.begin(), payload.end());
  AppendNal(unit, type, layer, temporalId, rbsp);
}
} // namespace

// Keep pictures needed by the original stream and those still waiting for
// their partner. Commit both reference lists together so a failed layer can
// be dropped without losing pictures already decoded.
void CLayer::Hold(Picture& picture,
                  int64_t pts,
                  std::shared_ptr<const Metadata> metadata,
                  std::optional<int64_t> parked)
{
  auto references = picture.references;
  std::vector<HeldPicture> next;
  next.reserve(MAX_HELD);
  for (const auto& ref : references.Entries())
  {
    const auto poc = picture.poc + ref.delta;
    if (poc == parked)
      Invalid("Reference to a reserved picture");
    next.push_back({poc, -1, TRAIL_N, {}, false});
  }
  for (const auto& previous : held)
  {
    if (!previous.waiting)
      continue;
    const auto delta = previous.poc - picture.poc;
    if (!delta || delta < -32767 || delta > 32767)
      Invalid("Invalid picture order count");
    auto it = std::ranges::find(next, previous.poc, &HeldPicture::poc);
    if (it == next.end())
    {
      references.Add(delta, false);
      next.push_back(previous);
    }
    else
      *it = previous;
  }
  if (next.size() >= MAX_HELD)
    Unsupported("Too many reference pictures");
  if (parked)
    references.Add(*parked - picture.poc, false);
  next.push_back({picture.poc, pts, picture.type, std::move(metadata), true});
  picture.references = references;
  held = std::move(next);
}

void CLayer::WriteGrey(
    Bytes& unit, Decoder decoder, int64_t poc, bool key, std::optional<int64_t> keep) const
{
  CReferenceSet refs;
  for (const auto& ref : held)
  {
    if (ref.poc == poc)
      Invalid("Duplicate picture order count");
    refs.Add(ref.poc - poc, false);
  }
  if (keep)
    refs.Add(*keep - poc, false);

  CBitWriter bits;
  bits.Flag(true);
  if (key)
    bits.Flag(false);
  bits.WriteUE(m_id == BASE ? GREY_PPS : COMPOSITE_PPS);
  bits.WriteUE(2);
  if (CanHide(m_id, decoder))
    bits.Flag(false);
  WriteReferences(bits, *m_sequence, poc, refs, m_id, false);
  FinishSlice(unit, std::move(bits), key ? CRA : TRAIL_R, m_id, 0, m_greySlice);
}

// Skipped blocks copy the residual at its native resolution. On layer one
// the decoder blends its upsampled samples with the 4K base picture.
void CLayer::WriteComposite(Bytes& unit,
                            Decoder decoder,
                            const HeldPicture& source,
                            const Metadata* blend,
                            unsigned int temporalId,
                            std::optional<int64_t> parked) const
{
  constexpr int COMPOSITE_OFFSET = 1024;
  const auto poc = source.poc + COMPOSITE_OFFSET;
  CReferenceSet refs;
  for (const auto& ref : held)
  {
    const auto delta = ref.poc - poc;
    if (delta >= 0 || delta < -32767)
      Invalid("Invalid composite reference");
    refs.Add(delta, &ref == &source);
  }
  if (parked)
    refs.Add(*parked - poc, false);

  CBitWriter bits;
  bits.Flag(true);
  bits.WriteUE(COMPOSITE_PPS + m_id);
  bits.WriteUE(blend ? 0 : 1);
  if (m_id == RESIDUAL && CanHide(m_id, decoder))
    bits.Flag(false);
  WriteReferences(bits, *m_sequence, poc, refs, m_id, blend != nullptr);
  bits.Flag(false);
  if (blend)
    WritePrediction(bits, *blend->weights);
  bits.WriteUE(4); // One merge candidate.
  const int type = source.type >= RADL_N && source.type <= RASL_R ? source.type & ~1 : TRAIL_N;
  FinishSlice(unit, std::move(bits), type, m_id, temporalId, m_skipSlice);
}
} // namespace KODI::VIDEO::DOVI
