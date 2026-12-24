/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "ShvcConverter.h"
#include "utils/BitStream/BitReader.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace KODI::VIDEO::DOVI
{
using Bytes = std::vector<uint8_t>;
using ByteView = std::span<const uint8_t>;

struct StreamError
{
  CShvcConverter::Result result;
  std::string_view reason;
};

[[noreturn]] inline void Invalid(std::string_view reason)
{
  throw StreamError{CShvcConverter::Result::BAD_DATA, reason};
}

[[noreturn]] inline void Unsupported(std::string_view reason)
{
  throw StreamError{CShvcConverter::Result::UNSUPPORTED, reason};
}

class CBitWriter
{
public:
  void Write(uint32_t value, unsigned int count)
  {
    while (count > 0)
    {
      if (m_free == 0)
      {
        m_bytes.push_back(0);
        m_free = 8;
      }
      const unsigned int n = std::min(count, m_free);
      count -= n;
      m_free -= n;
      m_bytes.back() |= ((value >> count) & ((1U << n) - 1)) << m_free;
    }
  }

  void Flag(bool value) { Write(value, 1); }

  void WriteUE(uint32_t value)
  {
    if (value == UINT32_MAX)
      Invalid("Exp-Golomb value too large");
    const unsigned int bits = std::bit_width(value + 1);
    Write(0, bits - 1);
    Write(value + 1, bits);
  }

  void WriteSE(int value) { WriteUE(value > 0 ? 2 * value - 1 : -2 * value); }

  void Copy(ByteView source, size_t first, size_t end)
  {
    if (end < first || end > source.size() * 8)
      Invalid("Invalid bit range");
    CBitReader reader(source);
    reader.SkipBits(first);
    while (reader.Position() < end)
    {
      const auto count = static_cast<unsigned int>(std::min<size_t>(32, end - reader.Position()));
      Write(reader.ReadBits(count), count);
    }
  }

  void Align() { m_free = 0; }
  void AlignWithOnes() { Write(0xff, m_free); }
  void EndRBSP()
  {
    Flag(true);
    Align();
  }
  ByteView Data() const { return m_bytes; }
  Bytes Take() && { return std::move(m_bytes); }

private:
  Bytes m_bytes;
  unsigned int m_free{0};
};
} // namespace KODI::VIDEO::DOVI
