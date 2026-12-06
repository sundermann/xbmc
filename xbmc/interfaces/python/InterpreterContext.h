/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/legacy/AddonClass.h"
#include "interfaces/legacy/CallbackFunction.h"
#include "threads/Event.h"

#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <set>

class XBPython;

namespace XBMCAddon
{
class InterpreterContext : public AddonClass
{
public:
  explicit InterpreterContext(XBPython* python = nullptr, CEvent* stopWaitEvent = nullptr)
    : m_python(python),
      m_stopWaitEvent(stopWaitEvent)
  {
  }
  ~InterpreterContext() override;

  void DelayedCallOpen();
  void DelayedCallClose();
  void MakePendingCalls();
  void QueueCallback(Callback* callback, uint64_t threadId);
  void ClearCallbacks(bool close = false);

  String GetAddonId();
  String GetAddonVersion();
  long GetInvokerId();

  bool WaitForEvent(CEvent& event, unsigned int milliseconds);
  CEvent* GetStopWaitEvent() const { return m_stopWaitEvent; }
  bool ShouldAbortSleep() const;

  static AddonClass::Ref<InterpreterContext> Get();
  static uint64_t CurrentThreadId();
  static InterpreterContext* GetCurrent();
  static InterpreterContext* SetCurrent(InterpreterContext* context);

  void RegisterAddonClassInstance(AddonClass* object);
  void UnregisterAddonClassInstance(AddonClass* object);
  bool HasRegisteredAddonClasses()
  {
    std::unique_lock lock(*this);
    return !m_currentObjects.empty();
  }

  // The caller must hold the context lock while using the returned set.
  const std::set<AddonClass*>& GetRegisteredAddonClasses() const { return m_currentObjects; }

  void Publish();

private:
  using CallbackQueues = std::map<uint64_t, std::deque<AddonClass::Ref<Callback>>>;

  XBPython* const m_python;
  // The worker outlives all Python threads in this interpreter.
  CEvent* const m_stopWaitEvent;
  std::set<AddonClass*> m_currentObjects;
  CallbackQueues m_callbacks;
  bool m_acceptCallbacks{true};
};

class DelayedCallGuard
{
public:
  explicit DelayedCallGuard(InterpreterContext* context = InterpreterContext::GetCurrent())
    : m_context(context)
  {
    if (m_context)
      m_context->DelayedCallOpen();
  }

  ~DelayedCallGuard()
  {
    if (m_context)
      m_context->DelayedCallClose();
  }

  InterpreterContext* getInterpreterContext() const { return m_context; }

private:
  InterpreterContext* m_context;
};

class SetInterpreterContextGuard
{
public:
  explicit SetInterpreterContextGuard(InterpreterContext* context)
    : m_context(context),
      m_previous(InterpreterContext::SetCurrent(context))
  {
  }

  ~SetInterpreterContextGuard() { InterpreterContext::SetCurrent(m_previous); }

private:
  AddonClass::Ref<InterpreterContext> m_context;
  InterpreterContext* m_previous;
};
} // namespace XBMCAddon
