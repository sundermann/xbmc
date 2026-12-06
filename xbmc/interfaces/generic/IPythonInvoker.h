/*
 *  Copyright (C) 2013-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "addons/IAddon.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

class CPythonScriptWorker;

namespace KODI::PYTHON
{
enum class InterpreterMode
{
  SHARED_GIL,
  OWN_GIL
};
} // namespace KODI::PYTHON

typedef enum
{
  InvokerStateUninitialized,
  InvokerStateInitialized,
  InvokerStateRunning,
  InvokerStateStopping,
  InvokerStateScriptDone,
  InvokerStateExecutionDone,
  InvokerStateFailed
} InvokerState;

class IPythonInvoker
{
public:
  virtual ~IPythonInvoker() = default;

  virtual bool Execute(const std::string& script,
                       const std::vector<std::string>& arguments = std::vector<std::string>());
  virtual bool Stop(bool abort = false);
  virtual bool RequestStop() { return Stop(false); }
  virtual bool Interrupt() { return true; }
  virtual bool IsStopping() const;

  void SetId(int id) { m_id = id; }
  int GetId() const { return m_id; }
  const ADDON::AddonPtr& GetAddon() const { return m_addon; }
  void SetAddon(const ADDON::AddonPtr& addon) { m_addon = addon; }
  void SetMode(KODI::PYTHON::InterpreterMode mode) { m_mode = mode; }
  KODI::PYTHON::InterpreterMode GetMode() const { return m_mode; }
  InvokerState GetState() const { return m_state; }
  bool IsActive() const;
  bool IsRunning() const;
  void Reset() { m_state = InvokerStateUninitialized; }

protected:
  friend class CPythonScriptWorker;

  virtual bool execute(const std::string& script, const std::vector<std::string>& arguments) = 0;
  virtual bool stop(bool abort) = 0;

  virtual void onExecutionFailed() {}
  virtual void onExecutionDone() {}

  void setState(InvokerState state);

  ADDON::AddonPtr m_addon;

private:
  int m_id = -1;
  KODI::PYTHON::InterpreterMode m_mode{KODI::PYTHON::InterpreterMode::SHARED_GIL};
  //! Set by the thread running the script, and read by others as it runs
  std::atomic<InvokerState> m_state{InvokerStateUninitialized};
};
