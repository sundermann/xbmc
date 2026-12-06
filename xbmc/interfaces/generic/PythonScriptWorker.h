/*
 *  Copyright (C) 2013-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/generic/IPythonInvoker.h"
#include "threads/Thread.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

class CScriptInvocationManager;

class CPythonScriptWorker : protected CThread
{
public:
  CPythonScriptWorker(std::unique_ptr<IPythonInvoker> invoker,
                      CScriptInvocationManager& invocationManager,
                      int id,
                      std::string script,
                      bool reusable);
  ~CPythonScriptWorker() override;

  int GetId() const { return m_invoker->GetId(); }
  const ADDON::AddonPtr& GetAddon() const { return m_addon; }
  InvokerState GetState() const { return m_invoker->GetState(); }
  KODI::PYTHON::InterpreterMode GetMode() const { return m_invoker->GetMode(); }

  bool Reusable(const std::string& script) const
  {
    // Not while a run given to it is yet to start, as its last run's state is still to be reset
    return !m_bStop && !m_restart && m_reusable && GetState() == InvokerStateScriptDone &&
           m_script == script;
  };
  void Release();
  void Execute(const ADDON::AddonPtr& addon, const std::vector<std::string>& arguments);
  bool Stop(bool wait);
  bool RequestStop();
  void Interrupt() { m_invoker->Interrupt(); }
  //! Whether a run given to it is yet to start
  bool RunPending() const { return m_restart; }

  /*!
   * \brief Wait for the thread to end.
   * \param timeout How long to wait at most.
   * \return True if the thread is not running.
   */
  bool WaitForExit(std::chrono::milliseconds timeout)
  {
    return CThread::Join(timeout) || !CThread::IsRunning();
  }

protected:
  void Process() override;
  void OnExit() override;

private:
  const std::unique_ptr<IPythonInvoker> m_invoker;
  CScriptInvocationManager& m_invocationManager;
  const std::string m_script;
  ADDON::AddonPtr m_addon;
  std::vector<std::string> m_args;

  std::mutex m_mutex;
  std::condition_variable m_condition;
  //! Serializes stop() calls; m_mutex is held by the run loop while waiting
  std::recursive_mutex m_stopMutex;
  bool m_stopping{false};
  std::atomic<bool> m_restart{false};
  //! Read by the manager as its last run ends
  std::atomic<bool> m_reusable{false};
  bool m_failed{false};
};
