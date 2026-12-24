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
#include <utility>
#include <vector>

namespace KODI::VIDEO::DOVI
{
namespace
{
// H.265 section 9.3, binary arithmetic coding tables.
// clang-format off
constexpr uint8_t LPS_RANGE[64][4] = {
  {128, 176, 208, 240}, {128, 167, 197, 227}, {128, 158, 187, 216},
  {123, 150, 178, 205}, {116, 142, 169, 195}, {111, 135, 160, 185},
  {105, 128, 152, 175}, {100, 122, 144, 166}, {95, 116, 137, 158},
  {90, 110, 130, 150}, {85, 104, 123, 142}, {81, 99, 117, 135},
  {77, 94, 111, 128}, {73, 89, 105, 122}, {69, 85, 100, 116},
  {66, 80, 95, 110}, {62, 76, 90, 104}, {59, 72, 86, 99},
  {56, 69, 81, 94}, {53, 65, 77, 89}, {51, 62, 73, 85},
  {48, 59, 69, 80}, {46, 56, 66, 76}, {43, 53, 63, 72},
  {41, 50, 59, 69}, {39, 48, 56, 65}, {37, 45, 54, 62},
  {35, 43, 51, 59}, {33, 41, 48, 56}, {32, 39, 46, 53},
  {30, 37, 43, 50}, {29, 35, 41, 48}, {27, 33, 39, 45},
  {26, 31, 37, 43}, {24, 30, 35, 41}, {23, 28, 33, 39},
  {22, 27, 32, 37}, {21, 26, 30, 35}, {20, 24, 29, 33},
  {19, 23, 27, 31}, {18, 22, 26, 30}, {17, 21, 25, 28},
  {16, 20, 23, 27}, {15, 19, 22, 25}, {14, 18, 21, 24},
  {14, 17, 20, 23}, {13, 16, 19, 22}, {12, 15, 18, 21},
  {12, 14, 17, 20}, {11, 14, 16, 19}, {11, 13, 15, 18},
  {10, 12, 15, 17}, {10, 12, 14, 16}, {9, 11, 13, 15},
  {9, 11, 12, 14}, {8, 10, 12, 14}, {8, 9, 11, 13},
  {7, 9, 11, 12}, {7, 9, 10, 12}, {7, 8, 10, 11},
  {6, 8, 9, 11}, {6, 7, 9, 10}, {6, 7, 8, 9}, {2, 2, 2, 2},
};

constexpr uint8_t NEXT_LPS[64] = {
  0, 0, 1, 2, 2, 4, 4, 5, 6, 7, 8, 9, 9, 11, 11, 12,
  13, 13, 15, 15, 16, 16, 18, 18, 19, 19, 21, 21, 22, 22, 23, 24,
  24, 25, 26, 26, 27, 27, 28, 29, 29, 30, 30, 30, 31, 32, 32, 33,
  33, 33, 34, 34, 35, 35, 35, 36, 36, 36, 37, 37, 37, 38, 38, 63,
};

// clang-format on

struct Context
{
  explicit Context(int init)
  {
    constexpr int QP = 26;
    const int slope = (init >> 4) * 5 - 45;
    const int offset = (init & 15) * 8 - 16;
    const int initial = std::clamp(((slope * QP) >> 4) + offset, 1, 126);
    mps = initial >= 64;
    state = mps ? initial - 64 : 63 - initial;
  }

  unsigned int state;
  bool mps;
};

class CCabac
{
public:
  void Encode(Context& context, bool value)
  {
    const unsigned int lps = LPS_RANGE[context.state][(m_range >> 6) & 3];
    m_range -= lps;
    if (value != context.mps)
    {
      m_low += m_range;
      m_range = lps;
      if (context.state == 0)
        context.mps = !context.mps;
      context.state = NEXT_LPS[context.state];
    }
    else if (context.state < 62)
      ++context.state;

    Normalize();
  }

  void Terminate(bool last)
  {
    m_range -= 2;
    if (last)
    {
      m_low += m_range;
      m_range = 2;
    }
    Normalize();
    if (last)
    {
      Emit((m_low >> 9) & 1);
      m_output.Write((m_low >> 7) | 1, 2);
    }
  }

  void Bypass(bool value)
  {
    m_low = 2 * m_low + (value ? m_range : 0);
    ResolveCarry(512);
  }

  Bytes Finish() && { return std::move(m_output).Take(); }

private:
  void Emit(bool bit)
  {
    if (m_started)
      m_output.Flag(bit);
    m_started = true;
    while (m_pending)
    {
      m_output.Flag(!bit);
      --m_pending;
    }
  }

  void ResolveCarry(unsigned int threshold)
  {
    if (m_low < threshold)
      Emit(false);
    else if (m_low >= 2 * threshold)
    {
      m_low -= 2 * threshold;
      Emit(true);
    }
    else
    {
      m_low -= threshold;
      ++m_pending;
    }
  }

  void Normalize()
  {
    while (m_range < 256)
    {
      ResolveCarry(256);
      m_range <<= 1;
      m_low <<= 1;
    }
  }

  CBitWriter m_output;
  unsigned int m_low{0};
  unsigned int m_range{510};
  unsigned int m_pending{0};
  bool m_started{false};
};

// The two synthetic slices are constant for an entire sequence. A skipped block
// uses its only merge candidate, while DC prediction with zero residual produces grey.
class CSliceEncoder
{
public:
  CSliceEncoder(const Sequence& sequence, bool grey)
    : m_sequence(sequence),
      m_grey(grey),
      m_stride(sequence.width >> sequence.minBlock),
      m_depth(m_stride * (sequence.height >> sequence.minBlock)),
      m_split{Context(grey ? 139 : 107), Context(grey ? 141 : 139), Context(grey ? 157 : 126)}
  {
  }

  Bytes Encode()
  {
    const int block = 1 << m_sequence.ctb;
    for (int y = 0; y < m_sequence.height; y += block)
    {
      for (int x = 0; x < m_sequence.width; x += block)
      {
        EncodeBlock(x, y, m_sequence.ctb, 0);
        m_cabac.Terminate(x + block >= m_sequence.width && y + block >= m_sequence.height);
      }
    }
    return std::move(m_cabac).Finish();
  }

private:
  void EmptyTransform(int logSize, int depth)
  {
    if (logSize <= m_sequence.maxTransform && logSize > m_sequence.minTransform &&
        depth < m_sequence.intraDepth)
      m_cabac.Encode(m_splitTransform[5 - logSize], false);
    if (depth == 0)
    {
      m_cabac.Encode(m_chromaCbf, false);
      m_cabac.Encode(m_chromaCbf, false);
    }
    if (logSize <= m_sequence.maxTransform)
      m_cabac.Encode(m_lumaCbf[depth == 0], false);
    else
      for (int i = 0; i < 4; ++i)
        EmptyTransform(logSize - 1, depth + 1);
  }

  void EncodeBlock(int x, int y, int logSize, int depth)
  {
    if (x >= m_sequence.width || y >= m_sequence.height)
      return;

    const int size = 1 << logSize;
    if (x + size > m_sequence.width || y + size > m_sequence.height)
    {
      const int half = size / 2;
      for (int dy : {0, half})
        for (int dx : {0, half})
          EncodeBlock(x + dx, y + dy, logSize - 1, depth + 1);
      return;
    }

    const int index = (y >> m_sequence.minBlock) * m_stride + (x >> m_sequence.minBlock);
    if (logSize > m_sequence.minBlock)
    {
      const int split =
          (x > 0 && m_depth[index - 1] > depth) + (y > 0 && m_depth[index - m_stride] > depth);
      m_cabac.Encode(m_split[split], false);
    }
    if (m_grey)
    {
      if (logSize == m_sequence.minBlock)
        m_cabac.Encode(m_partition, true);
      if (logSize >= m_sequence.pcmMin && logSize <= m_sequence.pcmMax)
        m_cabac.Terminate(false);
      m_cabac.Encode(m_lumaMode, true);
      m_cabac.Bypass(true);
      m_cabac.Bypass(false);
      m_cabac.Encode(m_chromaMode, false);
      EmptyTransform(logSize, 0);
    }
    else
      m_cabac.Encode(m_skip[(x > 0) + (y > 0)], true);

    const int blocks = size >> m_sequence.minBlock;
    for (int i = 0; i < blocks; ++i)
      std::fill_n(m_depth.begin() + index + i * m_stride, blocks, depth);
  }

  const Sequence& m_sequence;
  bool m_grey;
  int m_stride;
  std::vector<uint8_t> m_depth;
  CCabac m_cabac;
  std::array<Context, 3> m_split;
  std::array<Context, 3> m_skip{Context(197), Context(185), Context(201)};
  std::array<Context, 3> m_splitTransform{Context(153), Context(138), Context(138)};
  std::array<Context, 2> m_lumaCbf{Context(111), Context(141)};
  Context m_partition{184};
  Context m_lumaMode{184};
  Context m_chromaMode{63};
  Context m_chromaCbf{94};
};
} // namespace

Bytes EncodeSlice(const Sequence& sequence, bool grey)
{
  return CSliceEncoder(sequence, grey).Encode();
}
} // namespace KODI::VIDEO::DOVI
