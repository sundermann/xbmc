/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "BitWriter.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace KODI::VIDEO::DOVI
{
using Decoder = CShvcConverter::Decoder;

// SHVC predicts the large layer from the smaller residual layer.
enum LayerId : unsigned int
{
  RESIDUAL,
  BASE
};
constexpr std::array LAYERS{RESIDUAL, BASE};
constexpr bool CanHide(LayerId layer, Decoder decoder)
{
  return layer == BASE || decoder == Decoder::VX;
}

enum NalType : uint8_t
{
  TRAIL_N = 0,
  TRAIL_R,
  RADL_N = 6,
  RADL_R,
  RASL_N,
  RASL_R,
  BLA_W_LP = 16,
  IDR_W_RADL = 19,
  IDR_N_LP,
  CRA,
  VPS = 32,
  SPS,
  PPS,
  AUD,
  EOS,
  EOB,
  RPU = 62,
  WRAPPED_EL
};

constexpr unsigned int MAX_PPS = 20;
constexpr unsigned int COMPOSITE_PPS = 2 * MAX_PPS;
constexpr unsigned int GREY_PPS = COMPOSITE_PPS + 2;
constexpr unsigned int MAX_HELD = 7;
constexpr unsigned int POC_BITS = 16;
constexpr unsigned int TEMPORAL_LAYERS = 5;

struct FrameRate
{
  uint32_t numerator{0};
  uint32_t denominator{0};
};

struct Reference
{
  int64_t delta;
  bool used;
};

class CReferenceSet
{
public:
  void Add(int64_t delta, bool used);
  void Write(CBitWriter& writer) const;
  static CReferenceSet Read(CBitReader& reader,
                            std::span<const CReferenceSet> previous,
                            bool inSlice);
  std::span<const Reference> Entries() const { return {m_refs.data(), m_size}; }

private:
  std::array<Reference, 16> m_refs{};
  size_t m_size{0};
};

struct Sequence
{
  Bytes raw;
  unsigned int subLayers;
  int width;
  int height;
  unsigned int pocBits;
  int minBlock;
  int ctb;
  int minTransform;
  int maxTransform;
  int intraDepth;
  int pcmMin{0};
  int pcmMax{0};
  bool orderInfo;
  bool scaling;
  bool sao;
  bool temporalMvp;
  bool vui;

  struct Ordering
  {
    uint32_t buffering;
    uint32_t reorder;
  };
  std::vector<Ordering> ordering;
  std::vector<CReferenceSet> references;

  // Boundaries of syntax elements that survive the SHVC rewrite unchanged.
  size_t profileEnd;
  size_t idEnd;
  size_t pocStart;
  size_t blocksStart;
  size_t scalingStart;
  size_t referencesStart;
  size_t longTermStart;
  size_t vuiStart;
  size_t timingStart;

  unsigned int AddressBits() const;
  static Sequence Parse(const Bytes& data, LayerId layer);
};

struct PictureParameters
{
  Bytes raw;
  unsigned int sequenceId;
  size_t suffix;
  unsigned int extraBits;
  std::array<unsigned int, 2> refs;
  bool dependent;
  bool output;
  bool cabacInit;
  bool chromaQp;
  std::array<bool, 2> weighted;
  bool wavefront;
  bool filterAcross;
  bool deblockOverride{false};
  bool deblockOff{false};
  bool listsModified;
  bool sent{false};
  uint64_t lastUse{0};

  static PictureParameters Parse(const Bytes& data);
};

struct Weight
{
  int base;
  int residual;
  std::array<int, 2> offset;
  bool identity;
};

struct Metadata
{
  Bytes baseRpu;
  Bytes compositeRpu;
  std::optional<std::array<Weight, 3>> weights;

  static Metadata Parse(ByteView nal, bool allowBaseOnly);
};

struct Slice
{
  bool first;
  bool dependent{false};
  unsigned int pps;
  unsigned int type{0};
  uint32_t address{0};
  size_t from;
  size_t to;
  Bytes header;
  Bytes payload;
};

struct Picture
{
  int type{-1};
  unsigned int temporalId{0};
  int64_t poc{0};
  bool noOutput{false};
  bool output{true};
  bool temporalMvp{false};
  CReferenceSet references;
  std::vector<Slice> slices;

  bool IsKey() const { return type >= BLA_W_LP && type <= CRA; }
  bool IsIdr() const { return type == IDR_W_RADL || type == IDR_N_LP; }
  bool Uses(unsigned int index) const;
};

struct Frame
{
  std::array<Picture, 2> pictures;
  std::shared_ptr<const Metadata> metadata;
  int64_t pts;
  size_t size{0};
};

struct HeldPicture
{
  int64_t poc;
  int64_t pts{-1};
  int type{TRAIL_N};
  std::shared_ptr<const Metadata> metadata;
  bool waiting{false};
};

class CLayer
{
public:
  explicit CLayer(LayerId id) : m_id(id) {}
  void StoreParameterSet(int type, ByteView payload);
  void ReadSlice(ByteView nal, Frame& frame, std::deque<Frame>& queued);
  void Shift(std::deque<Frame>& frames, int64_t delta);
  void Flush();
  void LoseSync() { m_numbered = false; }
  void Restart() { m_restarted = true; }
  void Prepare();
  void Hold(Picture& picture,
            int64_t pts,
            std::shared_ptr<const Metadata> metadata,
            std::optional<int64_t> parked);
  void WriteGrey(Bytes& unit,
                 Decoder decoder,
                 int64_t poc,
                 bool key = false,
                 std::optional<int64_t> keep = {}) const;
  void WriteComposite(Bytes& unit,
                      Decoder decoder,
                      const HeldPicture& source,
                      const Metadata* blend,
                      unsigned int temporalId,
                      std::optional<int64_t> parked) const;
  void WriteParameters(Bytes& unit, const Picture* picture, bool all, Decoder decoder);
  void WritePicture(Bytes& unit, const Picture& picture, Decoder decoder) const;
  const Sequence& GetSequence() const { return m_sequence.value(); }
  std::vector<HeldPicture> held;

private:
  unsigned int ResolvePps(unsigned int id, const Picture& picture, const std::deque<Frame>& queued);
  void SetPoc(Picture& picture, uint32_t lsb, std::deque<Frame>& queued);

  LayerId m_id;
  Bytes m_skipSlice;
  Bytes m_greySlice;
  std::array<Bytes, 16> m_rawSps;
  std::array<Bytes, 64> m_rawPps;
  std::optional<Sequence> m_sequence;
  bool m_allowNewSequence{true};
  std::vector<PictureParameters> m_parameters;
  std::vector<unsigned int> m_order;
  uint64_t m_useCount{0};
  bool m_numbered{false};
  bool m_restarted{false};
  bool m_afterIdr{false};
  int64_t m_base{0};
  int64_t m_top{0};
  int64_t m_previous{0};
};

void AppendNal(Bytes& unit, int type, LayerId layer, unsigned int temporalId, ByteView rbsp);
Bytes EncodeSlice(const Sequence& sequence, bool grey);
Bytes SequenceHeaders(const Sequence& residual,
                      const Sequence& base,
                      Decoder decoder,
                      unsigned int temporalId,
                      FrameRate rate);
Bytes CompositeHeaders(const Sequence& residual, Decoder decoder);

} // namespace KODI::VIDEO::DOVI
