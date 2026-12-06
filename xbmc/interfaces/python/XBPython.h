/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "cores/IPlayerCallback.h"
#include "interfaces/IAnnouncer.h"
#include "threads/CriticalSection.h"
#include "threads/Event.h"

#include <set>
#include <vector>

class CPythonInvoker;
class CVariant;

using PyThreadState = struct _ts;

namespace XBMCAddon
{
namespace xbmc
{
class Monitor;
}
} // namespace XBMCAddon

class XBPython : public IPlayerCallback, public ANNOUNCEMENT::IAnnouncer
{
public:
  XBPython();
  ~XBPython() override;
  static bool SupportsOwnGil();
  void OnPlayBackEnded() override;
  void OnPlayBackStarted(const CFileItem& file) override;
  void OnAVStarted(const CFileItem& file) override;
  void OnAVChange() override;
  void OnPlayBackPaused() override;
  void OnPlayBackResumed() override;
  void OnPlayBackStopped() override;
  void OnPlayBackError() override;
  void OnPlayBackSpeedChanged(int iSpeed) override;
  void OnPlayBackSeek(int64_t iTime, int64_t seekOffset) override;
  void OnPlayBackSeekChapter(int iChapter) override;
  void OnQueueNextItem() override;

  void OnAnnouncement(const ANNOUNCEMENT::Announcement& announcement) override;
  void OnVideoLibraryEvent(const ANNOUNCEMENT::VideoLibraryEvent& event) override;
  void OnAudioLibraryEvent(const ANNOUNCEMENT::AudioLibraryEvent& event) override;
  void OnGUIEvent(const ANNOUNCEMENT::GUIEvent& event) override;
  void RegisterPythonPlayerCallBack(IPlayerCallback* pCallback);
  void UnregisterPythonPlayerCallBack(IPlayerCallback* pCallback);
  void RegisterPythonMonitorCallBack(XBMCAddon::xbmc::Monitor* pCallback);
  void UnregisterPythonMonitorCallBack(XBMCAddon::xbmc::Monitor* pCallback);
  void OnSettingsChanged(const std::string& strings);
  void OnScreensaverActivated();
  void OnScreensaverDeactivated();
  void OnDPMSActivated();
  void OnDPMSDeactivated();
  void OnScanStarted(const std::string& library);
  void OnScanFinished(const std::string& library);
  void OnCleanStarted(const std::string& library);
  void OnCleanFinished(const std::string& library);
  void OnNotification(const std::string& sender,
                      const std::string& method,
                      const std::string& data);

  void PulseGlobalEvent();
  void Uninitialize();
  void DeferAbortUntilQuit();
  bool IsAbortDeferred();
  void NotifyScriptAborting(CPythonInvoker* invoker);
  void OnExecutionEnded(CPythonInvoker* invoker);

  // Whether all embedded binding modules initialized successfully.
  bool BindingModulesLoaded() const { return m_bindingModulesLoaded; }

  bool WaitForEvent(CEvent& hEvent, unsigned int milliseconds);

private:
  void OnLibraryEvent(const ANNOUNCEMENT::LibraryEvent& event, const std::string& library);

  PyThreadState* m_mainThreadState{nullptr};
  bool m_bindingModulesLoaded{true};
  CCriticalSection m_vecPlayerCallbackListLock;
  CCriticalSection m_vecMonitorCallbackListLock;
  std::vector<IPlayerCallback*> m_vecPlayerCallbackList;
  std::vector<XBMCAddon::xbmc::Monitor*> m_vecMonitorCallbackList;
  std::set<long> m_abortedInvokers;
  bool m_deferAbortUntilQuit{false};
  bool m_abortedAllInvokers{false};

  // any global events that scripts should be using
  CEvent m_globalEvent;

};
