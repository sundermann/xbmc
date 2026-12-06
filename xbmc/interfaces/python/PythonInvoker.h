/*
 *  Copyright (C) 2013-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/generic/IPythonInvoker.h"
#include "interfaces/legacy/Addon.h"
#include "interfaces/python/InterpreterContext.h"
#include "threads/CriticalSection.h"
#include "threads/Event.h"

#include <atomic>
#include <map>
#include <string>
#include <vector>

typedef struct _object PyObject;
using PyThreadState = struct _ts;

class XBPython;
namespace KODI::PYTHON
{
class Interpreter;
}

class CPythonInvoker : public IPythonInvoker
{
public:
  explicit CPythonInvoker(XBPython* python);
  ~CPythonInvoker() override;

  bool Execute(const std::string& script,
               const std::vector<std::string>& arguments = std::vector<std::string>()) override;

  bool RequestStop() override;
  bool Interrupt() override;
  bool IsStopping() const override { return m_stop || IPythonInvoker::IsStopping(); }

protected:
  // implementation of IPythonInvoker
  bool execute(const std::string& script, const std::vector<std::string>& arguments) override;
  virtual void executeScript(FILE* fp, const std::string& script, PyObject* moduleDict);
  bool stop(bool abort) override;
  void onExecutionDone() override;
  void onExecutionFailed() override;

  // custom virtual methods
  virtual const char* getInitializationScript() const = 0;
  virtual void onInitialization();
  // actually a PyObject* but don't wanna draw Python.h include into the header
  virtual void onPythonModuleInitialization(void* moduleDict);
  virtual void onDeinitialization();

  virtual void onSuccess() {}
  virtual void onAbort() {}
  virtual void onError(const std::string& exceptionType = "",
                       const std::string& exceptionValue = "",
                       const std::string& exceptionTraceback = "");

  std::string m_sourceFile;
  CCriticalSection m_critical;

private:
  void getAddonModuleDeps(const ADDON::AddonPtr& addon, std::set<std::string>& paths);
  bool execute(const std::string& script, std::vector<std::wstring>& arguments);
  InvokerState ExecuteActive(const std::string& script,
                             std::vector<std::wstring>& arguments,
                             bool newInterpreter);
  void WaitForThreads();
  FILE* PyFile_AsFileWithMode(PyObject* py_file, const char* mode);

  XBPython* const m_python;
  std::unique_ptr<KODI::PYTHON::Interpreter> m_interpreter;
  PyThreadState* m_threadState{nullptr};
  std::atomic<bool> m_stop{false};
  std::atomic<int> m_raisingExit{0}; // Interrupt() thread states in this interpreter
  CEvent m_stoppedEvent;

  XBMCAddon::AddonClass::Ref<XBMCAddon::InterpreterContext> m_context;

private:
  struct PyObjectDeleter
  {
    void operator()(PyObject* p) const;
  };

public:
  typedef std::unique_ptr<PyObject, PyObjectDeleter> PyObjectPtr;
};
