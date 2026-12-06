/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <functional>
#include <memory>

using PyThreadState = struct _ts;

namespace XBMCAddon
{
class Callback;
}

namespace KODI::PYTHON
{
enum class InterpreterMode;

class Interpreter
{
public:
  explicit Interpreter(InterpreterMode mode);
  ~Interpreter();

  PyThreadState* GetThreadState() const;
  void Run(const std::function<void()>& function);

private:
  struct State;
  const std::unique_ptr<State> m_state;
};

void ExecuteCallback(XBMCAddon::Callback& callback);
void FinalizeRuntime();
} // namespace KODI::PYTHON
