/*
 *  Copyright (C) 2013-2018 Team Kodi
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

#include "PythonInvoker.h"

#include "ServiceBroker.h"
#include "addons/AddonManager.h"
#include "addons/addoninfo/AddonInfo.h"
#include "addons/addoninfo/AddonType.h"
#include "application/Application.h"
#include "dialogs/GUIDialogKaiToast.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "interfaces/python/PyContext.h"
#include "interfaces/python/PythonToCppException.h"
#include "interfaces/python/bindings/Interpreter.h"
#include "interfaces/python/pythreadstate.h"
#include "messaging/ApplicationMessenger.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
#include "threads/SingleLock.h"
#include "threads/SystemClock.h"
#include "threads/Thread.h"
#include "utils/CharsetConverter.h"
#include "utils/FileUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/XTimeUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

// clang-format off
// This breaks fmt because of SEP define, don't include
// before anything that includes logging
#include <osdefs.h>
// clang-format on

#include "XBPython.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <iterator>
#include <utility>

#ifdef TARGET_WINDOWS
extern "C" FILE* fopen_utf8(const char* _Filename, const char* _Mode);
#else
#define fopen_utf8 fopen
#endif

#define PY_PATH_SEP DELIM

// Time before ill-behaved scripts are terminated
#define PYTHON_SCRIPT_TIMEOUT 5000ms // ms

using namespace XFILE;
using namespace std::chrono_literals;

static const std::string getListOfAddonClassesAsString(
    XBMCAddon::AddonClass::Ref<XBMCAddon::InterpreterContext>& languageHook)
{
  std::string message;
  std::unique_lock l(*(languageHook.get()));
  const std::set<XBMCAddon::AddonClass*>& acs = languageHook->GetRegisteredAddonClasses();
  bool firstTime = true;
  for (const auto& iter : acs)
  {
    if (!firstTime)
      message += ",";
    else
      firstTime = false;
    message += iter->GetClassname();
  }

  return message;
}

CPythonInvoker::CPythonInvoker(XBPython* python) : m_python(python)
{
}

CPythonInvoker::~CPythonInvoker()
{
  assert(!m_interpreter);
}

bool CPythonInvoker::Execute(
    const std::string& script,
    const std::vector<std::string>& arguments /* = std::vector<std::string>() */)
{
  if (script.empty())
    return false;

  if (!CFileUtils::Exists(script))
  {
    CLog::Log(LOGERROR, "CPythonInvoker({}): python script \"{}\" does not exist", GetId(),
              CSpecialProtocol::TranslatePath(script));
    return false;
  }

  if (m_stop)
    return false;

  return IPythonInvoker::Execute(script, arguments);
}

bool CPythonInvoker::execute(const std::string& script, const std::vector<std::string>& arguments)
{
  std::vector<std::wstring> w_arguments;
  for (const auto& argument : arguments)
  {
    std::wstring w_argument;
    g_charsetConverter.utf8ToW(argument, w_argument, false);
    w_arguments.push_back(w_argument);
  }
  return execute(script, w_arguments);
}

bool CPythonInvoker::execute(const std::string& script, std::vector<std::wstring>& arguments)
{
  const bool newInterpreter = !m_interpreter;
  if (newInterpreter)
  {
    m_interpreter = std::make_unique<KODI::PYTHON::Interpreter>(GetMode());
    std::unique_lock lock(m_critical);
    m_threadState = m_interpreter->GetThreadState();
  }
  InvokerState state = InvokerStateFailed;
  m_interpreter->Run([&] { state = ExecuteActive(script, arguments, newInterpreter); });
  setState(state);
  return true;
}

InvokerState CPythonInvoker::ExecuteActive(const std::string& script,
                                           std::vector<std::wstring>& arguments,
                                           bool newInterpreter)
{
  // copy the code/script into a local string buffer
  m_sourceFile = script;
  std::set<std::string> pythonPath;

  CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): start processing", GetId(), m_sourceFile);

  // Useful for add-on performance metrics, and the counterpart to the "script
  // termination took {}ms" line in stop(): this covers sub-interpreter creation,
  // sys.path setup and the script body, i.e. what a user perceives as the time
  // taken for an add-on to start.
  const auto startTime = std::chrono::steady_clock::now();

  std::string realFilename(CSpecialProtocol::TranslatePath(m_sourceFile));
  std::string scriptDir = URIUtils::GetDirectory(realFilename);
  URIUtils::RemoveSlashAtEnd(scriptDir);

  if (newInterpreter)
  {
    auto* worker = CThread::GetCurrentThread();
    m_context =
        new XBMCAddon::InterpreterContext(m_python, worker ? &worker->GetStopWaitEvent() : nullptr);
    m_context->Publish();
    onInitialization();
    setState(InvokerStateInitialized);

    if (realFilename == m_sourceFile)
      CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): the source file to load is \"{}\"", GetId(),
                m_sourceFile, m_sourceFile);
    else
      CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): the source file to load is \"{}\" (\"{}\")",
                GetId(), m_sourceFile, m_sourceFile, realFilename);

    // get path from script file name and add python path's
    // this is used for python so it will search modules from script path first
    pythonPath.emplace(scriptDir);

    // add all addon module dependencies to path
    if (m_addon)
    {
      std::set<std::string> paths;
      getAddonModuleDeps(m_addon, paths);
      for (const auto& it : paths)
        pythonPath.emplace(it);
    }
    else
    { // for backwards compatibility.
      // we don't have any addon so just add all addon modules installed
      CLog::Log(
          LOGWARNING,
          "CPythonInvoker({}): Script invoked without an addon. Adding all addon "
          "modules installed to python path as fallback. This behaviour will be removed in future "
          "version.",
          GetId());
      ADDON::VECADDONS addons;
      CServiceBroker::GetAddonMgr().GetAddons(addons, ADDON::AddonType::SCRIPT_MODULE);
      for (unsigned int i = 0; i < addons.size(); ++i)
        pythonPath.emplace(CSpecialProtocol::TranslatePath(addons[i]->LibPath()));
    }

    PyObject* sysPath = PySys_GetObject("path");

    std::for_each(pythonPath.crbegin(), pythonPath.crend(),
                  [&sysPath](const auto& path)
                  {
                    PyObject* pyPath = PyUnicode_FromString(path.c_str());
                    PyList_Insert(sysPath, 0, pyPath);

                    Py_DECREF(pyPath);
                  });

    CLog::Log(LOGDEBUG, "CPythonInvoker({}): full python path:", GetId());

    Py_ssize_t pathListSize = PyList_Size(sysPath);

    for (Py_ssize_t index = 0; index < pathListSize; index++)
    {
      if (index == 0 && !pythonPath.empty())
        CLog::Log(LOGDEBUG, "CPythonInvoker({}):   custom python path:", GetId());

      if (index == static_cast<ssize_t>(pythonPath.size()))
        CLog::Log(LOGDEBUG, "CPythonInvoker({}):   default python path:", GetId());

      PyObject* pyPath = PyList_GetItem(sysPath, index);
      CLog::Log(LOGDEBUG, "CPythonInvoker({}):     {}", GetId(), PyUnicode_AsUTF8(pyPath));
    }

  }

  PyObject* sysArgv = PyList_New(0);

  if (arguments.empty())
    arguments.emplace_back(L"");

  CLog::Log(LOGDEBUG, "CPythonInvoker({}): adding args:", GetId());

  for (const auto& arg : arguments)
  {
    PyObject* pyArg = PyUnicode_FromWideChar(arg.c_str(), arg.length());
    PyList_Append(sysArgv, pyArg);
    CLog::Log(LOGDEBUG, "CPythonInvoker({}):  {}", GetId(), PyUnicode_AsUTF8(pyArg));

    Py_DECREF(pyArg);
  }

  PySys_SetObject("argv", sysArgv);
  Py_DECREF(sysArgv);

  CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): entering source directory {}", GetId(), m_sourceFile,
            scriptDir);
  PyObject* module = PyImport_AddModule("__main__");
  PyObject* moduleDict = PyModule_GetDict(module);

  bool failed = false;
  std::string exceptionType, exceptionValue, exceptionTraceback;
  if (!m_stop)
  {
    try
    {
      // run script from file
      // We need to have python open the file because on Windows the DLL that python
      //  is linked against may not be the DLL that xbmc is linked against so
      //  passing a FILE* to python from an fopen has the potential to crash.

      PyObject* pyRealFilename = Py_BuildValue("s", realFilename.c_str());
#if PY_VERSION_HEX >= 0x030e0000
      FILE* fp = Py_fopen(pyRealFilename, "rb");
#else
      FILE* fp = _Py_fopen_obj(pyRealFilename, "rb");
#endif
      Py_DECREF(pyRealFilename);

      if (fp != NULL)
      {
        PyObject* f = PyUnicode_FromString(realFilename.c_str());
        PyDict_SetItemString(moduleDict, "__file__", f);

        onPythonModuleInitialization(moduleDict);

        Py_DECREF(f);
        setState(InvokerStateRunning);
        XBMCAddon::Python::PyContext
            pycontext; // this is a guard class that marks this callstack as being in a python context
        executeScript(fp, realFilename, moduleDict);
      }
      else
        CLog::Log(LOGERROR, "CPythonInvoker({}, {}): {} not found!", GetId(), m_sourceFile,
                  m_sourceFile);
    }
    catch (const XbmcCommons::Exception& e)
    {
      setState(InvokerStateFailed);
      e.LogThrowMessage();
      failed = true;
    }
    catch (...)
    {
      setState(InvokerStateFailed);
      CLog::Log(LOGERROR, "CPythonInvoker({}, {}): failure in script", GetId(), m_sourceFile);
      failed = true;
    }
  }

  InvokerState stateToSet;
  if (!failed && !PyErr_Occurred())
  {
    CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): script successfully run in {}ms", GetId(),
              m_sourceFile,
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - startTime)
                  .count());
    stateToSet = InvokerStateScriptDone;
    onSuccess();
  }
  else if (PyErr_ExceptionMatches(PyExc_SystemExit))
  {
    CLog::Log(LOGDEBUG, "CPythonInvoker({}, {}): script aborted after {}ms", GetId(), m_sourceFile,
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - startTime)
                  .count());
    stateToSet = InvokerStateFailed;
    onAbort();
  }
  else
  {
    stateToSet = InvokerStateFailed;

    // if it failed with an exception we already logged the details
    if (!failed)
    {
      const bool importError = PyErr_ExceptionMatches(PyExc_ImportError);
      PythonBindings::PythonToCppException* e = NULL;
      if (PythonBindings::PythonToCppException::ParsePythonException(exceptionType, exceptionValue,
                                                                     exceptionTraceback))
        e = new PythonBindings::PythonToCppException(exceptionType, exceptionValue,
                                                     exceptionTraceback);
      else
        e = new PythonBindings::PythonToCppException();

      e->LogThrowMessage();
      delete e;

      if (GetMode() == KODI::PYTHON::InterpreterMode::OWN_GIL && importError &&
          exceptionValue.find("does not support loading in subinterpreters") != std::string::npos)
        CLog::Log(LOGERROR,
                  "Python add-on '{}': the native extension requires the shared GIL. Set "
                  "<requires-shared-gil>true</requires-shared-gil> in the add-on or Python module "
                  "dependency's metadata.",
                  m_addon->ID());
    }

    onError(exceptionType, exceptionValue, exceptionTraceback);
  }

  PyErr_Clear();
  WaitForThreads();
  m_context->ClearCallbacks();
  return stateToSet;
}

void CPythonInvoker::WaitForThreads()
{
  PyThreadState* const current = PyThreadState_Get();
  for (;;)
  {
    PyThreadState* thread = PyInterpreterState_ThreadHead(PyThreadState_GetInterpreter(current));
    while (thread && thread == current)
      thread = PyThreadState_Next(thread);
    if (!thread)
      return;

    XBMCAddon::Python::PyGILLock unlock;
    KODI::TIME::Sleep(10ms);
  }
}

void CPythonInvoker::executeScript(FILE* fp, const std::string& script, PyObject* moduleDict)
{
  if (fp == NULL || script.empty() || moduleDict == NULL)
    return;

  const PyObjectPtr result(
      PyRun_FileExFlags(fp, script.c_str(), Py_file_input, moduleDict, moduleDict, 1, nullptr));
}

FILE* CPythonInvoker::PyFile_AsFileWithMode(PyObject* py_file, const char* mode)
{
  PyObject* ret = PyObject_CallMethod(py_file, "flush", "");
  if (ret == NULL)
    return NULL;
  Py_DECREF(ret);

  int fd = PyObject_AsFileDescriptor(py_file);
  if (fd == -1)
    return NULL;

  FILE* f = fdopen(fd, mode);
  if (f == NULL)
  {
    PyErr_SetFromErrno(PyExc_OSError);
    return NULL;
  }

  return f;
}

bool CPythonInvoker::RequestStop()
{
  if (m_stop.exchange(true))
    return true;
  if (IsRunning())
    setState(InvokerStateStopping);
  m_python->NotifyScriptAborting(this);
  m_python->PulseGlobalEvent();
  return true;
}

bool CPythonInvoker::stop(bool abort)
{
  RequestStop();

  // A script can still need the GUI locks to finish its cleanup.
  const auto waitForStop = [this](std::chrono::milliseconds duration)
  {
    auto* winSystem = CServiceBroker::GetWinSystem();
    if (!winSystem)
      return m_stoppedEvent.Wait(duration);

    CSingleExit exitGfx(winSystem->GetGfxContext());
    CSingleExit exitFrameMove(g_application.GetFrameMoveGuard());
    return m_stoppedEvent.Wait(duration);
  };

  XbmcThreads::EndTime<> timeout(PYTHON_SCRIPT_TIMEOUT);
  while (!waitForStop(std::min(timeout.GetTimeLeft(), 15ms)))
  {
    if (timeout.IsTimePast())
      return Interrupt();

    // Python dialogs rely on messages from the application thread to close.
    if (const auto messenger = CServiceBroker::GetAppMessenger();
        messenger && messenger->IsProcessThread())
    {
      messenger->ProcessWindowMessages();
      messenger->ProcessMessages();
    }
  }
  return true;
}

bool CPythonInvoker::Interrupt()
{
  PyThreadState* cancelState = nullptr;
  {
    std::unique_lock lock(m_critical);
    if (!m_threadState || m_raisingExit > 0)
      return true;
    cancelState = PyThreadState_New(PyThreadState_GetInterpreter(m_threadState));
    if (!cancelState)
    {
      CLog::LogF(LOGERROR, "({}) PyThreadState_New failed", GetId());
      return false;
    }
    ++m_raisingExit;
  }

  PyEval_RestoreThread(cancelState);
  PyInterpreterState* const interpreter = PyThreadState_GetInterpreter(cancelState);
  for (auto* state = PyInterpreterState_ThreadHead(interpreter); state;
       state = PyThreadState_Next(state))
  {
    if (state != cancelState)
      PyThreadState_SetAsyncExc(state->thread_id, PyExc_SystemExit);
  }
  PyThreadState_Clear(cancelState);
  PyThreadState_DeleteCurrent();
  --m_raisingExit;
  m_python->PulseGlobalEvent();
  return true;
}

void CPythonInvoker::onExecutionDone()
{
  {
    std::unique_lock lock(m_critical);
    m_threadState = nullptr;
  }

  if (auto interpreter = std::move(m_interpreter))
  {
    interpreter->Run(
        [this]
        {
          // A cancelling thread may already own a state in this interpreter.
          while (m_raisingExit > 0)
          {
            XBMCAddon::Python::PyGILLock unlock;
            KODI::TIME::Sleep(1ms);
          }
          PyThreadState_SetAsyncExc(PyThreadState_Get()->thread_id, nullptr);

          if (m_context)
            m_context->ClearCallbacks(true);

          onDeinitialization();
          PyErr_Clear();
          WaitForThreads();
        });
  }
  m_context.reset();

  setState(InvokerStateExecutionDone);
  m_stoppedEvent.Set();
  m_python->OnExecutionEnded(this);
}

void CPythonInvoker::onExecutionFailed()
{
  setState(InvokerStateFailed);
  CLog::Log(LOGERROR, "CPythonInvoker({}, {}): abnormally terminating python thread", GetId(),
            m_sourceFile);
  onExecutionDone();
}

void CPythonInvoker::onInitialization()
{
  XBMC_TRACE;

  // get a possible initialization script
  const char* runscript = getInitializationScript();
  if (runscript != NULL && strlen(runscript) > 0)
  {
    // redirecting default output to debug console
    if (PyRun_SimpleString(runscript) == -1)
      CLog::Log(LOGFATAL, "CPythonInvoker({}, {}): initialize error", GetId(), m_sourceFile);
  }
}

void CPythonInvoker::onPythonModuleInitialization(void* moduleDict)
{
  if (moduleDict == NULL)
    return;

  PyObject* moduleDictionary = (PyObject*)moduleDict;

  // xbmc.Monitor uses it to receive this script's abort request, add-on or not
  PyDict_SetItemString(moduleDictionary, "__xbmcinvokerid__",
                       PyObjectPtr(PyLong_FromLong(GetId())).get());

  if (m_addon.get() == NULL)
    return;

  PyDict_SetItemString(moduleDictionary, "__xbmcaddonid__",
                       PyObjectPtr(PyUnicode_FromString(m_addon->ID().c_str())).get());

  ADDON::CAddonVersion version = m_addon->GetDependencyVersion("xbmc.python");
  PyDict_SetItemString(moduleDictionary, "__xbmcapiversion__",
                       PyObjectPtr(PyUnicode_FromString(version.asString().c_str())).get());

  CLog::Log(LOGDEBUG,
            "CPythonInvoker({}, {}): instantiating addon using automatically obtained id of \"{}\" "
            "dependent on version {} of the xbmc.python api",
            GetId(), m_sourceFile, m_addon->ID(), version.asString());
}

void CPythonInvoker::onDeinitialization()
{
  XBMC_TRACE;
}

void CPythonInvoker::onError(const std::string& exceptionType /* = "" */,
                             const std::string& exceptionValue /* = "" */,
                             const std::string& exceptionTraceback /* = "" */)
{
  CPyThreadState releaseGil;
  std::unique_lock gc(CServiceBroker::GetWinSystem()->GetGfxContext());

  CGUIDialogKaiToast* pDlgToast =
      CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogKaiToast>(
          WINDOW_DIALOG_KAI_TOAST);
  if (pDlgToast != NULL)
  {
    std::string message;
    if (m_addon && !m_addon->Name().empty())
      message = StringUtils::Format(
          CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(2102), m_addon->Name());
    else
      message = CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(2103);
    pDlgToast->QueueNotification(
        CGUIDialogKaiToast::Error, message,
        CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(2104));
  }
}

void CPythonInvoker::getAddonModuleDeps(const ADDON::AddonPtr& addon, std::set<std::string>& paths)
{
  for (const auto& it : addon->GetDependencies())
  {
    //Check if dependency is a module addon
    ADDON::AddonPtr dependency;
    if (CServiceBroker::GetAddonMgr().GetAddon(it.id, dependency, ADDON::AddonType::SCRIPT_MODULE,
                                               ADDON::OnlyEnabled::CHOICE_YES))
    {
      std::string path = CSpecialProtocol::TranslatePath(dependency->LibPath());
      if (!paths.contains(path))
      {
        // add it and its dependencies
        paths.insert(path);
        getAddonModuleDeps(dependency, paths);
      }
    }
  }
}

void CPythonInvoker::PyObjectDeleter::operator()(PyObject* p) const
{
  Py_DECREF(p);
}
