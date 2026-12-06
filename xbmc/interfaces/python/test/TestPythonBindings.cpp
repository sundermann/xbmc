/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

// clang-format off
#include <Python.h>
// clang-format on

#include "ServiceBroker.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIControlGroup.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/WindowIDs.h"
#include "guilib/test/TestGUIStubs.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "interfaces/legacy/AddonUtils.h"
#include "interfaces/python/AddonPythonInvoker.h"
#include "interfaces/python/InterpreterContext.h"
#include "interfaces/python/bindings/Interpreter.h"
#include "platform/Environment.h"
#include "test/TestUtils.h"

#ifdef HAS_WEB_INTERFACE
#include "network/httprequesthandler/python/HTTPPythonWsgiInvoker.h"
#endif

#include <gtest/gtest.h>

#include <string>

namespace
{

// on failure the traceback goes to stderr
bool RunPy(const char* code)
{
  return PyRun_SimpleString(code) == 0;
}

class TestPythonBindings : public ::testing::Test
{
protected:
  static void SetUpTestSuite()
  {
    CAddonPythonInvoker::GlobalInitializeModules();
#ifdef HAS_WEB_INTERFACE
    CHTTPPythonWsgiInvoker::GlobalInitializeModules();
#endif

    PyConfig config;
    PyConfig_InitPythonConfig(&config);
    config.optimization_level = 0;
#if defined(TARGET_WINDOWS)
    // same stdlib location init_emu_environ hands the running app
    const std::string home = CSpecialProtocol::TranslatePath("special://xbmc/system/python");
    PyConfig_SetBytesString(&config, &config.home, home.c_str());
#endif
    // PYTHONOPTIMIZE can raise the configured optimization level and strip the test assertions.
    const std::string previousOptimize = CEnvironment::getenv("PYTHONOPTIMIZE");
    CEnvironment::unsetenv("PYTHONOPTIMIZE");
    const PyStatus status = Py_InitializeFromConfig(&config);
    CEnvironment::setenv("PYTHONOPTIMIZE", previousOptimize);
    PyConfig_Clear(&config);

    // a failed init leaves no usable interpreter; the tests skip rather than run in that process state
    s_pythonUp = !PyStatus_Exception(status);
    if (s_pythonUp)
    {
      ASSERT_EQ(PyDict_GetItemString(PyEval_GetBuiltins(), "__debug__"), Py_True);
      s_mainImportOk = RunPy("import xbmc, xbmcgui, xbmcplugin, xbmcaddon, xbmcvfs, xbmcdrm\n");
#ifdef HAS_WEB_INTERFACE
      s_mainImportOk = RunPy("import xbmcwsgi\n") && s_mainImportOk;
#endif
    }
  }

  static bool s_pythonUp;
  static bool s_mainImportOk;

  static void TearDownTestSuite()
  {
    if (s_pythonUp)
      KODI::PYTHON::FinalizeRuntime();
  }
};

bool TestPythonBindings::s_pythonUp = false;
bool TestPythonBindings::s_mainImportOk = false;

TEST_F(TestPythonBindings, ImportModules)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  EXPECT_TRUE(s_mainImportOk);
}

TEST_F(TestPythonBindings, ModuleMetadata)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
from xml.etree import ElementTree

manifest = xbmcvfs.translatePath('special://xbmc/addons/xbmc.python/addon.xml')
api_version = ElementTree.parse(manifest).getroot().attrib['version']

for name in ('xbmc', 'xbmcgui', 'xbmcplugin', 'xbmcaddon', 'xbmcvfs', 'xbmcdrm', 'xbmcwsgi'):
    if name not in globals():
        continue  # WSGI is optional
    module = globals()[name]
    assert module.__author__ == 'Team Kodi <http://kodi.tv>'
    assert isinstance(module.__date__, str) and module.__date__
    assert module.__version__ == api_version
    assert module.__credits__ == 'Team Kodi'
    assert module.__platform__ == 'ALL'
)py"));
}

TEST_F(TestPythonBindings, ControlsAreHashableAndReturnNotImplementedForUnrelatedTypes)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
control = xbmcgui.ControlLabel(0, 0, 1, 1, 'label')
assert {control: 'handler'}[control] == 'handler'
assert control in {control}
assert control.__eq__(None) is NotImplemented
assert control.__lt__(None) is NotImplemented
assert control.__gt__(None) is NotImplemented
assert not (control == None)
)py"));
}

TEST_F(TestPythonBindings, ActionsHashLikeTheirIds)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
action = xbmcgui.Action()
assert {action: 'handler'}[xbmcgui.Action()] == 'handler'
assert action in {action.getId()}
)py"));
}

TEST_F(TestPythonBindings, PlainInstancesAcceptAttributes)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
item = xbmcgui.ListItem(offscreen=True)
item.foo = 1
assert item.foo == 1
)py"));
}

TEST_F(TestPythonBindings, PublicApiMatchesStubs)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);

  const std::string path = XBMC_REF_FILE_PATH("xbmc/interfaces/python/stubs");
  PyObject* stubPath = PyUnicode_DecodeFSDefault(path.c_str());
  ASSERT_NE(stubPath, nullptr);
  PyObject* globals = PyModule_GetDict(PyImport_AddModule("__main__"));
  const int result = PyDict_SetItemString(globals, "stub_path", stubPath);
  Py_DECREF(stubPath);
  ASSERT_EQ(result, 0);

  EXPECT_TRUE(RunPy(R"py(
import ast
from pathlib import Path

def check_stubs(path, scope, nodes):
    for node in nodes:
        if isinstance(node, (ast.ClassDef, ast.FunctionDef)):
            assert hasattr(scope, node.name), (path, scope, node.name)
            member = getattr(scope, node.name)
            if isinstance(node, ast.ClassDef):
                assert isinstance(member, type), (path, node.name)
                check_stubs(path, member, node.body)
            else:
                assert callable(member), (path, scope, node.name)
        elif isinstance(node, ast.AnnAssign):
            assert hasattr(scope, node.target.id), (path, scope, node.target.id)

for name in ('xbmc', 'xbmcgui', 'xbmcplugin', 'xbmcaddon', 'xbmcvfs', 'xbmcdrm', 'xbmcwsgi'):
    if name not in globals():
        continue  # WSGI is optional
    path = Path(stub_path) / (name + '.pyi')
    check_stubs(path, globals()[name], ast.parse(path.read_bytes(), filename=str(path)).body)
)py"));
}

// ListItem tests use offscreen objects so they do not need a window system.
TEST_F(TestPythonBindings, DirectConstructWithKwargs)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui
li = xbmcgui.ListItem(label='direct', label2='other', path='test.mp4', offscreen=True)
assert li.getLabel() == 'direct', li.getLabel()
assert li.getLabel2() == 'other', li.getLabel2()
assert li.getPath() == 'test.mp4', li.getPath()
)py"));
}

TEST_F(TestPythonBindings, SubclassCallsSuperNew)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
class Item(xbmcgui.ListItem):
    def __new__(cls, label):
        return super().__new__(cls, label, offscreen=True)

item = Item('sub')
assert isinstance(item, Item)
assert item.getLabel() == 'sub'
)py"));
}

// construction happens in tp_new, which drops keyword arguments when retrying for a subclass, so offscreen must be positional here
TEST_F(TestPythonBindings, SubclassExtraKwargs)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui
class Item(xbmcgui.ListItem):
    def __init__(self, label, label2, path, offscreen, extra=None):
        super().__init__(label, label2, path, offscreen)
        self.extra = extra
li = Item('sub', '', '', True, extra=7)
assert li.getLabel() == 'sub', li.getLabel()
assert li.extra == 7
)py"));
}

// a class defined in Python sets its own class attributes; the wrapped types still refuse them
TEST_F(TestPythonBindings, SubclassSetsClassAttributes)
{
#if PY_VERSION_HEX < 0x030A0000
  GTEST_SKIP() << "the wrapped types are told apart by Py_TPFLAGS_IMMUTABLETYPE, which is 3.10+";
#else
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import gc, sys, weakref, xbmc
gc.collect()
meta = type(xbmc.Player)
refs = sys.getrefcount(meta)
class Watcher(xbmc.Player):
    stops = 0
Watcher.stops += 1
Watcher.extra = 'set'
assert Watcher.stops == 1 and Watcher.extra == 'set'
Watcher.alias = Watcher
watcher = weakref.ref(Watcher)
del Watcher
gc.collect()
assert watcher() is None
assert sys.getrefcount(meta) == refs
try:
    xbmc.Player.stops = 1
except AttributeError:
    pass
else:
    raise AssertionError('xbmc.Player took a class attribute')
)py"));
#endif
}

// the service addon idiom: an __init__ that never calls super() must still yield a constructed C++ object
TEST_F(TestPythonBindings, SubclassNeverCallsSuper)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui
class A(xbmcgui.Action):
    def __init__(self):
        pass
a = A()
assert a.getId() == -1, a.getId()

import xbmc
class Monitor(xbmc.Monitor):
    def __init__(self):
        self.marker = 7
m = Monitor()
assert m.marker == 7
assert not m.abortRequested()
)py"));
}

TEST_F(TestPythonBindings, WindowSubclassReceivesAction)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);

  KODI::GUILIB::TEST::CTestWinSystem winSystem;
  CServiceBroker::RegisterWinSystem(&winSystem);
  {
    using KODI::GUILIB::TEST::CTestGUIComponent;
    CTestGUIComponent gui(CTestGUIComponent::InfoManager::WITH);
    const bool created = RunPy(R"py(
import xbmcgui
class AddonWindow(xbmcgui.Window):
    def __init__(self):
        self.actions = []

    def onAction(self, action):
        assert isinstance(action, xbmcgui.Action)
        self.actions.append(action)
        if len(self.actions) == 1:
            self.default_action(action)

    def default_action(self, action):
        super().onAction(action)

addon_window = AddonWindow()
addon_window.onAction(xbmcgui.Action())
assert len(addon_window.actions) == 1
addon_window.actions.clear()
)py");
    EXPECT_TRUE(created);
    if (created)
    {
      CGUIWindow* window = gui.GetWindowManager().GetWindow(WINDOW_PYTHON_START);
      EXPECT_NE(window, nullptr);
      if (window)
      {
        window->AddControl(new CGUIControlGroup(WINDOW_PYTHON_START, 101, 0, 0, 40, 40));
        EXPECT_TRUE(RunPy("addon_window.control = addon_window.getControl(101)\n"));
        window->OnAction(CAction(ACTION_SELECT_ITEM));
        EXPECT_TRUE(RunPy("import xbmc\n"
                          "xbmc.sleep(10)\n"
                          "assert [a.getId() for a in addon_window.actions] == "
                          "[xbmcgui.ACTION_SELECT_ITEM], "
                          "addon_window.actions\n"));
      }
    }
    EXPECT_TRUE(RunPy("import gc\nglobals().pop('addon_window', None)\ngc.collect()\n"));
    EXPECT_EQ(gui.GetWindowManager().GetWindow(WINDOW_PYTHON_START), nullptr);
  }
  CServiceBroker::UnregisterWinSystem();
}

TEST_F(TestPythonBindings, NoneInsideContainers)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui
li = xbmcgui.ListItem('none-in-containers', '', '', True)

li.setArt({'thumb': 'a.png', 'poster': None})
assert li.getArt('thumb') == 'a.png', li.getArt('thumb')
assert li.getArt('poster') == '', repr(li.getArt('poster'))

li.setProperties({'alpha': '1', 'beta': None})
assert li.getProperty('beta') == '', repr(li.getProperty('beta'))

li.setCast([{'name': 'A', 'role': 'B', 'thumbnail': None}])
li.setInfo('video', {'title': 'x', 'plot': None})

li.getVideoInfoTag().setStudios(['a', None])
)py"));
}

TEST_F(TestPythonBindings, BytesAsString)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import pickle
import xbmcgui
li = xbmcgui.ListItem('bytes-as-string', '', '', True)

li.setProperty('ascii', b'plain')
assert li.getProperty('ascii') == 'plain', repr(li.getProperty('ascii'))

li.setProperty('utf8', 'caf\u00e9'.encode('utf-8'))
assert li.getProperty('utf8') == 'caf\u00e9', repr(li.getProperty('utf8'))

# What add-ons storing a pickle actually pass: protocol 0 is text, which
# Python 3 hands back as bytes
blob = pickle.dumps({'a': 1}, protocol=0)
li.setProperty('pickle', blob)
assert pickle.loads(li.getProperty('pickle').encode('utf-8')) == {'a': 1}

# As a dict value, which goes through the same conversion
li.setProperties({'alpha': '1', 'beta': b'two'})
assert li.getProperty('beta') == 'two', repr(li.getProperty('beta'))

# Bytes that are not text are refused rather than stored
try:
    li.setProperty('binary', b'\xff\xfe')
except TypeError:
    pass
else:
    raise AssertionError('binary bytes were accepted')
)py"));
}

TEST_F(TestPythonBindings, FileContextManager)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcvfs
p = 'special://temp/binding-ctx.txt'
with xbmcvfs.File(p, 'w') as f:
    f.write('hello')
with xbmcvfs.File(p) as f:
    assert f.read() == 'hello', repr(f.read())
xbmcvfs.delete(p)
)py"));
}

// An xbmc type returned by xbmcgui must be the same type as from xbmc.
TEST_F(TestPythonBindings, CrossModule)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmc, xbmcgui
li = xbmcgui.ListItem('cast', '', '', True)
tag = li.getVideoInfoTag()
assert isinstance(tag, xbmc.InfoTagVideo)
tag.setCast([xbmc.Actor('a', 'lead'), xbmc.Actor('b')])
)py"));
}

TEST_F(TestPythonBindings, IteratorsAsVectorArguments)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
from itertools import chain

tag = xbmc.InfoTagVideo(offscreen=True)
tag.setCast(iter([xbmc.Actor('a')]))
assert [actor.getName() for actor in tag.getActors()] == ['a']
tag.setGenres(filter(bool, ['Comedy', '', 'Drama']))
assert tag.getGenres() == ['Comedy', 'Drama']
tag.setGenres('')
assert tag.getGenres() == []
tag.setGenres('AB')
assert tag.getGenres() == ['A', 'B']
tag.setGenres(b'')
assert tag.getGenres() == []

item = xbmcgui.ListItem(offscreen=True)
xbmcplugin.addDirectoryItems(-1, chain([('movie.mp4', item)]))
assert item.getPath() == 'movie.mp4'
)py"));
}

TEST_F(TestPythonBindings, GeneratorElementsLiveThroughTheCall)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
# Retain finalized objects so premature finalization fails an assertion safely.
finalized = []
class TemporaryActor(xbmc.Actor):
    def __del__(self):
        finalized.append(self)
        self.setName('finalized')

tag = xbmc.InfoTagVideo(offscreen=True)
tag.setCast(TemporaryActor(name) for name in ('a', 'b'))
assert len(finalized) == 2
assert [actor.getName() for actor in tag.getActors()] == ['a', 'b']

class TemporaryItem(xbmcgui.ListItem):
    def __del__(self):
        finalized.append((self, self.getPath()))

items = ((path, TemporaryItem(offscreen=True)) for path in ('movie.mp4',))
xbmcplugin.addDirectoryItems(-1, items)
assert finalized[-1][1] == 'movie.mp4'
del finalized
)py"));
}

TEST_F(TestPythonBindings, OffscreenGuiLockKeepsGil)
{
  ASSERT_TRUE(s_mainImportOk);
  const auto context = XBMCAddon::InterpreterContext::Get();
  auto* const state = PyThreadState_Get();
  XBMCAddonUtils::GuiLock lock(context.get(), true);
  EXPECT_EQ(PyThreadState_GetUnchecked(), state);
}

TEST_F(TestPythonBindings, InfoTagsKeepListItemAlive)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import gc
import weakref

for getter in ('getVideoInfoTag', 'getMusicInfoTag', 'getPictureInfoTag', 'getGameInfoTag'):
    item = xbmcgui.ListItem(offscreen=True)
    owner = weakref.ref(item)
    tag = getattr(item, getter)()
    del item
    assert owner() is not None, getter
    del tag
    assert owner() is None, getter

    item = xbmcgui.ListItem(offscreen=True)
    owner = weakref.ref(item)
    item.tag = getattr(item, getter)()
    del item
    gc.collect()
    assert owner() is None, getter
)py"));
}

// python owns each object in a returned list
TEST_F(TestPythonBindings, ListElementsAreOwned)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmc, xbmcgui
li = xbmcgui.ListItem('owned', '', '', True)
tag = li.getVideoInfoTag()
tag.setCast([xbmc.Actor('a', 'lead'), xbmc.Actor('b')])
actors = tag.getActors()
assert [a.getName() for a in actors] == ['a', 'b'], [a.getName() for a in actors]
del li, tag
assert actors[0].getRole() == 'lead', actors[0].getRole()
del actors
)py"));
}

TEST_F(TestPythonBindings, TwoSubInterpreters)
{
  if (!s_pythonUp)
    GTEST_SKIP() << "python runtime not initialized";
  ASSERT_TRUE(s_mainImportOk);
  PyThreadState* mainState = PyThreadState_Get();

  PyThreadState* first = Py_NewInterpreter();
  ASSERT_NE(first, nullptr);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui, xbmc
li = xbmcgui.ListItem('first', '', '', True)
assert li.getLabel() == 'first'
assert isinstance(li.getVideoInfoTag(), xbmc.InfoTagVideo)
)py"));
  const PyObject* firstType =
      PyDict_GetItemString(PyModule_GetDict(PyImport_AddModule("xbmcgui")), "ListItem");

  PyThreadState_Swap(mainState);
  PyThreadState* second = Py_NewInterpreter();
  ASSERT_NE(second, nullptr);
  EXPECT_TRUE(RunPy(R"py(
import xbmc, xbmcgui
li = xbmcgui.ListItem('second', '', '', True)
assert li.getLabel() == 'second'
assert isinstance(li.getVideoInfoTag(), xbmc.InfoTagVideo)
del li
)py"));
  const PyObject* secondType =
      PyDict_GetItemString(PyModule_GetDict(PyImport_AddModule("xbmcgui")), "ListItem");
  EXPECT_NE(firstType, nullptr);
  EXPECT_NE(secondType, nullptr);
  EXPECT_NE(firstType, secondType);
  Py_EndInterpreter(second);

  PyThreadState_Swap(first);
  EXPECT_TRUE(RunPy(R"py(
li2 = xbmcgui.ListItem('again', '', '', True)
assert li2.getLabel() == 'again'
assert type(li2) is type(li)
del li, li2
)py"));
  Py_EndInterpreter(first);

  PyThreadState_Swap(mainState);
  EXPECT_TRUE(RunPy(R"py(
import xbmcgui
assert xbmcgui.ListItem('main', '', '', True).getLabel() == 'main'
)py"));
}

#ifdef HAS_WEB_INTERFACE
TEST_F(TestPythonBindings, WsgiResponseBodyKeepsResponseAlive)
{
  ASSERT_TRUE(s_mainImportOk);
  EXPECT_TRUE(RunPy(R"py(
import xbmcwsgi
start_response = xbmcwsgi.WsgiResponse()
write = start_response('200 OK', [('Content-Type', 'text/plain')])
assert isinstance(write, xbmcwsgi.WsgiResponseBody)
del start_response
write('body')
)py"));
}
#endif

} // namespace
