/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "InterpreterContext.h"

#include "CallbackHandler.h"
#include "PyContext.h"
#include "XBPython.h"
#include "interfaces/legacy/AddonUtils.h"
#include "utils/log.h"

#include <chrono>
#include <map>
#include <mutex>
#include <utility>

#include <Python.h>

namespace XBMCAddon
{
static thread_local InterpreterContext* currentContext;

static CCriticalSection hooksMutex;
static std::map<PyInterpreterState*, AddonClass::Ref<InterpreterContext>> hooks;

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
  XBMC_TRACE;
  Python::PythonCallbackHandler::makePendingCalls(PyThreadState_Get());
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

void InterpreterContext::RegisterMe()
{
  XBMC_TRACE;
  std::unique_lock lock(hooksMutex);
  hooks[m_interp] = AddonClass::Ref<InterpreterContext>(this);
}

void InterpreterContext::UnregisterMe()
{
  XBMC_TRACE;
  std::unique_lock lock(hooksMutex);
  hooks.erase(m_interp);
}

static AddonClass::Ref<InterpreterContext> g_languageHook;

// Ok ... we're going to get it even if it doesn't exist. If it doesn't exist then
// we're going to assume we're not in control of the interpreter. This (apparently)
// can be the case. E.g. Libspotify manages to call into a script using a ctypes
// extension but under the control of an Interpreter we know nothing about. In
// cases like this we're going to use a global interpreter
AddonClass::Ref<InterpreterContext> InterpreterContext::GetIfExists(PyInterpreterState* interp)
{
  XBMC_TRACE;
  std::unique_lock lock(hooksMutex);
  std::map<PyInterpreterState*, AddonClass::Ref<InterpreterContext>>::iterator iter =
      hooks.find(interp);
  if (iter != hooks.end())
    return iter->second;

  // if we got here then we need to use the global one.
  if (g_languageHook.isNull())
    g_languageHook = new InterpreterContext(nullptr);

  return g_languageHook;
}

bool InterpreterContext::IsAddonClassInstanceRegistered(AddonClass* obj)
{
  for (const auto& iter : hooks)
  {
    if (iter.second->HasRegisteredAddonClassInstance(obj))
      return true;
  }
  return false;
}

/**
 * Python::PythonCallbackHandler expects to be instantiated PER AddonClass instance
 *  that is to be used as a callback. This is why this cannot be instantiated
 *  once.
 *
 * There is an expectation that this method is called from the Python thread
 *  that instantiated an AddonClass that has the potential for a callback.
 *
 * See RetardedAsyncCallbackHandler for more details.
 * See Python::PythonCallbackHandler for more details
 * See Python::PythonCallbackHandler::Python::PythonCallbackHandler for more details
 */
XBMCAddon::CallbackHandler* InterpreterContext::GetCallbackHandler()
{
  XBMC_TRACE;
  return new Python::PythonCallbackHandler();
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

void InterpreterContext::RegisterPlayerCallback(IPlayerCallback* player)
{
  XBMC_TRACE;
  if (m_python)
    m_python->RegisterPythonPlayerCallBack(player);
}
void InterpreterContext::UnregisterPlayerCallback(IPlayerCallback* player)
{
  XBMC_TRACE;
  if (m_python)
    m_python->UnregisterPythonPlayerCallBack(player);
}
void InterpreterContext::RegisterMonitorCallback(XBMCAddon::xbmc::Monitor* monitor)
{
  XBMC_TRACE;
  if (m_python)
    m_python->RegisterPythonMonitorCallBack(monitor);
}
void InterpreterContext::UnregisterMonitorCallback(XBMCAddon::xbmc::Monitor* monitor)
{
  XBMC_TRACE;
  if (m_python)
    m_python->UnregisterPythonMonitorCallBack(monitor);
}

bool InterpreterContext::WaitForEvent(CEvent& hEvent, unsigned int milliseconds)
{
  XBMC_TRACE;
  return m_python ? m_python->WaitForEvent(hEvent, milliseconds)
                  : hEvent.Wait(std::chrono::milliseconds(milliseconds));
}

void InterpreterContext::RegisterAddonClassInstance(AddonClass* obj)
{
  XBMC_TRACE;
  std::unique_lock l(*this);
  if (m_currentObjects.insert(obj).second)
    obj->Acquire();
}

void InterpreterContext::UnregisterAddonClassInstance(AddonClass* obj)
{
  XBMC_TRACE;
  std::unique_lock l(*this);
  if (m_currentObjects.erase(obj) > 0)
    obj->Release();
}

bool InterpreterContext::HasRegisteredAddonClassInstance(AddonClass* obj)
{
  XBMC_TRACE;
  std::unique_lock l(*this);
  return m_currentObjects.contains(obj);
}
} // namespace XBMCAddon
