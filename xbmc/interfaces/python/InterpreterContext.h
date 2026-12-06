/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/legacy/AddonClass.h"
#include "threads/Event.h"

#include <mutex>
#include <set>

using PyInterpreterState = struct _is;

class IPlayerCallback;
class XBPython;

namespace XBMCAddon
{
class CallbackHandler;
namespace xbmc
{
class Monitor;
}

class InterpreterContext : public AddonClass
{
public:
  explicit InterpreterContext(PyInterpreterState* interpreter, XBPython* python = nullptr)
    : m_interp(interpreter),
      m_python(python)
  {
  }
  ~InterpreterContext() override;

  void DelayedCallOpen();
  void DelayedCallClose();
  void MakePendingCalls();
  CallbackHandler* GetCallbackHandler();

  String GetAddonId();
  String GetAddonVersion();
  long GetInvokerId();

  void RegisterPlayerCallback(IPlayerCallback* player);
  void UnregisterPlayerCallback(IPlayerCallback* player);
  void RegisterMonitorCallback(xbmc::Monitor* monitor);
  void UnregisterMonitorCallback(xbmc::Monitor* monitor);
  bool WaitForEvent(CEvent& event, unsigned int milliseconds);

  static AddonClass::Ref<InterpreterContext> GetIfExists(PyInterpreterState* interpreter);
  static bool IsAddonClassInstanceRegistered(AddonClass* object);
  static InterpreterContext* GetCurrent();
  static InterpreterContext* SetCurrent(InterpreterContext* context);

  void RegisterAddonClassInstance(AddonClass* object);
  void UnregisterAddonClassInstance(AddonClass* object);
  bool HasRegisteredAddonClassInstance(AddonClass* object);
  bool HasRegisteredAddonClasses()
  {
    std::unique_lock lock(*this);
    return !m_currentObjects.empty();
  }

  // The caller must hold the context lock while using the returned set.
  const std::set<AddonClass*>& GetRegisteredAddonClasses() const { return m_currentObjects; }

  void UnregisterMe();
  void RegisterMe();

private:
  PyInterpreterState* m_interp;
  XBPython* m_python;
  std::set<AddonClass*> m_currentObjects;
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
