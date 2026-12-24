/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#include "ShvcConverter.h"

#include "Hevc.h"
#include "utils/BitStream/NalUnits.h"

#include <algorithm>
#include <array>
#include <deque>
#include <iterator>
#include <new>
#include <optional>
#include <utility>

namespace KODI::VIDEO::DOVI
{
namespace
{
constexpr int UNKNOWN = -1;
constexpr int BROKEN = -2;
constexpr int SPACERS = 4;
constexpr int REFRESH_INTERVAL = 4000;

Bytes StartUnit()
{
  return {0, 0, 0, 1, AUD << 1, 1, 0x50};
}

void Append(Bytes& unit, ByteView data)
{
  unit.insert(unit.end(), data.begin(), data.end());
}

// A keyframe can be followed in coding order by pictures shown before it.
// Two keyframes in one access unit coincide only if these counts agree.
int LeadingPictures(const std::deque<Frame>& frames, LayerId id, bool draining)
{
  constexpr size_t MAX_LEADING = 32;
  const auto poc = frames.front().pictures[id].poc;
  for (size_t i = 1; i < frames.size(); ++i)
  {
    const auto& picture = frames[i].pictures[id];
    if (picture.slices.empty())
      return BROKEN;
    if (picture.poc > poc)
      return static_cast<int>(i - 1);
  }
  return draining || frames.size() > MAX_LEADING ? static_cast<int>(frames.size() - 1) : UNKNOWN;
}

std::shared_ptr<const Metadata> ReadMetadata(ByteView payload, bool opened)
{
  constexpr size_t MAX_RPU = 65536;
  if (payload.size() > MAX_RPU * 3 / 2)
    Invalid("RPU too large");
  Bytes rbsp;
  UTILS::BITSTREAM::RemoveEmulationPrevention(payload, 0, rbsp);
  if (rbsp.size() > MAX_RPU)
    Invalid("RPU too large");
  return std::make_shared<Metadata>(Metadata::Parse(rbsp, opened));
}
} // namespace

class CShvcConverter::CImpl
{
public:
  explicit CImpl(Decoder decoder) : m_decoder(decoder) {}

  template<typename Operation>
  Result Run(Operation operation)
  {
    if (error.result != Result::OK)
      return error.result;

    try
    {
      operation();
    }
    catch (const StreamError& failure)
    {
      error = failure;
    }
    catch (const std::bad_alloc&)
    {
      error = {Result::NO_MEMORY, "Out of memory"};
    }
    return error.result;
  }

  void Push(ByteView input, int64_t pts);
  void Drain();
  void Flush();
  FrameRate rate;
  StreamError error{Result::OK, {}};
  std::deque<std::unique_ptr<AccessUnit>> output;

private:
  void ReadNal(ByteView nal, LayerId id, Frame& frame);
  void Advance(bool draining);
  void Start(bool fel);
  void Resume(Frame& frame, int residualLeading, int baseLeading);
  void LeaveResidual();
  void Convert(Frame& frame, bool useResidual);
  void WritePictures(const Frame& frame, bool useResidual);
  void OutputReady(bool all);
  void Composite(HeldPicture& base, HeldPicture* residual);
  void PrimeDecoder();
  void RefreshBuffer(int64_t poc, int64_t pts);
  void QueueGrey(LayerId layer, int64_t poc, int64_t pts);
  void Queue(Bytes unit, int64_t pts, bool key = false);

  const Decoder m_decoder;
  std::array<CLayer, 2> m_layers{CLayer(RESIDUAL), CLayer(BASE)};
  std::deque<Frame> m_frames;
  size_t m_queuedBytes{0};
  bool m_wrapped{false};
  bool m_opened{false};
  bool m_started{false};
  bool m_fel{false};
  unsigned int m_temporalId{0};
  Bytes m_headers;
  Bytes m_compositeHeaders;
  Bytes m_key;
  std::shared_ptr<const Metadata> m_lastMetadata;
  int64_t m_firstPts{0};
  int64_t m_lastPts{0};
  int64_t m_nextPoc{0};
  int64_t m_residualStart{0};
  int64_t m_baseKey{0};
  int64_t m_baseTop{0};
  int64_t m_afterKey{0};
  std::optional<int64_t> m_parked;
  int64_t m_refreshedAt{0};
};

void CShvcConverter::CImpl::ReadNal(ByteView nal, LayerId id, Frame& frame)
{
  if (nal.size() < 2 || (nal[0] & 1) || (nal[1] >> 3))
    return;
  const int type = (nal[0] >> 1) & 63;
  auto& layer = m_layers[id];
  try
  {
    if (type <= RASL_R || (type >= BLA_W_LP && type <= CRA))
    {
      if (!(nal[1] & 7))
        Invalid("Invalid temporal ID");
      layer.ReadSlice(nal, frame, m_frames);
    }
    else if (type == SPS || type == PPS)
      layer.StoreParameterSet(type, nal.subspan(2));
    else if (type == EOS || type == EOB)
      layer.Restart();
    else if (type == RPU && m_wrapped)
      frame.metadata = ReadMetadata(nal.subspan(2), m_opened);
  }
  catch (const StreamError&)
  {
    // Once SHVC is active, a damaged enhancement layer can be skipped until
    // its next keyframe. The base layer must remain decodable throughout.
    if (!m_opened || (id == BASE && type != RPU))
      throw;
    if (type == RPU)
      frame.metadata.reset();
    else
    {
      frame.pictures[RESIDUAL] = {};
      layer.LoseSync();
    }
  }
}

void CShvcConverter::CImpl::Push(ByteView input, int64_t pts)
{
  using namespace UTILS::BITSTREAM;
  Frame frame;
  frame.pts = pts;
  CNalUnitReader reader(NalCodec::HEVC, input, 0);
  NalUnit nal;
  while (reader.Next(nal))
  {
    auto data = WithoutTrailingZeros(nal.data);
    if (nal.type == WRAPPED_EL && data.size() >= 2)
    {
      m_wrapped = true;
      ReadNal(data.subspan(2), RESIDUAL, frame);
    }
    else
      ReadNal(data, BASE, frame);
  }
  if (reader.Error())
    Invalid("Invalid Annex B access unit");
  if (!m_wrapped || frame.pictures[BASE].type < 0)
    return;
  if (!frame.pictures[RESIDUAL].slices.empty() && !frame.metadata && !m_opened)
    Unsupported("Missing Dolby Vision metadata");

  constexpr size_t MAX_QUEUE_BYTES = 64u << 20;
  if (frame.size > MAX_QUEUE_BYTES - m_queuedBytes)
    Unsupported("Too much queued picture data");
  m_queuedBytes += frame.size;
  m_frames.push_back(std::move(frame));
  Advance(false);
}

void CShvcConverter::CImpl::Advance(bool draining)
{
  while (!m_frames.empty())
  {
    auto& frame = m_frames.front();
    const auto& base = frame.pictures[BASE];
    const auto& residual = frame.pictures[RESIDUAL];
    const bool usable = frame.metadata && frame.metadata->weights;
    const bool enter =
        residual.IsKey() && usable && (m_started ? !m_fel && base.poc > 0 : base.IsKey());
    const int baseLeading = LeadingPictures(m_frames, BASE, draining);
    const int residualLeading = LeadingPictures(m_frames, RESIDUAL, draining);
    if (baseLeading == UNKNOWN && base.IsKey() && (enter || base.type == IDR_W_RADL))
      return;
    if (residualLeading == UNKNOWN &&
        (enter || (residual.type == IDR_W_RADL && (m_fel || !m_started))))
      return;

    if (!m_started && base.IsKey())
    {
      if (!m_opened && enter && residualLeading == BROKEN)
        Unsupported("Missing leading enhancement picture");
      const bool aligned = enter && residualLeading == baseLeading;
      if (aligned || m_opened)
      {
        Start(aligned);
        continue;
      }
    }
    if (m_started && base.poc >= 0)
    {
      if (frame.metadata)
        m_lastMetadata = frame.metadata;
      if (enter && residualLeading >= 0)
        Resume(frame, residualLeading, baseLeading);
      if (m_fel &&
          (residual.slices.empty() || (residual.type == IDR_W_RADL && residualLeading == BROKEN) ||
           (residual.poc >= m_residualStart && !usable)))
        LeaveResidual();
      Convert(frame, m_fel && residual.poc >= m_residualStart);
    }
    m_queuedBytes -= frame.size;
    m_frames.pop_front();
  }
}

void CShvcConverter::CImpl::Start(bool fel)
{
  const auto& residual = m_layers[RESIDUAL].GetSequence();
  const auto& base = m_layers[BASE].GetSequence();
  // An extra temporal layer keeps the composites out of motion prediction.
  m_temporalId = 1 + std::max(residual.subLayers, base.subLayers);
  m_headers = SequenceHeaders(residual, base, m_decoder, m_temporalId, rate);
  m_compositeHeaders = CompositeHeaders(residual, m_decoder);
  const auto& first = m_frames.front();
  for (auto id : LAYERS)
  {
    if (fel || id == BASE)
      m_layers[id].Shift(m_frames, -first.pictures[id].poc);
    m_layers[id].Prepare();
  }
  m_firstPts = m_lastPts = first.pts;
  m_started = true;
  m_fel = fel;
  m_nextPoc = m_residualStart = 0;
  PrimeDecoder();
}

void CShvcConverter::CImpl::Resume(Frame& frame, int residualLeading, int baseLeading)
{
  const auto& base = frame.pictures[BASE];
  if (base.IsKey())
    m_residualStart = base.poc - baseLeading + residualLeading;
  else if (m_afterKey && m_afterKey == m_baseTop - m_baseKey)
    m_residualStart = m_baseTop + 1 + residualLeading;
  else
    return;

  auto& residual = frame.pictures[RESIDUAL];
  m_layers[RESIDUAL].Shift(m_frames, m_residualStart - residual.poc);
  residual.references = {};
  m_fel = true;
}

void CShvcConverter::CImpl::LeaveResidual()
{
  m_fel = false;
  OutputReady(false);
}

void CShvcConverter::CImpl::Convert(Frame& frame, bool useResidual)
{
  auto& base = frame.pictures[BASE];
  if (m_parked && base.poc - m_refreshedAt >= REFRESH_INTERVAL)
    RefreshBuffer(base.poc, frame.pts);

  if (useResidual)
  {
    try
    {
      m_layers[RESIDUAL].Hold(frame.pictures[RESIDUAL], frame.pts, frame.metadata, {});
    }
    catch (const StreamError&)
    {
      LeaveResidual();
      useResidual = false;
    }
  }
  try
  {
    m_layers[BASE].Hold(base, frame.pts, m_lastMetadata, m_parked);
  }
  catch (const StreamError&)
  {
    if (!m_fel)
      throw;
    // Release pictures waiting for the residual before retrying the base layer.
    if (useResidual)
      m_layers[RESIDUAL].held.pop_back();
    LeaveResidual();
    useResidual = false;
    m_layers[BASE].Hold(base, frame.pts, m_lastMetadata, m_parked);
  }
  WritePictures(frame, useResidual);
  if (base.IsKey())
  {
    m_baseKey = m_baseTop = base.poc;
    m_afterKey = 0;
  }
  else if (base.poc > m_baseKey)
  {
    m_baseTop = std::max(m_baseTop, base.poc);
    ++m_afterKey;
  }
  OutputReady(false);
}

void CShvcConverter::CImpl::WritePictures(const Frame& frame, bool useResidual)
{
  const auto& base = frame.pictures[BASE];
  const auto& residual = frame.pictures[RESIDUAL];
  auto unit = StartUnit();
  unit.reserve(frame.size + 4096);
  if (base.IsKey())
    Append(unit, m_headers);
  m_layers[RESIDUAL].WriteParameters(unit, useResidual ? &residual : nullptr, base.IsKey(),
                                     m_decoder);
  m_layers[BASE].WriteParameters(unit, &base, base.IsKey(), m_decoder);
  if (base.IsKey())
    Append(unit, m_compositeHeaders);

  if (useResidual)
  {
    m_layers[RESIDUAL].WritePicture(unit, residual, m_decoder);
    if (residual.poc != base.poc)
    {
      // The layers can have different coding orders in the same track.
      int64_t pts = -1;
      if (frame.pts >= 0 && m_firstPts >= 0)
      {
        const auto duration = base.poc ? (frame.pts - m_firstPts) / base.poc : 0;
        pts = static_cast<uint64_t>(frame.pts) +
              (residual.poc - base.poc) * static_cast<uint64_t>(duration);
      }
      Queue(std::move(unit), pts);
      unit = StartUnit();
    }
  }
  m_layers[BASE].WritePicture(unit, base, m_decoder);
  Queue(std::move(unit), frame.pts);
}

// Sending composites in display order leaves the decoder room for the
// original reference pictures and just one finished 4K picture.
void CShvcConverter::CImpl::OutputReady(bool all)
{
  auto& base = m_layers[BASE].held;
  auto& residual = m_layers[RESIDUAL].held;
  const auto reorder = m_layers[BASE].GetSequence().ordering.back().reorder;
  for (;;)
  {
    HeldPicture* next = nullptr;
    unsigned int waiting = 0;
    for (auto& picture : base)
    {
      if (!picture.waiting)
        continue;
      ++waiting;
      if (!next || picture.poc < next->poc)
        next = &picture;
    }
    if (!next || (!all && next->poc > m_nextPoc && waiting <= reorder))
      break;
    const auto match = std::ranges::find_if(
        residual, [&](const auto& picture) { return picture.waiting && picture.poc == next->poc; });
    if (match == residual.end() && m_fel && next->poc >= m_residualStart)
      break;
    m_nextPoc = std::max(m_nextPoc, next->poc + 1);
    Composite(*next, match == residual.end() ? nullptr : &*match);
  }
  if (!m_fel)
    std::erase_if(residual, [](const auto& picture) { return !picture.waiting; });
}

void CShvcConverter::CImpl::Composite(HeldPicture& base, HeldPicture* residual)
{
  auto unit = StartUnit();
  if (residual)
    m_layers[RESIDUAL].WriteComposite(unit, m_decoder, *residual, nullptr, m_temporalId, {});
  const auto* blend = residual ? residual->metadata.get() : nullptr;
  m_layers[BASE].WriteComposite(unit, m_decoder, base, blend, m_temporalId, m_parked);
  const auto* metadata = blend ? blend : base.metadata.get();
  if (metadata)
  {
    const auto& rpu =
        blend && !blend->compositeRpu.empty() ? blend->compositeRpu : metadata->baseRpu;
    AppendNal(unit, RPU, RESIDUAL, 0, rpu);
  }
  if (residual)
  {
    residual->waiting = false;
    residual->metadata.reset();
  }
  base.waiting = false;
  base.metadata.reset();
  m_lastPts = std::max(m_lastPts, base.pts);
  Queue(std::move(unit), base.pts);
}

void CShvcConverter::CImpl::Queue(Bytes unit, int64_t pts, bool key)
{
  output.push_back(std::make_unique<AccessUnit>(std::move(unit), pts, key));
  m_opened = true;
}

void CShvcConverter::CImpl::QueueGrey(LayerId layer, int64_t poc, int64_t pts)
{
  auto unit = StartUnit();
  m_layers[layer].WriteGrey(unit, m_decoder, poc);
  Queue(std::move(unit), pts);
}

// Older LG decoders can release buffer zero twice after a seek. Feed hidden
// pictures in allocation order and keep the last one in that buffer. VX
// needs only the initial random access picture.
void CShvcConverter::CImpl::PrimeDecoder()
{
  struct Step
  {
    int poc;
    std::optional<int> keep{};
  };
  constexpr Step steps[]{{-100}, {-50}, {-49}, {-44}, {-45}, {-47, -45}, {-46}, {-48}};
  int spacer = steps[0].poc + 1;
  for (size_t i = 0; i < std::size(steps); ++i)
  {
    const auto& step = steps[i];
    auto unit = StartUnit();
    const bool key = i == 0;
    if (key)
    {
      Append(unit, m_headers);
      Append(unit, m_compositeHeaders);
      m_layers[RESIDUAL].WriteGrey(unit, m_decoder, step.poc, true);
    }
    m_layers[BASE].WriteGrey(unit, m_decoder, step.poc, key, step.keep);
    if (key)
      m_key = unit;
    Queue(std::move(unit), m_firstPts, key);
    if (m_decoder == Decoder::VX)
      return;
    for (int j = 0; j < SPACERS; ++j)
      QueueGrey(RESIDUAL, spacer++, m_firstPts);
    m_parked = step.poc;
  }
  m_refreshedAt = 0;
}

void CShvcConverter::CImpl::RefreshBuffer(int64_t poc, int64_t pts)
{
  // Renew the hidden reference before its distance exceeds the POC range.
  const auto replacement = poc - REFRESH_INTERVAL / 2;
  for (int pass = 1; pass <= 2; ++pass)
  {
    for (int i = 0; i < SPACERS; ++i)
      QueueGrey(RESIDUAL, replacement - pass * SPACERS + i, pts);
    QueueGrey(BASE, replacement + 2 - pass, pts);
  }
  m_parked = replacement;
  m_refreshedAt = poc;
}

void CShvcConverter::CImpl::Drain()
{
  Run(
      [this]
      {
        Advance(true);
        if (m_started)
        {
          m_fel = false;
          OutputReady(true);
        }
      });
  if (!m_key.empty())
    Queue(std::exchange(m_key, {}), m_lastPts, true);
}

void CShvcConverter::CImpl::Flush()
{
  m_frames.clear();
  m_queuedBytes = 0;
  output.clear();
  for (auto& layer : m_layers)
    layer.Flush();
  m_key.clear();
  m_started = false;
  if (error.result == Result::BAD_DATA)
    error = {Result::OK, {}};
}

CShvcConverter::CShvcConverter(Decoder decoder) : m_impl(std::make_unique<CImpl>(decoder))
{
}
CShvcConverter::~CShvcConverter() = default;

void CShvcConverter::SetFrameRate(uint32_t numerator, uint32_t denominator)
{
  m_impl->rate = {denominator ? numerator : 0, denominator};
}

CShvcConverter::Result CShvcConverter::Push(ByteView input, int64_t pts)
{
  return m_impl->Run([&] { m_impl->Push(input, pts); });
}

std::unique_ptr<CShvcConverter::AccessUnit> CShvcConverter::Pop()
{
  if (m_impl->output.empty())
    return {};
  auto unit = std::move(m_impl->output.front());
  m_impl->output.pop_front();
  return unit;
}

CShvcConverter::Result CShvcConverter::Drain()
{
  try
  {
    m_impl->Drain();
  }
  catch (const std::bad_alloc&)
  {
    m_impl->error = {Result::NO_MEMORY, "Out of memory"};
  }
  return m_impl->error.result;
}

void CShvcConverter::Flush()
{
  m_impl->Flush();
}

std::string_view CShvcConverter::Reason() const
{
  return m_impl->error.reason;
}
} // namespace KODI::VIDEO::DOVI
