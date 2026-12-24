/*
 *  Copyright (C) 2026 Josip Papež
 *  Modified by Team Kodi, December 2026.
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace KODI::VIDEO::DOVI
{
//! Converts a single-track Profile 7 Annex B stream into two-layer HEVC in display order.
class CShvcConverter
{
public:
  enum class Decoder
  {
    LEGACY,
    VX
  };
  enum class Result
  {
    OK,
    BAD_DATA,
    UNSUPPORTED,
    NO_MEMORY
  };

  struct AccessUnit
  {
    std::vector<uint8_t> data;
    int64_t pts;
    bool key;
  };

  explicit CShvcConverter(Decoder decoder);
  ~CShvcConverter();

  void SetFrameRate(uint32_t numerator, uint32_t denominator);
  Result Push(std::span<const uint8_t> accessUnit, int64_t pts);
  //! Take all available output after each Push or Drain, including on error.
  std::unique_ptr<AccessUnit> Pop();
  Result Drain();
  //! Discard pictures on seek while preserving parameter sets and the decoder's layer mode.
  void Flush();
  std::string_view Reason() const;

private:
  class CImpl;
  std::unique_ptr<CImpl> m_impl;
};
} // namespace KODI::VIDEO::DOVI
