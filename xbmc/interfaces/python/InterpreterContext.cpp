/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "InterpreterContext.h"

#include "PyContext.h"
#include "ServiceBroker.h"
#include "XBPython.h"
#include "interfaces/legacy/AddonCallback.h"
#include "interfaces/legacy/AddonUtils.h"
#include "interfaces/legacy/Monitor.h"
#include "interfaces/legacy/Player.h"
#include "interfaces/python/bindings/Interpreter.h"
#include "utils/log.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <stdexcept>
#include <utility>

#include <Python.h>

namespace XBMCAddon
{
static thread_local InterpreterContext* currentContext;

namespace
{
constexpr char CONTEXT_KEY[] = "kodi.interpreter.context";
}

InterpreterContext* InterpreterContext::GetCurrent()
{
  return currentContext;
}

InterpreterContext* InterpreterContext::SetCurrent(InterpreterContext* context)
{
  return std::exchange(currentContext, context);
}

InterpreterContext::~InterpreterContext()
{
  XBMC_TRACE;
  XBMCAddon::AddonClass::deallocating();
}

void InterpreterContext::MakePendingCalls()
{
  const auto threadId = CurrentThreadId();
  while (true)
  {
    AddonClass::Ref<Callback> callback;
    {
      std::unique_lock lock(*this);
      const auto queue = m_callbacks.find(threadId);
      if (queue == m_callbacks.end())
        return;

      if (m_currentObjects.contains(queue->second.front()->getObject()))
        callback = queue->second.front();
      queue->second.pop_front();
      if (queue->second.empty())
        m_callbacks.erase(queue);
    }

    if (!callback)
      continue;

    // Unregistration of Python wrappers also requires this interpreter's GIL.
    KODI::PYTHON::ExecuteCallback(callback.getRef());
  }
}

void InterpreterContext::QueueCallback(Callback* callback, uint64_t threadId)
{
  const AddonClass::Ref<Callback> pending(callback);
  std::unique_lock lock(*this);
  if (m_acceptCallbacks && m_currentObjects.contains(callback->getObject()))
    m_callbacks[threadId].push_back(pending);
}

void InterpreterContext::ClearCallbacks(bool close)
{
  CallbackQueues callbacks;
  {
    std::unique_lock lock(*this);
    if (close)
      m_acceptCallbacks = false;
    callbacks.swap(m_callbacks);
  }
}

void InterpreterContext::DelayedCallOpen()
{
  XBMC_TRACE;
  Python::PyGILLock::releaseGil();
}

void InterpreterContext::DelayedCallClose()
{
  XBMC_TRACE;
  Python::PyGILLock::acquireGil();
}

uint64_t InterpreterContext::CurrentThreadId()
{
  return PyThreadState_GetID(PyThreadState_Get());
}

void InterpreterContext::Publish()
{
  PyObject* const dict =
      PyInterpreterState_GetDict(PyThreadState_GetInterpreter(PyThreadState_Get()));
  PyObject* const capsule = PyCapsule_New(
      this, CONTEXT_KEY, [](PyObject* object)
      { static_cast<InterpreterContext*>(PyCapsule_GetPointer(object, CONTEXT_KEY))->Release(); });
  if (!capsule)
    throw std::runtime_error("Could not create the Kodi interpreter context");
  Acquire();
  const int result = PyDict_SetItemString(dict, CONTEXT_KEY, capsule);
  Py_DECREF(capsule);
  if (result < 0)
    throw std::runtime_error("Could not publish the Kodi interpreter context");
}

AddonClass::Ref<InterpreterContext> InterpreterContext::Get()
{
  PyObject* const dict =
      PyInterpreterState_GetDict(PyThreadState_GetInterpreter(PyThreadState_Get()));
  if (PyObject* const capsule = PyDict_GetItemString(dict, CONTEXT_KEY))
    return static_cast<InterpreterContext*>(PyCapsule_GetPointer(capsule, CONTEXT_KEY));

  auto* python = CServiceBroker::IsAddonInterfaceUp() ? &CServiceBroker::GetXBPython() : nullptr;
  AddonClass::Ref<InterpreterContext> context(new InterpreterContext(python));
  context->Publish();
  return context;
}

String InterpreterContext::GetAddonId()
{
  XBMC_TRACE;

  // Get a reference to the main module
  // and global dictionary
  PyObject* main_module = PyImport_AddModule("__main__");
  if (!main_module)
  {
    CLog::Log(LOGDEBUG, "InterpreterContext::{}: __main__ returns null", __FUNCTION__);
    return "";
  }
  PyObject* global_dict = PyModule_GetDict(main_module);
  // Extract a reference to the function "func_name"
  // from the global dictionary
  PyObject* pyid = PyDict_GetItemString(global_dict, "__xbmcaddonid__");
  if (pyid)
    return PyUnicode_AsUTF8(pyid);
  return "";
}

String InterpreterContext::GetAddonVersion()
{
  XBMC_TRACE;
  // Get a reference to the main module
  // and global dictionary
  PyObject* main_module = PyImport_AddModule("__main__");
  if (!main_module)
  {
    CLog::Log(LOGDEBUG, "InterpreterContext::{}: __main__ returns null", __FUNCTION__);
    return "";
  }
  PyObject* global_dict = PyModule_GetDict(main_module);
  // Extract a reference to the function "func_name"
  // from the global dictionary
  PyObject* pyversion = PyDict_GetItemString(global_dict, "__xbmcapiversion__");
  if (pyversion)
    return PyUnicode_AsUTF8(pyversion);
  return "";
}

long InterpreterContext::GetInvokerId()
{
  XBMC_TRACE;

  // Get a reference to the main module
  // and global dictionary
  PyObject* main_module = PyImport_AddModule("__main__");
  if (!main_module)
  {
    CLog::Log(LOGDEBUG, "InterpreterContext::{}: __main__ returns null", __FUNCTION__);
    return -1;
  }
  PyObject* global_dict = PyModule_GetDict(main_module);
  // Extract a reference to the function "func_name"
  // from the global dictionary
  PyObject* pyid = PyDict_GetItemString(global_dict, "__xbmcinvokerid__");
  if (pyid)
    return PyLong_AsLong(pyid);
  return -1;
}

bool InterpreterContext::WaitForEvent(CEvent& hEvent, unsigned int milliseconds)
{
  XBMC_TRACE;
  return m_python ? m_python->WaitForEvent(hEvent, milliseconds)
                  : hEvent.Wait(std::chrono::milliseconds(milliseconds));
}

bool InterpreterContext::ShouldAbortSleep() const
{
  return m_stopWaitEvent && m_stopWaitEvent->Signaled() &&
         (!m_python || !m_python->IsAbortDeferred());
}

void InterpreterContext::RegisterAddonClassInstance(AddonClass* object)
{
  {
    std::unique_lock lock(*this);
    if (!m_currentObjects.insert(object).second)
      return;
  }
  if (m_python)
  {
    if (auto* monitor = dynamic_cast<xbmc::Monitor*>(object))
      m_python->RegisterPythonMonitorCallBack(monitor);
    if (auto* player = dynamic_cast<xbmc::Player*>(object))
      m_python->RegisterPythonPlayerCallBack(player);
  }
}

void InterpreterContext::UnregisterAddonClassInstance(AddonClass* object)
{
  if (m_python)
  {
    if (auto* monitor = dynamic_cast<xbmc::Monitor*>(object))
      m_python->UnregisterPythonMonitorCallBack(monitor);
    if (auto* player = dynamic_cast<xbmc::Player*>(object))
      m_python->UnregisterPythonPlayerCallBack(player);
  }
  std::unique_lock lock(*this);
  m_currentObjects.erase(object);
  if (const auto* target = dynamic_cast<AddonCallback*>(object))
  {
    const auto queue = m_callbacks.find(target->GetCallbackThread());
    if (queue == m_callbacks.end())
      return;

    std::erase_if(queue->second,
                  [object](const auto& callback) { return callback->getObject() == object; });
    if (queue->second.empty())
      m_callbacks.erase(queue);
  }
}
} // namespace XBMCAddon
