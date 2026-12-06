/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Interpreter.h"

#include "interfaces/generic/IPythonInvoker.h"
#include "interfaces/legacy/CallbackFunction.h"
#include "interfaces/python/PythonToCppException.h"
#include "utils/log.h"

#include <pybind11/embed.h>
#include <pybind11/subinterpreter.h>

namespace KODI::PYTHON
{
namespace
{
constexpr PyInterpreterConfig SHARED_GIL_CONFIG{
    .use_main_obmalloc = 1,
    .allow_fork = 1,
    .allow_exec = 1,
    .allow_threads = 1,
    .allow_daemon_threads = 1,
    .check_multi_interp_extensions = 0,
    .gil = PyInterpreterConfig_SHARED_GIL,
};
constexpr PyInterpreterConfig OWN_GIL_CONFIG{
    .use_main_obmalloc = 0,
    .allow_fork = 0,
    .allow_exec = 0,
    .allow_threads = 1,
    .allow_daemon_threads = 1,
    .check_multi_interp_extensions = 1,
    .gil = PyInterpreterConfig_OWN_GIL,
};
}

struct Interpreter::State
{
  explicit State(InterpreterMode mode)
    : interpreter(pybind11::subinterpreter::create(
          mode == InterpreterMode::OWN_GIL ? OWN_GIL_CONFIG : SHARED_GIL_CONFIG))
  {
  }

  pybind11::subinterpreter interpreter;
  pybind11::subinterpreter_thread_state thread{interpreter};
};

Interpreter::Interpreter(InterpreterMode mode) : m_state(std::make_unique<State>(mode))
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
