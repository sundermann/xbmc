/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "cores/VideoPlayer/DolbyVision/Hevc.h"
#include "cores/VideoPlayer/DolbyVision/ShvcConverter.h"
#include "utils/BitStream/NalUnits.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

#include <gtest/gtest.h>

namespace
{
using KODI::VIDEO::DOVI::CShvcConverter;
using KODI::VIDEO::DOVI::LayerId;
using KODI::VIDEO::DOVI::NalType;
using namespace KODI::UTILS::BITSTREAM;

// Synthetic Main 10 parameter sets and IDR headers. Single-byte payloads
// identify each layer. The FEL RPU scales luma by 7/8 and shifts Cb by 1/16.
constexpr uint8_t BASE[]{0x00, 0x00, 0x01, 0x42, 0x01, 0x01, 0x02, 0x20, 0x00, 0x00,
                         0x03, 0x00, 0x90, 0x00, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00,
                         0x99, 0xa0, 0x01, 0xe0, 0x20, 0x02, 0x1c, 0x4d, 0x94, 0x5e,
                         0x49, 0x34, 0x82, 0x00, 0x00, 0x01, 0x44, 0x01, 0xc0, 0x71,
                         0x80, 0x12, 0x00, 0x00, 0x01, 0x28, 0x01, 0xaf, 0xba};
constexpr uint8_t ENHANCEMENT[]{
    0x00, 0x00, 0x01, 0x7e, 0x01, 0x42, 0x01, 0x01, 0x02, 0x20, 0x00, 0x00, 0x03, 0x00, 0x90,
    0x00, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00, 0x99, 0xa0, 0x03, 0xc0, 0x80, 0x10, 0xe4, 0xd9,
    0x45, 0xe4, 0x93, 0x48, 0x20, 0x00, 0x00, 0x01, 0x7e, 0x01, 0x44, 0x01, 0xc0, 0x71, 0x80,
    0x12, 0x00, 0x00, 0x01, 0x7e, 0x01, 0x28, 0x01, 0xaf, 0xec, 0x00, 0x00, 0x01, 0x7c, 0x01,
    0x19, 0x08, 0x09, 0x08, 0x40, 0xe0, 0xd9, 0x42, 0x3c, 0x00, 0xff, 0xe0, 0x07, 0xff, 0x00,
    0x3f, 0xf0, 0x00, 0x7f, 0xfe, 0x80, 0x03, 0xc0, 0x0d, 0x10, 0x02, 0x00, 0x06, 0x80, 0x01,
    0x00, 0x02, 0x00, 0xc0, 0x02, 0x00, 0x88, 0x00, 0x20, 0x0c, 0x00, 0x20, 0x08, 0x80, 0x02,
    0x00, 0xc0, 0x02, 0x00, 0x88, 0x00, 0x00, 0x4d, 0xbc, 0x01, 0x09, 0x80};

// The composite keeps the luma curve and absorbs the Cb shift into prediction.
constexpr uint8_t COMPOSITE_RPU[]{0x7c, 0x01, 0x19, 0x08, 0x09, 0x08, 0x40, 0xe0, 0xd9,
                                  0x41, 0x3c, 0x00, 0xff, 0xe0, 0x07, 0xff, 0x00, 0x3f,
                                  0xff, 0x40, 0x01, 0xe0, 0x06, 0x80, 0x01, 0x00, 0x03,
                                  0x40, 0x00, 0x80, 0x00, 0x5a, 0xfa, 0x8c, 0x19, 0x80};

std::vector<uint8_t> Keyframe()
{
  std::vector<uint8_t> frame(std::begin(BASE), std::end(BASE));
  frame.insert(frame.end(), std::begin(ENHANCEMENT), std::end(ENHANCEMENT));
  return frame;
}

TEST(TestShvcConverter, RewritesLayersAndOutputsComposite)
{
  for (const auto decoder : {CShvcConverter::Decoder::LEGACY, CShvcConverter::Decoder::VX})
  {
    CShvcConverter converter(decoder);
    ASSERT_EQ(CShvcConverter::Result::OK, converter.Push(Keyframe(), 42)) << converter.Reason();
    EXPECT_FALSE(converter.Pop());
    ASSERT_EQ(CShvcConverter::Result::OK, converter.Drain()) << converter.Reason();

    const int priming = decoder == CShvcConverter::Decoder::VX ? 1 : 40;
    for (int i = 0; i < priming; ++i)
    {
      const auto unit = converter.Pop();
      ASSERT_TRUE(unit);
      EXPECT_EQ(i == 0, unit->key);
      EXPECT_EQ(42, unit->pts);
    }

    auto coded = converter.Pop();
    ASSERT_TRUE(coded);
    CNalUnitReader reader(NalCodec::HEVC, coded->data, 0);
    NalUnit nal;
    std::vector<uint8_t> payloads;
    while (reader.Next(nal))
    {
      if (nal.type == NalType::CRA)
      {
        EXPECT_EQ(payloads.size(), nal.layerId);
        const auto data = WithoutTrailingZeros(nal.data);
        ASSERT_GT(data.size(), 2u);
        payloads.push_back(data.back());
      }
    }
    EXPECT_EQ((std::vector<uint8_t>{0xec, 0xba}), payloads);

    auto composite = converter.Pop();
    ASSERT_TRUE(composite);
    EXPECT_EQ(42, composite->pts);
    EXPECT_FALSE(composite->key);
    CNalUnitReader output(NalCodec::HEVC, composite->data, 0);
    std::vector<uint8_t> types;
    while (output.Next(nal))
    {
      types.push_back(nal.type);
      if (nal.type == NalType::RPU)
      {
        EXPECT_TRUE(std::ranges::equal(WithoutTrailingZeros(nal.data), COMPOSITE_RPU));
      }
    }
    EXPECT_EQ(
        (std::vector<uint8_t>{NalType::AUD, NalType::TRAIL_N, NalType::TRAIL_N, NalType::RPU}),
        types);

    auto end = converter.Pop();
    ASSERT_TRUE(end);
    EXPECT_TRUE(end->key);
    EXPECT_FALSE(converter.Pop());
  }
}

TEST(TestShvcConverter, RejectsInvalidRpuBeforeOpeningDecoder)
{
  CShvcConverter converter(CShvcConverter::Decoder::VX);
  auto frame = Keyframe();
  frame[frame.size() - 2] ^= 1;
  EXPECT_EQ(CShvcConverter::Result::BAD_DATA, converter.Push(frame, 0));
  EXPECT_FALSE(converter.Pop());
  converter.Flush();
  EXPECT_EQ(CShvcConverter::Result::OK, converter.Push(Keyframe(), 42));
  EXPECT_EQ(CShvcConverter::Result::OK, converter.Drain());
  EXPECT_TRUE(converter.Pop());
}

TEST(TestShvcConverter, ResumesWithBaseLayerAfterSeek)
{
  CShvcConverter converter(CShvcConverter::Decoder::VX);
  ASSERT_EQ(CShvcConverter::Result::OK, converter.Push(Keyframe(), 42));
  ASSERT_EQ(CShvcConverter::Result::OK, converter.Drain());
  converter.Flush();
  ASSERT_EQ(CShvcConverter::Result::OK, converter.Push(BASE, 123));
  ASSERT_EQ(CShvcConverter::Result::OK, converter.Drain());
  auto key = converter.Pop();
  ASSERT_TRUE(key);
  EXPECT_TRUE(key->key);
  EXPECT_EQ(123, key->pts);
  ASSERT_TRUE(converter.Pop());
  auto composite = converter.Pop();
  ASSERT_TRUE(composite);
  EXPECT_EQ(123, composite->pts);
  CNalUnitReader output(NalCodec::HEVC, composite->data, 0);
  NalUnit nal;
  ASSERT_TRUE(output.Next(nal));
  EXPECT_EQ(NalType::AUD, nal.type);
  ASSERT_TRUE(output.Next(nal));
  EXPECT_EQ(NalType::TRAIL_N, nal.type);
  EXPECT_EQ(LayerId::BASE, nal.layerId);
}
} // namespace
