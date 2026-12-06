/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "FileItem.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/File.h"
#include "guilib/test/TestGUIStubs.h"
#include "interfaces/AnnouncementEvents.h"
#include "interfaces/AnnouncementManager.h"
#include "interfaces/generic/ScriptInvocationManager.h"
#include "interfaces/python/ContextItemAddonInvoker.h"
#include "interfaces/python/XBPython.h"
#include "messaging/ApplicationMessenger.h"
#include "messaging/IMessageTarget.h"
#include "test/TestUtils.h"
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
    CServiceBroker::RegisterWinSystem(&m_winSystem);
    m_python = CreatePythonRuntime();
    ASSERT_TRUE(m_python->BindingModulesLoaded());
    m_scripts.SetPython(m_python.get());
  }

  void TearDown() override
  {
    m_scripts.Uninitialize();
    CServiceBroker::UnregisterWinSystem();
  }

  std::unique_ptr<XBPython> m_python;
  CScriptInvocationManager& m_scripts{CScriptInvocationManager::GetInstance()};

private:
  KODI::GUILIB::TEST::CTestWinSystem m_winSystem;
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
