/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Interpreter.h"

#include "interfaces/legacy/CallbackFunction.h"
#include "interfaces/python/PythonToCppException.h"
#include "utils/log.h"

#include <pybind11/embed.h>
#include <pybind11/subinterpreter.h>

namespace KODI::PYTHON
{
namespace
{
constexpr PyInterpreterConfig SCRIPT_CONFIG{
    .use_main_obmalloc = 1,
    .allow_fork = 1,
    .allow_exec = 1,
    .allow_threads = 1,
    .allow_daemon_threads = 1,
    .check_multi_interp_extensions = 0,
    .gil = PyInterpreterConfig_SHARED_GIL,
};
}

struct Interpreter::State
{
  pybind11::subinterpreter interpreter{pybind11::subinterpreter::create(SCRIPT_CONFIG)};
  pybind11::subinterpreter_thread_state thread{interpreter};
};

Interpreter::Interpreter() : m_state(std::make_unique<State>())
{
}

Interpreter::~Interpreter() = default;

PyThreadState* Interpreter::GetThreadState() const
{
  return m_state->thread.raw_thread_state();
}

void Interpreter::Run(const std::function<void()>& function)
{
  const pybind11::subinterpreter_scoped_activate activation(m_state->thread);
  function();
}

void ExecuteCallback(XBMCAddon::Callback& callback)
{
  try
  {
    callback.executeCallback();
  }
  catch (pybind11::error_already_set& e)
  {
    // Let the interrupt reach the script even when it arrives inside a callback.
    if (e.matches(PyExc_SystemExit))
      throw;
    e.restore();
    PythonBindings::PythonToCppException().LogThrowMessage();
  }
  catch (const XbmcCommons::Exception& e)
  {
    e.LogThrowMessage();
  }
  catch (...)
  {
    CLog::Log(LOGERROR, "Unknown exception while executing an add-on callback");
  }
}

void FinalizeRuntime()
{
  pybind11::finalize_interpreter();
}
} // namespace KODI::PYTHON
