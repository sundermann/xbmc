/*
 *  Copyright (C) 2013-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "ScriptInvocationManager.h"

#include "ServiceBroker.h"
#include "addons/AddonEvents.h"
#include "addons/AddonManager.h"
#include "addons/IAddon.h"
#include "addons/addoninfo/AddonInfo.h"
#include "addons/addoninfo/AddonType.h"
#include "interfaces/generic/PythonScriptWorker.h"
#include "interfaces/generic/ScriptRunner.h"
#include "messaging/ApplicationMessenger.h"
#include "threads/SingleLock.h"
#include "threads/SystemClock.h"
#include "utils/FileUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/XTimeUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

#ifdef HAS_PYTHON
#include "interfaces/python/AddonPythonInvoker.h"
#include "interfaces/python/XBPython.h"
#endif

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

namespace
{
constexpr auto SCRIPT_STOP_GRACE = 1s;
constexpr auto SCRIPT_STOP_TIMEOUT = 5s;

//! \brief Whether \p addon needs \p addonId, directly or through the add-ons it needs.
bool DependsOn(const ADDON::IAddon& addon, const std::string& addonId, std::set<std::string>& seen)
{
  return std::ranges::any_of(addon.GetDependencies(),
                             [&addonId, &seen](const ADDON::DependencyInfo& dependency)
                             {
                               if (dependency.id == addonId)
                                 return true;
                               ADDON::AddonPtr next;
                               return seen.insert(dependency.id).second &&
                                      CServiceBroker::GetAddonMgr().GetAddon(
                                          dependency.id, next, ADDON::OnlyEnabled::CHOICE_NO) &&
                                      DependsOn(*next, addonId, seen);
                             });
}

#if defined(HAS_PYTHON) && !defined(TARGET_WASM)
bool RequiresSharedGil(const ADDON::AddonPtr& addon, std::set<std::string>& visited)
{
  if (!visited.insert(addon->ID()).second)
    return false;

  const auto flag = addon->ExtraInfo().find("requires-shared-gil");
  if (flag != addon->ExtraInfo().end() && flag->second == "true")
    return true;

  for (const auto& dependency : addon->GetDependencies())
  {
    ADDON::AddonPtr module;
    if (CServiceBroker::GetAddonMgr().GetAddon(dependency.id, module,
                                               ADDON::AddonType::SCRIPT_MODULE,
                                               ADDON::OnlyEnabled::CHOICE_YES) &&
        RequiresSharedGil(module, visited))
      return true;
  }
  return false;
}
#endif
} // namespace

CScriptInvocationManager::~CScriptInvocationManager()
{
  Uninitialize();
}

CScriptInvocationManager& CScriptInvocationManager::GetInstance()
{
  static CScriptInvocationManager s_instance;
  return s_instance;
}

void CScriptInvocationManager::Process()
{
  std::vector<std::shared_ptr<CPythonScriptWorker>> finished;
  {
    std::unique_lock lock(m_critSection);
    std::erase_if(m_scripts,
                  [this, &finished](const auto& entry)
                  {
                    const auto& [id, script] = entry;
                    if (!script.done)
                      return false;

                    // Other runs of this same script can still be active.
                    const auto [first, last] = m_scriptPaths.equal_range(script.script);
                    const auto path =
                        std::find_if(first, last, [id](const auto& p) { return p.second == id; });
                    if (path != last)
                      m_scriptPaths.erase(path);

                    finished.push_back(script.thread);
                    return true;
                  });
    ReleaseRetiredThreads();
  }
}

void CScriptInvocationManager::BeginShutdown()
{
  std::unique_lock lock(m_critSection);
  m_accepting = false;
  m_released.notify_all();
}

void CScriptInvocationManager::Uninitialize(const std::function<void()>& onTimeout)
{
  std::vector<RunningScript> scripts;
#ifdef HAS_PYTHON
  XBPython* python;
#endif
  {
    std::unique_lock lock(m_critSection);
    BeginShutdown();
#ifdef HAS_PYTHON
    python = std::exchange(m_python, nullptr);
#endif
    for (const auto& [id, run] : m_scripts)
      scripts.push_back(run);
    m_reusableThreads.clear();
  }

  // A modal dialog can still hold the graphics lock when a script needs it for cleanup.
  std::optional<CSingleExit> exitGfx;
  if (auto* winSystem = CServiceBroker::GetWinSystem())
    exitGfx.emplace(winSystem->GetGfxContext());

  XbmcThreads::EndTime<> deadline(SCRIPT_STOP_TIMEOUT);
  std::optional<XbmcThreads::EndTime<>> grace;
  std::vector<std::future<void>> interrupts;
  bool interrupted = false;
  for (auto& run : scripts)
  {
    if (!run.done)
      run.thread->RequestStop();
  }

  for (auto& run : scripts)
  {
    while (!run.thread->WaitForExit(std::min(deadline.GetTimeLeft(), 15ms)))
    {
      if (deadline.IsTimePast())
      {
        for (auto& pending : scripts)
        {
          if (!pending.thread->WaitForExit(0ms))
            CLog::Log(LOGFATAL, "Python add-on '{}' did not stop ({}); terminating Kodi",
                      pending.addonId, pending.script);
        }
        if (onTimeout)
        {
          try
          {
            onTimeout();
          }
          catch (...)
          {
            CLog::Log(LOGERROR, "The shutdown action failed");
          }
        }
        // Unwinding would tear down services that a live script can still be using.
        std::_Exit(EXIT_FAILURE);
      }

      // Give scripts the grace period once their monitors have been signalled.
      if (!grace)
      {
#ifdef HAS_PYTHON
        if (!python || !python->IsAbortDeferred())
#endif
          grace.emplace(SCRIPT_STOP_GRACE);
      }
      else if (!interrupted && grace->IsTimePast())
      {
        interrupted = true;
        // Taking a script's GIL may block. Keep servicing messages and the shutdown deadline.
        for (auto& pending : scripts)
        {
          if (pending.thread->WaitForExit(0ms))
            continue;
          try
          {
            interrupts.emplace_back(
                std::async(std::launch::async, &CPythonScriptWorker::Interrupt, pending.thread));
          }
          catch (const std::system_error& error)
          {
            CLog::Log(LOGERROR, "Could not interrupt Python add-on '{}': {}", pending.addonId,
                      error.what());
          }
        }
      }

      if (const auto messenger = CServiceBroker::GetAppMessenger();
          messenger && messenger->IsProcessThread())
      {
        messenger->ProcessWindowMessages();
        messenger->ProcessMessages();
      }
    }
  }

  interrupts.clear();
  {
    // ExecuteSync treats a missing script as finished and may immediately read its result.
    std::lock_guard waitLock(m_waitMutex);
    std::unique_lock lock(m_critSection);
    m_scripts.clear();
    m_scriptPaths.clear();
    m_scriptDoneCv.notify_all();
  }
#ifdef HAS_PYTHON
  if (python)
    python->Uninitialize();
#endif
}

void CScriptInvocationManager::SetPython(XBPython* python)
{
  std::unique_lock lock(m_critSection);
  m_python = python;
  m_accepting = true;
}

bool CScriptInvocationManager::HasPythonInvoker(const std::string& script) const
{
  std::unique_lock lock(m_critSection);
  return m_accepting && (m_python || m_testInvokerFactory) &&
         StringUtils::EqualsNoCase(URIUtils::GetExtension(script), ".py");
}

void CScriptInvocationManager::SetInvokerFactoryForTesting(
    std::function<std::unique_ptr<IPythonInvoker>()> factory)
{
  std::unique_lock lock(m_critSection);
  m_testInvokerFactory = std::move(factory);
  if (m_testInvokerFactory)
    m_accepting = true;
}

void CScriptInvocationManager::ReleaseReusableThreads(const std::string& script)
{
  std::erase_if(
      m_reusableThreads,
      [this, &script](const ReusableThread& reusable)
      {
        // Kept while claimed, and while a run given to it is yet to start: a run without a handle
        // stops claiming its thread once given to it, and a thread let go then ends without it
        if (reusable.claimed || reusable.thread->RunPending())
          return false;

        if (const RunningScript running{GetRunningScript(reusable.thread->GetId())};
            running.thread == nullptr || running.done)
          return true;

        // One still finishing its last run is kept for the next, and one bound to an affinity is
        // left to its runs until the affinity goes
        if (reusable.script == script || reusable.affinity != 0)
          return false;

        reusable.thread->Release();
        return true;
      });
}

namespace
{
//! The affinity of the CScope living on the thread, if any
thread_local const CScriptInvocationManager::CAffinity* currentAffinity{nullptr};
std::atomic<uint64_t> lastAffinity{0};

//! How long a run waits for the thread bound to its affinity to finish a run already released
constexpr auto FINISHING_WAIT{std::chrono::seconds(1)};
constexpr auto RELEASE_POLL{std::chrono::milliseconds(10)};
} // namespace

CScriptInvocationManager::CAffinity::CAffinity() : m_id(++lastAffinity)
{
}

CScriptInvocationManager::CAffinity::~CAffinity()
{
  GetInstance().ForgetAffinity(m_id);
}

CScriptInvocationManager::CAffinity::CScope::CScope(const CAffinity& affinity)
  : m_previous(currentAffinity)
{
  currentAffinity = &affinity;
}

CScriptInvocationManager::CAffinity::CScope::~CScope()
{
  currentAffinity = m_previous;
}

int CScriptInvocationManager::GetReusablePluginHandle(const std::string& script)
{
  std::unique_lock lock(m_critSection);

  const uint64_t affinity{currentAffinity ? currentAffinity->m_id : 0};
  // The thread bound to the run's affinity, waited for while another run has it, unless a slow one
  // of its affinity, and for a moment while a run finishes once released
  auto finishedBy{std::chrono::steady_clock::now() + FINISHING_WAIT};
  bool boundIsSlow{false};
  while (m_accepting)
  {
    ReleaseReusableThreads(script);
    const auto bound{std::ranges::find_if(m_reusableThreads,
                                          [affinity, &script](const ReusableThread& reusable)
                                          {
                                            return affinity != 0 && reusable.affinity == affinity &&
                                                   reusable.script == script && !reusable.retired;
                                          })};
    if (bound == m_reusableThreads.end())
      break;
    if (!bound->claimed && bound->thread->Reusable(script))
    {
      bound->claimed = true;
      bound->claimedAt = std::chrono::steady_clock::now();
      return bound->pluginHandle;
    }
    if (bound->claimed)
    {
      // One borrowed by another affinity is waited for, however long, as it is for one run
      if (!bound->borrowed && std::chrono::steady_clock::now() - bound->claimedAt >= m_slowRun)
      {
        boundIsSlow = true;
        break;
      }
      finishedBy = std::chrono::steady_clock::now() + FINISHING_WAIT;
    }
    // Still finishing a run its caller has done with: this run has a thread of its own
    else if (std::chrono::steady_clock::now() >= finishedBy)
      return -1;
    // A caller that has stopped waits no longer, and starts no run (CRunningScriptsHandler)
    if (CScriptRunner::CAbandonWhen::IsSet())
      return -1;
    m_released.wait_for(lock, RELEASE_POLL);
  }

  if (!m_accepting)
    return -1;

  // Else a free thread no affinity is bound to, bound to the run's unless its own is in use, or,
  // for a run that doesn't wait for its own, one bound to another affinity, borrowed for the run
  const auto isFree{
      [&script](const ReusableThread& reusable)
      { return !reusable.claimed && !reusable.retired && reusable.thread->Reusable(script); }};
  auto free{std::ranges::find_if(m_reusableThreads, [&isFree](const ReusableThread& reusable)
                                 { return reusable.affinity == 0 && isFree(reusable); })};
  if (free == m_reusableThreads.end() && boundIsSlow)
    free = std::ranges::find_if(m_reusableThreads, isFree);
  if (free == m_reusableThreads.end())
    return -1;

  free->claimed = true;
  free->claimedAt = std::chrono::steady_clock::now();
  if (free->affinity != 0)
    free->borrowed = true;
  else if (!boundIsSlow)
    free->affinity = affinity;
  return free->pluginHandle;
}

void CScriptInvocationManager::ReleasePluginHandle(int pluginHandle)
{
  if (pluginHandle < 0)
    return;

  std::unique_lock lock(m_critSection);
  for (ReusableThread& reusable : m_reusableThreads)
  {
    if (reusable.pluginHandle == pluginHandle)
    {
      reusable.claimed = false;
      reusable.borrowed = false;
    }
  }
  m_released.notify_all();
}

void CScriptInvocationManager::OnAddonEvent(const ADDON::AddonEvent& event)
{
  if (typeid(event) == typeid(ADDON::AddonEvents::Enabled) ||
      typeid(event) == typeid(ADDON::AddonEvents::Disabled) ||
      typeid(event) == typeid(ADDON::AddonEvents::ReInstalled) ||
      typeid(event) == typeid(ADDON::AddonEvents::UnInstalled))
    RetireAddon(event.addonId);
}

void CScriptInvocationManager::RetireAddon(const std::string& addonId)
{
  std::vector<ADDON::AddonPtr> addons;
  {
    std::unique_lock lock(m_critSection);
    for (const ReusableThread& reusable : m_reusableThreads)
    {
      if (const ADDON::AddonPtr& addon = reusable.thread->GetAddon(); addon != nullptr)
        addons.emplace_back(addon);
    }
  }

  // Asked outside the lock, so that the add-on manager's lock is never taken under it
  std::set<std::string> retired;
  for (const ADDON::AddonPtr& addon : addons)
  {
    if (std::set<std::string> seen; addon->ID() == addonId || DependsOn(*addon, addonId, seen))
      retired.insert(addon->ID());
  }

  std::unique_lock lock(m_critSection);
  for (ReusableThread& reusable : m_reusableThreads)
  {
    if (const ADDON::AddonPtr& addon = reusable.thread->GetAddon();
        addon != nullptr && retired.contains(addon->ID()))
      reusable.retired = true;
  }
  ReleaseRetiredThreads();
}

void CScriptInvocationManager::ReleaseRetiredThreads()
{
  // Released while a run it was given is yet to start, the thread would end without it
  std::erase_if(m_reusableThreads,
                [](const ReusableThread& reusable)
                {
                  if (!reusable.retired || reusable.claimed || reusable.thread->RunPending())
                    return false;
                  reusable.thread->Release();
                  return true;
                });
}

void CScriptInvocationManager::ForgetAffinity(uint64_t affinity)
{
  std::unique_lock lock(m_critSection);
  for (ReusableThread& reusable : m_reusableThreads)
  {
    if (reusable.affinity == affinity)
      reusable.affinity = 0;
  }
  m_released.notify_all();
}

int CScriptInvocationManager::ExecuteAsync(const std::string& script,
                                           const ADDON::AddonPtr& addon,
                                           const std::vector<std::string>& arguments,
                                           bool reusable,
                                           int pluginHandle)
{
  return ExecuteAsync(script, addon, arguments, reusable, pluginHandle, {});
}

int CScriptInvocationManager::ExecuteAsync(const std::string& script,
                                           std::unique_ptr<IPythonInvoker> invoker,
                                           const ADDON::AddonPtr& addon,
                                           const std::vector<std::string>& arguments)
{
  if (!invoker)
    return -1;

  return ExecuteAsync(script, addon, arguments, false, -1, std::move(invoker));
}

int CScriptInvocationManager::ExecuteAsync(const std::string& script,
                                           const ADDON::AddonPtr& addon,
                                           const std::vector<std::string>& arguments,
                                           bool reusable,
                                           int pluginHandle,
                                           std::unique_ptr<IPythonInvoker> invoker)
{
  if (script.empty())
    return -1;

  if (!CFileUtils::Exists(script, false))
  {
    CLog::Log(LOGERROR, "{} - Not executing non-existing script {}", __FUNCTION__, script);
    return -1;
  }

  using KODI::PYTHON::InterpreterMode;
  InterpreterMode mode = InterpreterMode::SHARED_GIL;
#if defined(HAS_PYTHON) && !defined(TARGET_WASM)
  if (m_useOwnGil && addon)
  {
    std::set<std::string> visited;
    if (!RequiresSharedGil(addon, visited))
      mode = InterpreterMode::OWN_GIL;
  }
#endif

  std::unique_lock lock(m_critSection);
  if (!m_accepting)
    return -1;
  ReleaseReusableThreads(script);

  if (!invoker)
  {
    if (!HasPythonInvoker(script))
      return -1;

    const auto kept =
        std::ranges::find_if(m_reusableThreads,
                             [&script, pluginHandle, mode](const ReusableThread& reusable)
                             {
                               const bool available =
                                   pluginHandle >= 0
                                       ? reusable.claimed && reusable.pluginHandle == pluginHandle
                                       : !reusable.claimed && reusable.affinity == 0;
                               return available && !reusable.retired &&
                                      reusable.thread->GetMode() == mode &&
                                      reusable.thread->Reusable(script);
                             });
    if (kept != m_reusableThreads.end())
    {
      CLog::Log(LOGDEBUG, "{} - Reusing Python worker {} for script {}", __FUNCTION__,
                kept->thread->GetId(), script);
      kept->thread->Execute(addon, arguments);
      return kept->thread->GetId();
    }

    if (m_testInvokerFactory)
      invoker = m_testInvokerFactory();
#ifdef HAS_PYTHON
    else if (m_python)
      invoker = std::make_unique<CAddonPythonInvoker>(m_python);
#endif
    if (!invoker)
      return -1;
  }

  invoker->SetMode(mode);

  // A thread claimed with this handle that couldn't run the script again goes, so that no two
  // threads kept share a handle
  if (pluginHandle >= 0)
  {
    std::erase_if(m_reusableThreads,
                  [pluginHandle](const ReusableThread& reusable)
                  {
                    if (reusable.pluginHandle != pluginHandle)
                      return false;
                    reusable.thread->Release();
                    return true;
                  });
  }

  // Kept only with a plugin handle to be run with again. A plugin other than a scraper, whose
  // calls can come from several threads at once, keeps one, as each thread kept holds the add-on's
  // interpreter.
  const bool keep =
      reusable && pluginHandle >= 0 && m_reusableThreads.size() < MAX_REUSABLE_THREADS &&
      (addon == nullptr || addon->Type() != ADDON::AddonType::PLUGIN ||
       std::ranges::none_of(m_reusableThreads, [&script](const ReusableThread& reusable)
                            { return reusable.script == script; }));
  auto invokerThread =
      std::make_shared<CPythonScriptWorker>(std::move(invoker), *this, m_nextId++, script, keep);
  if (keep)
  {
    // Bound to the run's affinity, unless another thread is
    uint64_t affinity{currentAffinity ? currentAffinity->m_id : 0};
    if (std::ranges::any_of(m_reusableThreads, [affinity, &script](const ReusableThread& reusable)
                            { return reusable.affinity == affinity && reusable.script == script; }))
      affinity = 0;
    m_reusableThreads.push_back({.thread = invokerThread,
                                 .script = script,
                                 .pluginHandle = pluginHandle,
                                 .claimed = true,
                                 .affinity = affinity,
                                 .claimedAt = std::chrono::steady_clock::now()});
  }

  RunningScript thread = {invokerThread, script, addon ? addon->ID() : std::string{}, false};
  m_scripts.insert(std::make_pair(invokerThread->GetId(), thread));
  m_scriptPaths.insert(std::make_pair(script, invokerThread->GetId()));
  invokerThread->Execute(addon, arguments);

  return invokerThread->GetId();
}

int CScriptInvocationManager::ExecuteSync(const std::string& script,
                                          const ADDON::AddonPtr& addon,
                                          const std::vector<std::string>& arguments,
                                          uint32_t timeoutMs,
                                          bool waitShutdown)
{
  return WaitForScript(ExecuteAsync(script, addon, arguments), timeoutMs, waitShutdown);
}

int CScriptInvocationManager::ExecuteSync(const std::string& script,
                                          std::unique_ptr<IPythonInvoker> invoker,
                                          const ADDON::AddonPtr& addon,
                                          const std::vector<std::string>& arguments,
                                          uint32_t timeoutMs,
                                          bool waitShutdown)
{
  return WaitForScript(ExecuteAsync(script, std::move(invoker), addon, arguments), timeoutMs,
                       waitShutdown);
}

int CScriptInvocationManager::WaitForScript(int scriptId, uint32_t timeoutMs, bool waitShutdown)
{
  if (scriptId < 0)
    return -1;

  const bool timedWait = timeoutMs > 0;
  const bool completed = WaitForScript(scriptId, timedWait ? std::chrono::milliseconds(timeoutMs)
                                                           : std::chrono::milliseconds::max());
  if (!completed && IsRunning(scriptId))
  {
    Stop(scriptId, waitShutdown);
    return ETIMEDOUT;
  }

  return 0;
}

bool CScriptInvocationManager::Stop(int scriptId, bool wait /* = false */)
{
  if (scriptId < 0)
    return false;

  std::shared_ptr<CPythonScriptWorker> worker;
  bool stopping;
  {
    std::unique_lock lock(m_critSection);
    worker = GetRunningScript(scriptId).thread;
    stopping = !m_accepting;
  }

  if (!worker)
    return false;

  if (stopping)
    return worker->RequestStop();
  // Stop() can wait for the script thread, which needs m_critSection in
  // OnExecutionDone, so it must not run with the lock held.
  return worker->Stop(wait);
}

void CScriptInvocationManager::StopRunningScripts(bool wait /* = false */)
{
  // Each run, as a script can have several at once
  std::vector<int> running;
  {
    std::unique_lock lock(m_critSection);
    for (const auto& [id, script] : m_scripts)
    {
      if (!script.done)
        running.push_back(id);
    }
  }

  for (const int id : running)
    Stop(id, wait);
}

bool CScriptInvocationManager::Stop(const std::string &scriptPath, bool wait /* = false */)
{
  if (scriptPath.empty())
    return false;

  // Each run of the script, as it can have several at once
  std::vector<int> running;
  {
    std::unique_lock lock(m_critSection);
    const auto [first, last] = m_scriptPaths.equal_range(scriptPath);
    for (auto script = first; script != last; ++script)
    {
      if (IsRunning(script->second))
        running.push_back(script->second);
    }
  }

  bool stopped{false};
  for (const int id : running)
    stopped |= Stop(id, wait);
  return stopped;
}

bool CScriptInvocationManager::IsRunning(int scriptId) const
{
  std::unique_lock lock(m_critSection);
  RunningScript invokerThread = GetRunningScript(scriptId);
  if (invokerThread.thread == nullptr)
    return false;

  return !invokerThread.done;
}

bool CScriptInvocationManager::IsRunning(const std::string& scriptPath) const
{
  std::unique_lock lock(m_critSection);
  const auto [first, last] = m_scriptPaths.equal_range(scriptPath);
  return std::any_of(first, last, [this](const auto& script) { return IsRunning(script.second); });
}

bool CScriptInvocationManager::WaitForScript(int scriptId, std::chrono::milliseconds timeout) const
{
  // Hold m_waitMutex across the state check and the wait so OnExecutionDone cannot
  // notify between them. IsRunning takes m_critSection while m_waitMutex is held;
  // OnExecutionDone takes m_waitMutex before m_critSection, matching this order.
  std::unique_lock waitLock(m_waitMutex);
  const auto finished = [this, scriptId] { return !IsRunning(scriptId); };
  // A deadline at milliseconds::max() cannot be formed: now() + timeout overflows
  if (timeout == std::chrono::milliseconds::max())
  {
    m_scriptDoneCv.wait(waitLock, finished);
    return true;
  }
  return m_scriptDoneCv.wait_for(waitLock, timeout, finished);
}

void CScriptInvocationManager::OnExecutionDone(int scriptId)
{
  if (scriptId < 0)
    return;

  // Take m_waitMutex before m_critSection, matching WaitForScript's lock order.
  std::lock_guard waitLock(m_waitMutex);
  std::unique_lock lock(m_critSection);
  const auto script = m_scripts.find(scriptId);
  if (script != m_scripts.end())
    script->second.done = true;
  m_scriptDoneCv.notify_all();
}

CScriptInvocationManager::RunningScript CScriptInvocationManager::GetRunningScript(
    int scriptId) const
{
  if (scriptId < 0)
    return RunningScript();

  const auto script = m_scripts.find(scriptId);
  if (script == m_scripts.end())
    return RunningScript();

  return script->second;
}
