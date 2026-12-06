/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "FileItem.h"
#include "FileItemList.h"
#include "PlayListPlayer.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "addons/Addon.h"
#include "addons/AddonManager.h"
#include "addons/Repository.h"
#include "addons/addoninfo/AddonInfoBuilder.h"
#include "addons/addoninfo/AddonType.h"
#include "application/Application.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/PluginDirectory.h"
#include "guilib/test/TestGUIStubs.h"
#include "interfaces/AnnouncementEvents.h"
#include "interfaces/AnnouncementManager.h"
#include "interfaces/generic/ScriptInvocationManager.h"
#include "interfaces/python/ContextItemAddonInvoker.h"
#include "interfaces/python/XBPython.h"
#include "messaging/ApplicationMessenger.h"
#include "messaging/IMessageTarget.h"
#include "playlists/PlayList.h"
#include "test/TestUtils.h"
#include "utils/XBMCTinyXML2.h"
#include "windowing/GraphicContext.h"

#ifdef TARGET_WINDOWS
#include "filesystem/SpecialProtocol.h"
#include "platform/Environment.h"
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <Python.h>
#include <gtest/gtest.h>

namespace
{
using namespace std::chrono_literals;

std::unique_ptr<XBPython> CreatePythonRuntime()
{
#ifdef TARGET_WINDOWS
  const std::string previousHome = CEnvironment::getenv("PYTHONHOME");
  CEnvironment::setenv("PYTHONHOME",
                       CSpecialProtocol::TranslatePath("special://xbmc/system/python"));
#endif
  auto python = std::make_unique<XBPython>();
#ifdef TARGET_WINDOWS
  CEnvironment::setenv("PYTHONHOME", previousHome);
#endif
  return python;
}

#ifndef TARGET_WASM
CEvent g_holdingGil{true};
CEvent g_releaseGil{true};

PyObject* HoldGil(PyObject*, PyObject*)
{
  g_holdingGil.Set();
  return PyBool_FromLong(g_releaseGil.Wait(3s));
}

PyObject* ReleaseGil(PyObject*, PyObject*)
{
  g_releaseGil.Set();
  Py_RETURN_NONE;
}

PyObject* InitRendezvous()
{
  static PyMethodDef methods[] = {
      {"hold", &HoldGil, METH_NOARGS, nullptr}, {"release", &ReleaseGil, METH_NOARGS, nullptr}, {}};
  static PyModuleDef_Slot slots[] = {
      {Py_mod_multiple_interpreters, Py_MOD_PER_INTERPRETER_GIL_SUPPORTED}, {}};
  static PyModuleDef module = {PyModuleDef_HEAD_INIT,
                               "_kodi_rendezvous",
                               nullptr,
                               0,
                               methods,
                               slots,
                               nullptr,
                               nullptr,
                               nullptr};
  return PyModuleDef_Init(&module);
}

PyObject* InitSharedOnlyExtension()
{
  static PyModuleDef_Slot slots[] = {
      {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_SUPPORTED}, {}};
  static PyModuleDef module = {PyModuleDef_HEAD_INIT,
                               "_kodi_shared_gil_test",
                               nullptr,
                               0,
                               nullptr,
                               slots,
                               nullptr,
                               nullptr,
                               nullptr};
  return PyModuleDef_Init(&module);
}

std::string AddonXML(const std::string& id,
                     const std::string& extension,
                     bool sharedGil,
                     const std::vector<std::string>& dependencies)
{
  std::string xml = "<addon id=\"" + id + "\" name=\"Python test\" version=\"1.0.0\"><requires>";
  for (const auto& dependency : dependencies)
    xml += "<import addon=\"" + dependency + "\" version=\"1.0.0\"/>";
  xml += "</requires><extension point=\"" + extension +
         "\" library=\"test.py\"/><extension point=\"kodi.addon.metadata\">";
  if (sharedGil)
    xml += "<requires-shared-gil>true</requires-shared-gil>";
  xml += "</extension></addon>";
  return xml;
}

ADDON::AddonPtr Addon(const std::string& id,
                      bool sharedGil = false,
                      const std::vector<std::string>& dependencies = {})
{
  CXBMCTinyXML2 doc;
  doc.Parse(AddonXML(id, "xbmc.python.script", sharedGil, dependencies));
  auto info = ADDON::CAddonInfoBuilder::Generate(doc.RootElement(), ADDON::RepositoryDirInfo{});
  return std::make_shared<ADDON::CAddon>(info, ADDON::AddonType::SCRIPT);
}
#endif

struct TestScript
{
  explicit TestScript(std::string_view code) : file(XBMC_CREATETEMPFILE(".py"))
  {
    if (!file)
      return;
    const auto written = file->Write(code.data(), code.size());
    file->Close();
    if (written == static_cast<ssize_t>(code.size()))
      path = XBMC_TEMPFILEPATH(file);
  }

  ~TestScript()
  {
    if (!file)
      return;
    XFILE::CFile::Delete(path + ".ready");
    XFILE::CFile::Delete(path + ".result");
    XBMC_DELETETEMPFILE(file);
  }

  bool Ready() const
  {
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!XFILE::CFile::Exists(path + ".ready"))
    {
      if (std::chrono::steady_clock::now() >= deadline)
        return false;
      std::this_thread::sleep_for(10ms);
    }
    return true;
  }

  std::string Result() const
  {
    std::vector<uint8_t> data;
    XFILE::CFile result;
    result.LoadFile(path + ".result", data);
    return {data.begin(), data.end()};
  }

  XFILE::CFile* file;
  std::string path;
};

class TestPythonRuntime : public testing::Test
{
protected:
  void SetUp() override
  {
#ifndef TARGET_WASM
    static std::once_flag testModules;
    std::call_once(
        testModules,
        []
        {
          ASSERT_EQ(0, PyImport_AppendInittab("_kodi_rendezvous", &InitRendezvous));
          ASSERT_EQ(0, PyImport_AppendInittab("_kodi_shared_gil_test", &InitSharedOnlyExtension));
        });
#endif
    CServiceBroker::RegisterWinSystem(&m_winSystem);
    m_python = CreatePythonRuntime();
    ASSERT_TRUE(m_python->BindingModulesLoaded());
    m_scripts.SetPython(m_python.get());
  }

  void TearDown() override
  {
    m_scripts.Uninitialize();
    m_scripts.SetOwnGilForTesting(false);
    for (const auto& id : m_modules)
    {
      CServiceBroker::GetAddonMgr().UnloadAddon(id);
      XFILE::CDirectory::RemoveRecursive("special://home/addons/" + id);
    }
    CServiceBroker::UnregisterWinSystem();
  }

#ifndef TARGET_WASM
  void InstallModule(const std::string& id,
                     bool sharedGil,
                     const std::vector<std::string>& dependencies = {},
                     const std::string& extension = "xbmc.python.module")
  {
    XFILE::CDirectory::Create("special://home/addons/");
    const std::string path = "special://home/addons/" + id;
    ASSERT_TRUE(XFILE::CDirectory::Create(path));
    XFILE::CFile file;
    ASSERT_TRUE(file.OpenForWrite(path + "/addon.xml"));
    const std::string xml = AddonXML(id, extension, sharedGil, dependencies);
    ASSERT_EQ(file.Write(xml.data(), xml.size()), static_cast<ssize_t>(xml.size()));
    file.Close();
    m_modules.push_back(id);
    ASSERT_TRUE(CServiceBroker::GetAddonMgr().FindAddon(id, ADDON::ORIGIN_SYSTEM,
                                                        ADDON::CAddonVersion{"1.0.0"}));
  }
#endif

  std::unique_ptr<XBPython> m_python;
  CScriptInvocationManager& m_scripts{CScriptInvocationManager::GetInstance()};

private:
  KODI::GUILIB::TEST::CTestWinSystem m_winSystem;
  std::vector<std::string> m_modules;
};

TEST_F(TestPythonRuntime, ContextMenuItemIsInjected)
{
  const TestScript script{R"py(
from pathlib import Path
import sys
import xbmcgui

if isinstance(sys.listitem, xbmcgui.ListItem):
    Path(__file__ + '.result').write_text(sys.listitem.getLabel())
)py"};
  ASSERT_FALSE(script.path.empty());
  const auto item = std::make_shared<CFileItem>();
  item->SetLabel("context item");

  ASSERT_EQ(m_scripts.ExecuteSync(script.path,
                                  std::make_unique<CContextItemAddonInvoker>(m_python.get(), item),
                                  nullptr, {}, 3000),
            0);
  EXPECT_EQ(script.Result(), "context item");
}

TEST_F(TestPythonRuntime, RepeatedTeardownWaitsForPythonThreads)
{
  for (int i = 0; i < 3; ++i)
  {
    const TestScript script{R"py(
from pathlib import Path
from threading import Thread
import time
import xbmcgui

def background():
    time.sleep(0.02)
    item = xbmcgui.ListItem('from a Python thread', offscreen=True)
    Path(__file__ + '.result').write_text(item.getLabel())

Thread(target=background).start()
)py"};
    ASSERT_FALSE(script.path.empty());
    ASSERT_EQ(m_scripts.ExecuteSync(script.path, nullptr, {}, 3000), 0);
    EXPECT_EQ(script.Result(), "from a Python thread");
    m_scripts.Process();
  }
}

TEST_F(TestPythonRuntime, MonitorCallbackCanBeSetPerInstance)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc

class Monitor(xbmc.Monitor):
    pass

first = Monitor()
second = Monitor()
events = []
second.onNotification = lambda sender, method, data: events.append(method)
second.onScanStarted = events.append
Path(__file__ + '.ready').touch()
second.waitForAbort(3)
Path(__file__ + '.result').write_text(','.join(events))
)py"};
  const int id = m_scripts.ExecuteAsync(script.path);
  ASSERT_GE(id, 0);
  ASSERT_TRUE(script.Ready());
  m_python->OnNotification("xbmc", "Player.OnStop", "{}");
  m_python->OnScanStarted("video");
  EXPECT_TRUE(m_scripts.Stop(id));
  EXPECT_EQ(script.Result(), "Player.OnStop,video");
}

TEST_F(TestPythonRuntime, ThreadMonitorReceivesStopAndQuitBeforeAbort)
{
  const TestScript script{R"py(
from pathlib import Path
from threading import Thread
import xbmc

class Monitor(xbmc.Monitor):
    def __init__(self):
        self.notifications = []

    def onNotification(self, sender, method, data):
        super().onNotification(sender, method, data)
        self.notifications.append(method)

def background():
    monitor = Monitor()
    Path(__file__ + '.ready').touch()
    for _ in range(30):
        if monitor.waitForAbort(0.1):
            Path(__file__ + '.result').write_text(','.join(monitor.notifications) + ',abort')
            break

Thread(target=background).start()
)py"};
  ASSERT_FALSE(script.path.empty());
  const int id = m_scripts.ExecuteAsync(script.path);
  ASSERT_GE(id, 0);
  ASSERT_TRUE(script.Ready());

  ANNOUNCEMENT::CAnnouncementManager announcements;
  announcements.AddAnnouncer(m_python.get());
  announcements.Announce(ANNOUNCEMENT::PlayerEvent{
      ANNOUNCEMENT::EVENT::PLAYER::Stop{std::make_shared<CFileItem>(), false, std::nullopt}});
  m_scripts.BeginShutdown();
  m_python->DeferAbortUntilQuit();
  announcements.Announce(ANNOUNCEMENT::SystemEvent{ANNOUNCEMENT::EVENT::SYSTEM::Quit{0}});
  EXPECT_EQ(m_scripts.ExecuteAsync(script.path), -1);
  m_scripts.Stop(id);

  // Keep the announcements queued longer than the grace period for stopping scripts.
  std::thread deliver(
      [&announcements]
      {
        std::this_thread::sleep_for(1400ms);
        announcements.Start();
      });
  m_scripts.Uninitialize();
  deliver.join();
  EXPECT_EQ(script.Result(), "Player.OnStop,System.OnQuit,abort");
}

TEST_F(TestPythonRuntime, ShutdownReleasesGraphicsLockForScriptCleanup)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc, xbmcgui

monitor = xbmc.Monitor()
item = xbmcgui.ListItem('finished')
Path(__file__ + '.ready').touch()
if monitor.waitForAbort(3):
    Path(__file__ + '.result').write_text(item.getLabel())
)py"};
  ASSERT_GE(m_scripts.ExecuteAsync(script.path), 0);
  ASSERT_TRUE(script.Ready());

  auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  std::unique_lock lock(gfx);
  m_scripts.Uninitialize();
  EXPECT_TRUE(gfx.IsLocked());
  EXPECT_EQ(script.Result(), "finished");
}

TEST_F(TestPythonRuntime, SynchronousCallerWaitsForResultDuringShutdown)
{
  const TestScript script{R"py(
from pathlib import Path
import time
import xbmc

monitor = xbmc.Monitor()
Path(__file__ + '.ready').touch()
if monitor.waitForAbort(3):
    time.sleep(0.3)
    Path(__file__ + '.result').write_text('finished')
)py"};
  ASSERT_FALSE(script.path.empty());
  auto caller = std::async(std::launch::async,
                           [&]
                           {
                             const int code = m_scripts.ExecuteSync(script.path, nullptr, {}, 3000);
                             return std::pair{code, script.Result()};
                           });
  ASSERT_TRUE(script.Ready());
  m_scripts.Uninitialize();
  const auto [code, result] = caller.get();
  EXPECT_EQ(code, 0);
  EXPECT_EQ(result, "finished");
}

void CheckShutdownDuringDialog(const TestScript& script, uint32_t messageId)
{
  class ShutdownOnMessage : public KODI::MESSAGING::IMessageTarget
  {
  public:
    explicit ShutdownOnMessage(uint32_t messageId) : m_messageId(messageId) {}
    int GetMessageMask() override { return m_messageId & TMSG_MASK_MESSAGE; }
    void OnApplicationMessage(KODI::MESSAGING::ThreadMessage* message) override
    {
      EXPECT_EQ(message->dwMessage, m_messageId);
      auto& scripts = CScriptInvocationManager::GetInstance();
      EXPECT_TRUE(scripts.IsRunning(id));
      scripts.BeginShutdown();
      EXPECT_TRUE(scripts.Stop(id));
      // The modal dialog cannot return until shutdown has finished waiting for the script.
      EXPECT_TRUE(scripts.WaitForScript(id, 2s));
      received = true;
    }

    int id{-1};
    bool received{false};

  private:
    const uint32_t m_messageId;
  } receiver{messageId};

  auto& scripts = CScriptInvocationManager::GetInstance();
  const auto previous = CServiceBroker::GetAppMessenger();
  const auto messenger = std::make_shared<KODI::MESSAGING::CApplicationMessenger>();
  messenger->RegisterReceiver(&receiver);
  CServiceBroker::RegisterAppMessenger(messenger);
  receiver.id = scripts.ExecuteAsync(script.path);
  const auto deadline = std::chrono::steady_clock::now() + 3s;
  while (!receiver.received && std::chrono::steady_clock::now() < deadline &&
         !scripts.WaitForScript(receiver.id, 10ms))
    messenger->ProcessMessages();
  CServiceBroker::RegisterAppMessenger(previous);
  EXPECT_TRUE(receiver.received);
}

TEST_F(TestPythonRuntime, ShutdownReleasesScriptWaitingForBuiltin)
{
  const TestScript script{R"py(
from threading import Thread
import xbmc
Thread(target=xbmc.executebuiltin, args=('ActivateWindow(shutdownmenu)', True)).start()
)py"};
  CheckShutdownDuringDialog(script, TMSG_EXECUTE_BUILT_IN);
}

TEST_F(TestPythonRuntime, ShutdownReleasesScriptWaitingForOKDialog)
{
  const TestScript script{R"py(
from threading import Thread
import xbmcgui
Thread(target=xbmcgui.Dialog().ok, args=('Heading', 'Message')).start()
)py"};
  CheckShutdownDuringDialog(script, TMSG_GUI_DIALOG_OK);
}

TEST_F(TestPythonRuntime, ShutdownReleasesScriptWaitingForYesNoDialog)
{
  KODI::GUILIB::TEST::CTestGUIComponent gui;
  ASSERT_TRUE(gui.GetWindowManager().Add(new CGUIDialogYesNo));
  const TestScript script{R"py(
from threading import Thread
import xbmcgui
Thread(target=xbmcgui.Dialog().yesno, args=('Heading', 'Message')).start()
)py"};
  CheckShutdownDuringDialog(script, TMSG_GUI_DIALOG_OPEN);
}

TEST_F(TestPythonRuntime, ShutdownReleasesSleepingScript)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc

class Monitor(xbmc.Monitor):
    def onNotification(self, sender, method, data):
        notifications.append(method)

notifications = []
monitor = Monitor()
Path(__file__ + '.ready').touch()
xbmc.sleep(3000)
if monitor.abortRequested():
    Path(__file__ + '.result').write_text(','.join(notifications))
)py"};
  const int id = m_scripts.ExecuteAsync(script.path);
  ASSERT_GE(id, 0);
  ASSERT_TRUE(script.Ready());
  m_scripts.BeginShutdown();
  m_python->DeferAbortUntilQuit();
  ASSERT_TRUE(m_scripts.Stop(id));
  EXPECT_FALSE(m_scripts.WaitForScript(id, 250ms));
  m_python->OnNotification("xbmc", "Player.OnStop", "{}");
  m_python->OnAnnouncement(ANNOUNCEMENT::SystemEvent{ANNOUNCEMENT::EVENT::SYSTEM::Quit{0}});
  EXPECT_TRUE(m_scripts.WaitForScript(id, 2s));
  EXPECT_EQ(script.Result(), "Player.OnStop,System.OnQuit");
}

TEST_F(TestPythonRuntime, ShutdownInterruptPropagatesThroughCallback)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc

class Monitor(xbmc.Monitor):
    def onNotification(self, sender, method, data):
        for _ in range(40):
            xbmc.sleep(50)

monitor = Monitor()
Path(__file__ + '.ready').touch()
try:
    monitor.waitForAbort(3)
except SystemExit:
    Path(__file__ + '.result').write_text('interrupted')
)py"};
  ASSERT_GE(m_scripts.ExecuteAsync(script.path), 0);
  ASSERT_TRUE(script.Ready());
  m_python->OnNotification("xbmc", "Player.OnStop", "{}");
  m_scripts.Uninitialize();
  EXPECT_EQ(script.Result(), "interrupted");
}

TEST_F(TestPythonRuntime, ShutdownInterruptsANonCooperatingScript)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc

try:
    Path(__file__ + '.ready').touch()
    while True:
        xbmc.sleep(10)
finally:
    Path(__file__ + '.result').write_text('interrupted')
)py"};
  ASSERT_FALSE(script.path.empty());
  ASSERT_GE(m_scripts.ExecuteAsync(script.path), 0);
  ASSERT_TRUE(script.Ready());
  m_scripts.Uninitialize();
  EXPECT_EQ(script.Result(), "interrupted");
}

#ifndef TARGET_WASM
TEST_F(TestPythonRuntime, PluginDirectoryEntriesKeepTheirOwnPathsAndFolderFlags)
{
  const std::string id = "plugin.video.kodi.playlist";
  InstallModule(id, false, {}, "xbmc.python.pluginsource");
  constexpr std::string_view script{R"py(
import sys, xbmc, xbmcplugin

handle = int(sys.argv[1])
playlist = xbmc.PlayList(xbmc.PLAYLIST_VIDEO)
playlist.add('shared.mp4')
item = playlist[-1]
xbmcplugin.addDirectoryItem(handle, 'single.mp4', item)
xbmcplugin.addDirectoryItems(handle, [('folder/', item, True), ('movie.mp4', item)])
playlist.clear()
xbmcplugin.endOfDirectory(handle)
)py"};
  XFILE::CFile file;
  ASSERT_TRUE(file.OpenForWrite("special://home/addons/" + id + "/test.py"));
  ASSERT_EQ(file.Write(script.data(), script.size()), static_cast<ssize_t>(script.size()));
  file.Close();

  CFileItemList items;
  ASSERT_TRUE(XFILE::CPluginDirectory{}.GetDirectory(CURL{"plugin://" + id + "/"}, items));
  ASSERT_EQ(items.Size(), 3);
  EXPECT_EQ(items[0]->GetPath(), "single.mp4");
  EXPECT_FALSE(items[0]->IsFolder());
  EXPECT_EQ(items[1]->GetPath(), "folder/");
  EXPECT_TRUE(items[1]->IsFolder());
  EXPECT_EQ(items[2]->GetPath(), "movie.mp4");
  EXPECT_FALSE(items[2]->IsFolder());
}

TEST_F(TestPythonRuntime, OnlyIndependentGilsCanMeetTheRendezvous)
{
  const TestScript hold{R"py(
from pathlib import Path
import _kodi_rendezvous
Path(__file__ + '.result').write_text(str(_kodi_rendezvous.hold()))
)py"};
  const TestScript release{R"py(
import _kodi_rendezvous
_kodi_rendezvous.release()
)py"};
  ASSERT_FALSE(hold.path.empty());
  ASSERT_FALSE(release.path.empty());
  for (const bool ownGil : {false, true})
  {
    m_scripts.SetOwnGilForTesting(ownGil);
    g_holdingGil.Reset();
    g_releaseGil.Reset();
    ASSERT_GE(m_scripts.ExecuteAsync(hold.path, Addon("script.kodi.hold")), 0);
    ASSERT_TRUE(g_holdingGil.Wait(3s));
    EXPECT_EQ(m_scripts.ExecuteSync(release.path, Addon("script.kodi.release"), {}, 5000), 0);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (m_scripts.IsRunning(hold.path) && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(10ms);
    EXPECT_FALSE(m_scripts.IsRunning(hold.path));
    EXPECT_EQ(hold.Result(), ownGil ? "True" : "False");
  }
}

TEST_F(TestPythonRuntime, StoppingScriptAllowsPlaylistCleanup)
{
  const TestScript script{R"py(
from pathlib import Path
import xbmc

playlist = xbmc.PlayList(xbmc.PLAYLIST_VIDEO)
monitor = xbmc.Monitor()
Path(__file__ + '.ready').touch()
if monitor.waitForAbort(3):
    playlist.clear()
    Path(__file__ + '.result').write_text('cleared')
)py"};
  const int id = m_scripts.ExecuteAsync(script.path, Addon("script.kodi.playlist"));
  ASSERT_GE(id, 0);
  ASSERT_TRUE(script.Ready());

  std::unique_lock frameLock(g_application.GetFrameMoveGuard());
  std::unique_lock gfxLock(CServiceBroker::GetWinSystem()->GetGfxContext());
  EXPECT_TRUE(m_scripts.Stop(id));
  EXPECT_EQ(script.Result(), "cleared");
}

TEST_F(TestPythonRuntime, IndependentInterpretersShareThePlaylist)
{
  m_scripts.SetOwnGilForTesting(true);
  const TestScript script{R"py(
import _kodi_rendezvous, sys, xbmc, xbmcgui

playlist = xbmc.PlayList(xbmc.PLAYLIST_VIDEO)
first = sys.argv[1] == 'first'
if first:
    original = xbmcgui.ListItem(offscreen=True)
    original_tag = original.getVideoInfoTag()
    original_tag.setTitle('original')
    playlist.add('shared.mp4', original)
item = playlist[0]
tag = item.getVideoInfoTag()
titles = ('A' * 22, 'B' * 22)
if first:
    tag.setMediaType('movie')
    if not _kodi_rendezvous.hold():
        sys.exit()
    if original.getPath() != 'shared.mp4' or original_tag.getTitle() != 'original':
        sys.exit()
else:
    if tag.getTitle() != 'original':
        sys.exit()
    item.setPath('changed.mp4')
    tag.setTitle(titles[0])
    _kodi_rendezvous.release()
for i in range(100):
    for j in range(100):
        if first:
            tag.setMediaType('musicvideo' if j % 2 else 'movie')
            tag.setTitle(titles[j % 2])
        elif tag.getMediaType() not in ('movie', 'musicvideo') or tag.getTitle() not in titles:
            sys.exit()
    if not playlist[-1].getPath().endswith('.mp4'):
        sys.exit()
    playlist.add(f'{sys.argv[1]}-{i}.mp4')
)py"};
  ASSERT_FALSE(script.path.empty());
  g_holdingGil.Reset();
  g_releaseGil.Reset();
  const int first =
      m_scripts.ExecuteAsync(script.path, Addon("script.kodi.first"), {script.path, "first"});
  ASSERT_GE(first, 0);
  ASSERT_TRUE(g_holdingGil.Wait(3s));
  ASSERT_EQ(m_scripts.ExecuteSync(script.path, Addon("script.kodi.second"), {script.path, "second"},
                                  5000),
            0);
  ASSERT_TRUE(m_scripts.WaitForScript(first, 3s));

  auto& playlist = CServiceBroker::GetPlaylistPlayer().GetPlaylist(KODI::PLAYLIST::Id::TYPE_VIDEO);
  EXPECT_EQ(playlist.size(), 201);
  playlist.Clear();
}

TEST_F(TestPythonRuntime, RoutesDeclaredPythonModuleDependenciesToTheSharedGil)
{
  m_scripts.SetOwnGilForTesting(true);
  InstallModule("script.module.kodi.shared", true);
  InstallModule("script.module.kodi.bridge", false, {"script.module.kodi.shared"});
  const TestScript script{R"py(
from pathlib import Path
import xbmcgui, xbmc, xbmcaddon, xbmcdrm, xbmcplugin, xbmcvfs
try:
    import _kodi_shared_gil_test
    mode = 'shared'
except ImportError:
    mode = 'own'
if isinstance(xbmcgui.ListItem(offscreen=True).getVideoInfoTag(), xbmc.InfoTagVideo):
    Path(__file__ + '.result').write_text(mode)
)py"};
  ASSERT_FALSE(script.path.empty());
  const std::vector<std::pair<ADDON::AddonPtr, std::string>> cases{
      {nullptr, "shared"},
      {Addon("script.kodi.unmarked"), "own"},
      {Addon("script.kodi.marked", true), "shared"},
      {Addon("script.kodi.direct", false, {"script.module.kodi.shared"}), "shared"},
      {Addon("script.kodi.transitive", false, {"script.module.kodi.bridge"}), "shared"},
  };
  for (const auto& [addon, expected] : cases)
  {
    ASSERT_EQ(m_scripts.ExecuteSync(script.path, addon, {}, 3000), 0);
    EXPECT_EQ(script.Result(), expected);
    XFILE::CFile::Delete(script.path + ".result");
  }
}

TEST_F(TestPythonRuntime, OwnGilAllowsDaemonThreadsButRejectsForkAndExec)
{
  m_scripts.SetOwnGilForTesting(true);
  const TestScript script{R"py(
from pathlib import Path
from threading import Thread
import os

result = []
t = Thread(target=lambda: result.append('thread'))
t.start()
t.join()
try:
    t = Thread(target=lambda: result.append('daemon'))
    t.daemon = True
    t.start()
    t.join()
except RuntimeError:
    result.append('no daemon')
if hasattr(os, 'fork'):
    try:
        pid = os.fork()
        if pid == 0:
            os._exit(0)
        os.waitpid(pid, 0)
    except RuntimeError:
        result.append('no fork')
else:
    result.append('no fork')
try:
    os.execv(__file__ + '.nonexistent', ['nonexistent'])
except RuntimeError:
    result.append('no exec')
Path(__file__ + '.result').write_text(','.join(result))
)py"};
  ASSERT_FALSE(script.path.empty());
  ASSERT_EQ(m_scripts.ExecuteSync(script.path, Addon("script.kodi.threadmodes"), {}, 3000), 0);
  EXPECT_EQ(script.Result(), "thread,daemon,no fork,no exec");
}

TEST_F(TestPythonRuntime, AnIncompatibleNativeImportDoesNotRerunTheScript)
{
  const KODI::GUILIB::TEST::CTestGUIComponent gui;
  m_scripts.SetOwnGilForTesting(true);
  const TestScript script{R"py(
with open(__file__ + '.result', 'a') as result:
    result.write('ran')
import _kodi_shared_gil_test
with open(__file__ + '.result', 'a') as result:
    result.write('imported')
)py"};
  ASSERT_FALSE(script.path.empty());
  ASSERT_EQ(m_scripts.ExecuteSync(script.path, Addon("script.kodi.incompatible"), {}, 3000), 0);
  m_scripts.Uninitialize();
  EXPECT_EQ(script.Result(), "ran");
}

TEST_F(TestPythonRuntime, DoesNotReuseAnInterpreterAfterItsGilModeChanges)
{
  m_scripts.SetOwnGilForTesting(true);
  const TestScript script{R"py(
from pathlib import Path
count = globals().get('count', 0) + 1
Path(__file__ + '.result').write_text(str(count))
)py"};
  ASSERT_FALSE(script.path.empty());

  const auto own = Addon("script.kodi.reused");
  const auto shared = Addon("script.kodi.reused", true);
  constexpr int HANDLE = 1001;
  const auto claim = [&]
  {
    m_scripts.ReleasePluginHandle(HANDLE);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (true)
    {
      if (const int handle = m_scripts.GetReusablePluginHandle(script.path); handle >= 0)
        return handle;
      if (std::chrono::steady_clock::now() >= deadline)
        return -1;
      std::this_thread::sleep_for(10ms);
    }
  };

  const int first = m_scripts.ExecuteAsync(script.path, own, {}, true, HANDLE);
  ASSERT_GE(first, 0);
  ASSERT_EQ(claim(), HANDLE);
  EXPECT_EQ(script.Result(), "1");
  EXPECT_EQ(m_scripts.ExecuteAsync(script.path, own, {}, true, HANDLE), first);
  ASSERT_EQ(claim(), HANDLE);
  EXPECT_EQ(script.Result(), "2");
  const int replacement = m_scripts.ExecuteAsync(script.path, shared, {}, true, HANDLE);
  ASSERT_GE(replacement, 0);
  EXPECT_NE(replacement, first);
  ASSERT_EQ(claim(), HANDLE);
  EXPECT_EQ(script.Result(), "1");
  m_scripts.ReleasePluginHandle(HANDLE);
}

TEST_F(TestPythonRuntime, CancellingAnOwnGilScriptLeavesASharedGilScriptRunning)
{
  m_scripts.SetOwnGilForTesting(true);
  const TestScript own{R"py(
from pathlib import Path
import xbmc

monitor = xbmc.Monitor()
Path(__file__ + '.ready').touch()
if monitor.waitForAbort(3):
    Path(__file__ + '.result').write_text('cancelled')
)py"};
  const TestScript shared{R"py(
from pathlib import Path
import sys, time

Path(__file__ + '.ready').touch()
deadline = time.monotonic() + 3
while time.monotonic() < deadline:
    if Path(sys.argv[1]).exists():
        Path(__file__ + '.result').write_text('progress')
        break
    time.sleep(0.01)
)py"};
  ASSERT_FALSE(own.path.empty());
  ASSERT_FALSE(shared.path.empty());
  const int cancelled = m_scripts.ExecuteAsync(own.path, Addon("script.kodi.cancellable"));
  ASSERT_GE(cancelled, 0);
  ASSERT_TRUE(own.Ready());
  ASSERT_GE(m_scripts.ExecuteAsync(shared.path, Addon("script.kodi.other", true),
                                   {shared.path, own.path + ".result"}),
            0);
  ASSERT_TRUE(shared.Ready());
  EXPECT_TRUE(m_scripts.Stop(cancelled));
  m_scripts.Uninitialize();
  EXPECT_EQ(own.Result(), "cancelled");
  EXPECT_EQ(shared.Result(), "progress");
}
#endif

#if GTEST_HAS_DEATH_TEST
TEST(TestPythonRuntimeDeathTest, StuckWorkerTerminatesTheApplication)
{
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  ASSERT_EXIT(
      {
        const TestScript script{R"py(
from pathlib import Path
import sys

Path(__file__ + '.ready').touch()
sys.setswitchinterval(60)
while True:
    pass
)py"};
        auto python = CreatePythonRuntime();
        auto& scripts = CScriptInvocationManager::GetInstance();
        scripts.SetPython(python.get());
        if (scripts.ExecuteAsync(script.path) < 0 || !script.Ready())
          std::_Exit(2);
        scripts.Uninitialize([] { std::fputs("shutdown fallback\n", stderr); });
        std::_Exit(0);
      },
      testing::ExitedWithCode(EXIT_FAILURE), "shutdown fallback");
}
#endif
} // namespace
