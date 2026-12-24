/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "DolbyVisionFELWebOS.h"

#include "DolbyVision/ShvcConverter.h"
#include "utils/BitStream/BitstreamConverter.h"
#include "utils/log.h"

#include "platform/linux/WebOSTVPlatformConfig.h"

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <gst/gst.h>

namespace
{
using KODI::VIDEO::DOVI::CShvcConverter;

// Some webOS 25 models already use the decoder shipped with webOS 26.
bool UsesNewDecoder()
{
  if (WebOSTVPlatformConfig::GetWebOSVersion() >= 11)
    return true;

  for (const char* path : {"/lib/firmware/vdec.bin", "/usr/lib/firmware/vdec.bin"})
  {
    g_autoptr(GMappedFile) firmware = g_mapped_file_new(path, false, nullptr);
    if (firmware)
    {
      const std::string_view data{g_mapped_file_get_contents(firmware),
                                  g_mapped_file_get_length(firmware)};
      return data.find("vx_codec") != std::string_view::npos;
    }
  }
  return false;
}

class CFELConverter
{
public:
  explicit CFELConverter(GstPad* sink) : m_sink(sink, gst_object_unref)
  {
    static const auto decoder =
        UsesNewDecoder() ? CShvcConverter::Decoder::VX : CShvcConverter::Decoder::LEGACY;
    m_converter.emplace(decoder);
    m_fallback.SetConvertDovi(true);
  }

  static GstPadProbeReturn Probe(GstPad*, GstPadProbeInfo* info, gpointer data)
  {
    auto& self = *static_cast<CFELConverter*>(data);
    if (GST_PAD_PROBE_INFO_TYPE(info) & GST_PAD_PROBE_TYPE_BUFFER)
    {
      g_autoptr(GstBuffer) buffer = GST_PAD_PROBE_INFO_BUFFER(info);
      GST_PAD_PROBE_INFO_FLOW_RETURN(info) = self.Convert(buffer);
      return GST_PAD_PROBE_HANDLED;
    }
    return self.HandleEvent(GST_PAD_PROBE_INFO_EVENT(info));
  }

private:
  enum class Mode
  {
    PROBING,
    FEL,
    SINGLE_LAYER
  };

  GstPadProbeReturn HandleEvent(GstEvent* event)
  {
    switch (GST_EVENT_TYPE(event))
    {
      case GST_EVENT_STREAM_START:
      case GST_EVENT_FLUSH_START:
        return GST_PAD_PROBE_OK;
      case GST_EVENT_FLUSH_STOP:
        std::erase_if(
            m_pending, [](const auto& item)
            { return !GST_IS_EVENT(item.get()) || GST_EVENT_TYPE(item.get()) != GST_EVENT_CAPS; });
        if (m_converter)
          m_converter->Flush();
        m_discontinuity = true;
        m_endSequence = false;
        return GST_PAD_PROBE_OK;
      case GST_EVENT_EOS:
        if (m_converter)
        {
          m_converter->Drain();
          PushUnits(GST_CLOCK_TIME_NONE);
          if (m_mode == Mode::PROBING)
            SelectMode(Mode::SINGLE_LAYER);
        }
        return GST_PAD_PROBE_OK;
      case GST_EVENT_CAPS:
        if (m_mode == Mode::PROBING)
        {
          GstCaps* caps{};
          gst_event_parse_caps(event, &caps);
          int num, den;
          if (gst_structure_get_fraction(gst_caps_get_structure(caps, 0), "framerate", &num,
                                         &den) &&
              num > 0 && den > 0)
            m_converter->SetFrameRate(num, den);
        }
        break;
      default:
        break;
    }

    // LG opens its decoder on CAPS. Hold serialized events until the first usable SHVC unit.
    if (m_mode == Mode::PROBING && GST_EVENT_IS_SERIALIZED(event))
    {
      m_pending.emplace_back(GST_MINI_OBJECT_CAST(event), gst_mini_object_unref);
      return GST_PAD_PROBE_HANDLED;
    }
    return GST_PAD_PROBE_OK;
  }

  GstFlowReturn SelectMode(Mode mode)
  {
    m_mode = mode;
    if (mode == Mode::FEL)
    {
      g_autoptr(GstElement) decoder = gst_pad_get_parent_element(m_sink.get());
      if (!decoder)
        return GST_FLOW_FLUSHING;
      g_object_set(decoder, "shvc-layer", "el", nullptr);
      CLog::LogF(LOGDEBUG, "Using SHVC for Dolby Vision FEL");
    }
    else
    {
      CLog::LogF(LOGDEBUG, "Using single-layer Dolby Vision: {}", m_converter->Reason());
      m_converter.reset();
    }

    GstFlowReturn result = GST_FLOW_OK;
    for (auto& item : m_pending)
    {
      if (GST_IS_EVENT(item.get()))
      {
        if (!gst_pad_send_event(m_sink.get(), GST_EVENT_CAST(item.release())))
          result = GST_FLOW_NOT_NEGOTIATED;
      }
      else if (mode == Mode::SINGLE_LAYER && result == GST_FLOW_OK)
        result = PushSingleLayer(GST_BUFFER_CAST(item.get()));
    }
    m_pending.clear();
    return result;
  }

  GstFlowReturn PushSingleLayer(GstBuffer* input)
  {
    GstMapInfo map;
    if (!gst_buffer_map(input, &map, GST_MAP_READ))
      return GST_FLOW_ERROR;
    const bool converted = m_fallback.ConvertAnnexB(AV_CODEC_ID_HEVC, {map.data, map.size});
    gst_buffer_unmap(input, &map);
    if (!converted)
      return GST_FLOW_OK;

    const size_t size = m_fallback.GetConvertSize();
    GstBuffer* output = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(output, 0, m_fallback.GetConvertBuffer(), size);
    gst_buffer_copy_into(output, input, GST_BUFFER_COPY_METADATA, 0, -1);
    return gst_pad_chain(m_sink.get(), output);
  }

  GstFlowReturn PushUnits(GstClockTime duration)
  {
    GstFlowReturn result = GST_FLOW_OK;
    while (auto unit = m_converter->Pop())
    {
      auto* owner = unit.release();
      auto& bytes = owner->data;
      g_autoptr(GstBuffer) output = gst_buffer_new_wrapped_full(
          GST_MEMORY_FLAG_READONLY, bytes.data(), bytes.size(), 0, bytes.size(), owner,
          [](gpointer data) { delete static_cast<CShvcConverter::AccessUnit*>(data); });
      if (m_mode == Mode::PROBING)
        result = SelectMode(Mode::FEL);
      if (result != GST_FLOW_OK)
        continue;

      if (m_endSequence)
      {
        // End both HEVC layers before resuming at the next keyframe after corrupt data.
        static uint8_t endSequence[]{0, 0, 0, 1, 0x48, 1, 0, 0, 0, 1, 0x48, 9};
        gst_buffer_prepend_memory(output,
                                  gst_memory_new_wrapped(GST_MEMORY_FLAG_READONLY, endSequence,
                                                         sizeof(endSequence), 0,
                                                         sizeof(endSequence), nullptr, nullptr));
        m_endSequence = false;
      }
      GST_BUFFER_PTS(output) = owner->pts < 0 ? GST_CLOCK_TIME_NONE : owner->pts;
      GST_BUFFER_DURATION(output) = duration;
      if (!owner->key)
        GST_BUFFER_FLAG_SET(output, GST_BUFFER_FLAG_DELTA_UNIT);
      if (m_discontinuity)
        GST_BUFFER_FLAG_SET(output, GST_BUFFER_FLAG_DISCONT);
      m_discontinuity = false;
      result = gst_pad_chain(m_sink.get(), g_steal_pointer(&output));
    }
    return result;
  }

  GstFlowReturn Convert(GstBuffer* input)
  {
    if (m_mode == Mode::SINGLE_LAYER)
      return PushSingleLayer(input);

    GstMapInfo map;
    if (!gst_buffer_map(input, &map, GST_MAP_READ))
      return GST_FLOW_ERROR;
    const int64_t pts =
        GST_BUFFER_PTS_IS_VALID(input) ? static_cast<int64_t>(GST_BUFFER_PTS(input)) : -1;
    const auto status = m_converter->Push({map.data, map.size}, pts);
    gst_buffer_unmap(input, &map);

    if (m_mode == Mode::PROBING)
    {
      m_pending.emplace_back(GST_MINI_OBJECT_CAST(gst_buffer_ref(input)), gst_mini_object_unref);
      if (status != CShvcConverter::Result::OK || m_pending.size() > 32)
        return SelectMode(Mode::SINGLE_LAYER);
    }

    const auto result = PushUnits(GST_BUFFER_DURATION(input));
    if (status == CShvcConverter::Result::OK || result != GST_FLOW_OK)
      return result;

    CLog::LogF(LOGWARNING, "SHVC conversion failed: {}", m_converter->Reason());
    if (status != CShvcConverter::Result::BAD_DATA)
      return GST_FLOW_ERROR;

    m_converter->Flush();
    m_discontinuity = true;
    m_endSequence = true;
    return GST_FLOW_OK;
  }

  std::unique_ptr<GstPad, decltype(&gst_object_unref)> m_sink;
  std::optional<CShvcConverter> m_converter;
  std::vector<std::unique_ptr<GstMiniObject, decltype(&gst_mini_object_unref)>> m_pending;
  CBitstreamConverter m_fallback;
  Mode m_mode{Mode::PROBING};
  bool m_discontinuity{true};
  bool m_endSequence{false};
};
} // namespace

bool KODI::WEBOS::AttachDolbyVisionFEL(void* parser, void* decoder)
{
  if (!GST_IS_ELEMENT(parser) || !GST_IS_ELEMENT(decoder) ||
      !g_object_class_find_property(G_OBJECT_GET_CLASS(decoder), "shvc-layer"))
    return false;

  g_autoptr(GstPad) src = gst_element_get_static_pad(GST_ELEMENT(parser), "src");
  g_autoptr(GstPad) sink = src ? gst_pad_get_peer(src) : nullptr;
  g_autoptr(GstElement) peer = sink ? gst_pad_get_parent_element(sink) : nullptr;
  if (peer != decoder)
    return false;

  auto converter = std::make_unique<CFELConverter>(g_steal_pointer(&sink));
  constexpr auto events =
      static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM |
                                   GST_PAD_PROBE_TYPE_EVENT_FLUSH);
  if (!gst_pad_add_probe(src, events, CFELConverter::Probe, converter.get(),
                         [](gpointer data) { delete static_cast<CFELConverter*>(data); }))
    return false;

  converter.release();
  return true;
}
