/*
 *  Copyright (C) 2005-2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

// clang-format off
// python.h should always be included first before any other includes
#include <mutex>
#include <Python.h>
// clang-format on

#include "XBPython.h"

#include "ServiceBroker.h"
#include "Util.h"
#include "filesystem/SpecialProtocol.h"
#include "interfaces/AnnouncementManager.h"
#include "interfaces/AnnouncementV14.h"
#include "interfaces/legacy/AddonUtils.h"
#include "interfaces/legacy/Monitor.h"
#include "interfaces/python/AddonPythonInvoker.h"
#include "interfaces/python/PythonInvoker.h"
#include "interfaces/python/bindings/Interpreter.h"
#include "platform/Environment.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/JSONVariantWriter.h"
#include "utils/Variant.h"
#include "utils/log.h"

#ifdef HAS_WEB_INTERFACE
#include "network/httprequesthandler/python/HTTPPythonWsgiInvoker.h"
#endif

#include <algorithm>
#include <chrono>
#include <variant>

bool XBPython::SupportsOwnGil()
{
  // CPython 3.13 retains interned strings after destroying an own-GIL interpreter.
#if defined(TARGET_WASM) || PY_VERSION_HEX < 0x030e0000
  return false;
#else
  return true;
#endif
}

XBPython::XBPython()
{
  CServiceBroker::GetAnnouncementManager()->AddAnnouncer(this);

  CLog::Log(LOGDEBUG, "initializing python engine.");
  // Darwin packs .pyo files, we need PYTHONOPTIMIZE on in order to load them.
  // linux built with unified builds only packages the pyo files so need it
#if defined(TARGET_DARWIN) || defined(TARGET_LINUX)
  setenv("PYTHONOPTIMIZE", "1", 1);
#endif
  // Info about interesting python envvars available
  // at http://docs.python.org/using/cmdline.html#environment-variables

#if defined(TARGET_WASM)
  // CPython is linked statically here, so it has no install prefix to find on a
  // real filesystem. The standard library is preloaded into the Emscripten VFS
  // as <PYTHONHOME>/lib/pythonXY.zip, which is the zip landmark getpath() looks
  // for; see cmake/scripts/wasm/ExtraTargets.cmake.
  setenv("PYTHONHOME", CSpecialProtocol::TranslatePath("special://xbmc").c_str(), 1);
  CLog::Log(LOGDEBUG, "PYTHONHOME -> {}", CSpecialProtocol::TranslatePath("special://xbmc"));
#elif !defined(TARGET_WINDOWS) && !defined(TARGET_ANDROID)
  // check if we are running as real xbmc.app or just binary
  if (!CUtil::GetFrameworksPath(true).empty())
  {
    // using external python, its build looking for xxx/lib/python3.8
    // so point it to frameworks which is where python3.8 is located
    const auto pythonRootPath = CSpecialProtocol::TranslatePath("special://frameworks");
    setenv("PYTHONHOME", pythonRootPath.c_str(), 1);
    setenv("PYTHONPATH", pythonRootPath.c_str(), 1);
    CLog::Log(LOGDEBUG, "PYTHONHOME -> {}", pythonRootPath);
    CLog::Log(LOGDEBUG, "PYTHONPATH -> {}", pythonRootPath);
  }
#endif

#ifdef WITH_PYMALLOC
  // A single outstanding allocation keeps all of an own-GIL interpreter's pymalloc arenas alive.
  if (SupportsOwnGil() && CEnvironment::getenv("PYTHONMALLOC").empty())
  {
    PyPreConfig config;
    PyPreConfig_InitPythonConfig(&config);
#ifdef WITH_MIMALLOC
    config.allocator = PYMEM_ALLOCATOR_MIMALLOC;
#else
    config.allocator = PYMEM_ALLOCATOR_MALLOC;
#endif
    const PyStatus status = Py_PreInitialize(&config);
    if (PyStatus_Exception(status))
      Py_ExitStatusException(status);
  }
#endif

  // *::GlobalInitializeModules() functions call PyImport_ExtendInittab(). PyImport_ExtendInittab() should
  // be called before Py_Initialize() as required by the Python documentation.
  CAddonPythonInvoker::GlobalInitializeModules();

#ifdef HAS_WEB_INTERFACE
  CHTTPPythonWsgiInvoker::GlobalInitializeModules();
#endif

  Py_Initialize();

  // Report binding initialization errors before starting add-ons.
  for (const auto& module : {"xbmc", "xbmcaddon", "xbmcdrm", "xbmcgui", "xbmcplugin", "xbmcvfs"
#ifdef HAS_WEB_INTERFACE
                             ,
                             "xbmcwsgi"
#endif
       })
  {
    PyObject* pyModule = PyImport_ImportModule(module);
    if (pyModule == nullptr)
    {
      CLog::Log(LOGFATAL, "python module {} failed to initialize", module);
      if (PyErr_Occurred())
        PyErr_Print();
      m_bindingModulesLoaded = false;
    }
    else
      Py_DECREF(pyModule);
  }

  m_mainThreadState = PyEval_SaveThread();
}

XBPython::~XBPython()
{
  XBMC_TRACE;
  CServiceBroker::GetAnnouncementManager()->RemoveAnnouncer(this);

  PyEval_RestoreThread(m_mainThreadState);
  KODI::PYTHON::FinalizeRuntime();
}

void XBPython::OnVideoLibraryEvent(const ANNOUNCEMENT::VideoLibraryEvent& event)
{
  OnLibraryEvent(event, "video");
}

void XBPython::OnAudioLibraryEvent(const ANNOUNCEMENT::AudioLibraryEvent& event)
{
  OnLibraryEvent(event, "music");
}

void XBPython::OnLibraryEvent(const ANNOUNCEMENT::LibraryEvent& event, const std::string& library)
{
  namespace LIBRARY = ANNOUNCEMENT::EVENT::LIBRARY;
  if (std::holds_alternative<LIBRARY::ScanFinished>(event))
    OnScanFinished(library);
  else if (std::holds_alternative<LIBRARY::ScanStarted>(event))
    OnScanStarted(library);
  else if (std::holds_alternative<LIBRARY::CleanStarted>(event))
    OnCleanStarted(library);
  else if (std::holds_alternative<LIBRARY::CleanFinished>(event))
    OnCleanFinished(library);
}

void XBPython::OnGUIEvent(const ANNOUNCEMENT::GUIEvent& event)
{
  namespace GUI = ANNOUNCEMENT::EVENT::GUI;
  if (std::holds_alternative<GUI::ScreensaverDeactivated>(event))
    OnScreensaverDeactivated();
  else if (std::holds_alternative<GUI::ScreensaverActivated>(event))
    OnScreensaverActivated();
  else if (std::holds_alternative<GUI::DPMSDeactivated>(event))
    OnDPMSDeactivated();
  else if (std::holds_alternative<GUI::DPMSActivated>(event))
    OnDPMSActivated();
}

void XBPython::OnAnnouncement(const ANNOUNCEMENT::Announcement& announcement)
{
  const auto* system = std::get_if<ANNOUNCEMENT::SystemEvent>(&announcement);
  const bool quit = system && std::holds_alternative<ANNOUNCEMENT::EVENT::SYSTEM::Quit>(*system);

  IAnnouncer::OnAnnouncement(announcement);

  // Temporary: add-ons are given the JSON-RPC v14 notifications; removed with JSON-RPC v15.
  for (const auto& [flag, sender, message, data] : ANNOUNCEMENT::V14::NotificationsOf(announcement))
  {
    std::string jsonData;
    if (CJSONVariantWriter::Write(
            data, jsonData,
            CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_jsonOutputCompact))
      OnNotification(sender,
                     std::string(ANNOUNCEMENT::AnnouncementFlagToString(flag)) + "." +
                         std::string(message),
                     jsonData);
  }

  // abort once OnQuit is queued, so scripts get it before their abort
  if (quit)
    NotifyScriptAborting(nullptr);
}

// message all registered callbacks that we started playing
void XBPython::OnPlayBackStarted(const CFileItem& file)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackStarted(file);
}

// message all registered callbacks that we changed stream
void XBPython::OnAVStarted(const CFileItem& file)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnAVStarted(file);
}

// message all registered callbacks that we changed stream
void XBPython::OnAVChange()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnAVChange();
}

// message all registered callbacks that we paused playing
void XBPython::OnPlayBackPaused()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackPaused();
}

// message all registered callbacks that we resumed playing
void XBPython::OnPlayBackResumed()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackResumed();
}

// message all registered callbacks that xbmc stopped playing
void XBPython::OnPlayBackEnded()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackEnded();
}

// message all registered callbacks that user stopped playing
void XBPython::OnPlayBackStopped()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackStopped();
}

// message all registered callbacks that playback stopped due to error
void XBPython::OnPlayBackError()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackError();
}

// message all registered callbacks that playback speed changed (FF/RW)
void XBPython::OnPlayBackSpeedChanged(int iSpeed)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackSpeedChanged(iSpeed);
}

// message all registered callbacks that player is seeking
void XBPython::OnPlayBackSeek(int64_t iTime, int64_t seekOffset)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackSeek(iTime, seekOffset);
}

// message all registered callbacks that player chapter seeked
void XBPython::OnPlayBackSeekChapter(int iChapter)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnPlayBackSeekChapter(iChapter);
}

// message all registered callbacks that next item has been queued
void XBPython::OnQueueNextItem()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  for (auto* callback : m_vecPlayerCallbackList)
    callback->OnQueueNextItem();
}

void XBPython::RegisterPythonPlayerCallBack(IPlayerCallback* pCallback)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  m_vecPlayerCallbackList.push_back(pCallback);
}

void XBPython::UnregisterPythonPlayerCallBack(IPlayerCallback* pCallback)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecPlayerCallbackListLock);
  std::erase(m_vecPlayerCallbackList, pCallback);
}

void XBPython::RegisterPythonMonitorCallBack(XBMCAddon::xbmc::Monitor* pCallback)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  m_vecMonitorCallbackList.push_back(pCallback);
  // the script may have been told to stop before it made this Monitor
  if (m_abortedAllInvokers || m_abortedInvokers.contains(pCallback->GetInvokerId()))
    pCallback->AbortNotify();
}

void XBPython::UnregisterPythonMonitorCallBack(XBMCAddon::xbmc::Monitor* pCallback)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  std::erase(m_vecMonitorCallbackList, pCallback);
}

void XBPython::OnSettingsChanged(const std::string& ID)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
  {
    if (callback->GetId() == ID)
      callback->OnSettingsChanged();
  }
}

void XBPython::OnScreensaverActivated()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnScreensaverActivated();
}

void XBPython::OnScreensaverDeactivated()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnScreensaverDeactivated();
}

void XBPython::OnDPMSActivated()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnDPMSActivated();
}

void XBPython::OnDPMSDeactivated()
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnDPMSDeactivated();
}

void XBPython::OnScanStarted(const std::string& library)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnScanStarted(library);
}

void XBPython::OnScanFinished(const std::string& library)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnScanFinished(library);
}

void XBPython::OnCleanStarted(const std::string& library)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnCleanStarted(library);
}

void XBPython::OnCleanFinished(const std::string& library)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnCleanFinished(library);
}

void XBPython::OnNotification(const std::string& sender,
                              const std::string& method,
                              const std::string& data)
{
  XBMC_TRACE;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  for (auto* callback : m_vecMonitorCallbackList)
    callback->OnNotification(sender, method, data);
}

void XBPython::Uninitialize()
{
  CServiceBroker::GetAnnouncementManager()->RemoveAnnouncer(this);
}

void XBPython::DeferAbortUntilQuit()
{
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  m_deferAbortUntilQuit = true;
}

bool XBPython::IsAbortDeferred()
{
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  return m_deferAbortUntilQuit && !m_abortedAllInvokers;
}

void XBPython::NotifyScriptAborting(CPythonInvoker* invoker)
{
  const long id = invoker ? invoker->GetId() : -1;
  std::unique_lock lock(m_vecMonitorCallbackListLock);
  // Let the announcement thread queue Player.OnStop and System.OnQuit before waking monitors.
  if (invoker && m_deferAbortUntilQuit)
    return;

  if (invoker)
    m_abortedInvokers.insert(id);
  else
    m_abortedAllInvokers = true;

  for (auto* callback : m_vecMonitorCallbackList)
  {
    if (id < 0 || callback->GetInvokerId() == id)
      callback->AbortNotify();
  }
}

void XBPython::OnExecutionEnded(CPythonInvoker* invoker)
{
  {
    std::unique_lock lock(m_vecMonitorCallbackListLock);
    m_abortedInvokers.erase(invoker->GetId());
  }
  if (invoker->IsStopping())
    CLog::Log(LOGDEBUG, "Python interpreter interrupted by user");
  else
    CLog::Log(LOGDEBUG, "Python interpreter stopped");
}

void XBPython::PulseGlobalEvent()
{
  m_globalEvent.Set();
}

bool XBPython::WaitForEvent(CEvent& hEvent, unsigned int milliseconds)
{
  // wait for either this event our our global event
  XbmcThreads::CEventGroup eventGroup{&hEvent, &m_globalEvent};
  CEvent* ret = eventGroup.wait(std::chrono::milliseconds(milliseconds));
  if (ret)
    m_globalEvent.Reset();
  return ret != NULL;
}
