set(SOURCES IPythonInvoker.cpp
            PythonScriptWorker.cpp
            RunningScriptObserver.cpp
            ScriptInvocationManager.cpp
            ScriptRunner.cpp)

set(HEADERS IPythonInvoker.h
            PythonScriptWorker.h
            RunningScriptsHandler.h
            RunningScriptObserver.h
            ScriptInvocationManager.h
            ScriptRunner.h)

core_add_library(generic_interface)
