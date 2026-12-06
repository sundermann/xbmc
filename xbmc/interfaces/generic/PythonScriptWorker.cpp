/*
 *  Copyright (C) 2013-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PythonScriptWorker.h"

#include "ScriptInvocationManager.h"
#include "utils/log.h"

#include <exception>
#include <utility>

CPythonScriptWorker::CPythonScriptWorker(std::unique_ptr<IPythonInvoker> invoker,
                                         CScriptInvocationManager& invocationManager,
                                         int id,
                                         std::string script,
                                         bool reusable)
  : CThread("PythonScript"),
    m_invoker(std::move(invoker)),
    m_invocationManager(invocationManager),
    m_script(std::move(script)),
    m_reusable(reusable)
{
  m_invoker->SetId(id);
}

CPythonScriptWorker::~CPythonScriptWorker()
{
  Stop(true);
}

void CPythonScriptWorker::Release()
{
  {
    // Under the lock the thread waits with, so that it can't be told between looking and waiting
    std::unique_lock<std::mutex> lock(m_mutex);
    m_bStop = true;
  }
  m_condition.notify_one();
}

void CPythonScriptWorker::Execute(const ADDON::AddonPtr& addon,
                                  const std::vector<std::string>& arguments)
{
  {
    std::unique_lock<std::mutex> lck(m_mutex);
    m_addon = addon;
    m_args = arguments;
    if (CThread::IsRunning())
    {
      m_restart = true;
      m_condition.notify_one();
      return;
    }
  }
  Create();
}

bool CPythonScriptWorker::Stop(bool wait)
{
  std::lock_guard stopLock(m_stopMutex);
  // A Python stop can pump messages that request another stop on this thread.
  if (m_stopping)
    return true;

  if (!CThread::IsRunning())
    return false;

  struct ResetStopFlag
  {
    bool& flag;
    ~ResetStopFlag() { flag = false; }
  };
  m_stopping = true;
  const ResetStopFlag resetStopFlag{m_stopping};

  Release();

  bool result = true;
  if (m_invoker->GetState() < InvokerStateExecutionDone)
  {
    result = m_invoker->Stop(wait);
  }
  // stop the thread
  CThread::StopThread(wait);

  return result;
}

bool CPythonScriptWorker::RequestStop()
{
  Release();
  // The application thread may be joining us from inside a modal dialog.
  GetStopWaitEvent().Set();
  return GetState() < InvokerStateExecutionDone && m_invoker->RequestStop();
}

void CPythonScriptWorker::Process()
{
  std::unique_lock<std::mutex> lckdl(m_mutex);
  do
  {
    // Here, as the next run starts, once the state of the last has been looked at below
    m_invoker->Reset();
    if (m_addon)
      m_invoker->SetAddon(m_addon);
    auto args = std::move(m_args);
    m_restart = false;
    // Not held while the script runs, so that Release() doesn't wait for the run
    lckdl.unlock();
    try
    {
      m_invoker->Execute(m_script, args);
    }
    catch (const std::exception& e)
    {
      CLog::Log(LOGERROR, "Python worker {} failed: {}", GetId(), e.what());
      m_failed = true;
      return;
    }
    catch (...)
    {
      m_failed = true;
      return;
    }
    lckdl.lock();

    if (m_invoker->GetState() != InvokerStateScriptDone)
      m_reusable = false;

    m_condition.wait(lckdl, [this] { return m_bStop || m_restart || !m_reusable; });

  } while (m_reusable && !m_bStop);
}

void CPythonScriptWorker::OnExit()
{
  if (m_failed)
    m_invoker->onExecutionFailed();
  else
    m_invoker->onExecutionDone();
  m_invocationManager.OnExecutionDone(GetId());
}
