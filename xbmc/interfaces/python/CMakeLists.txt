set(SOURCES AddonPythonInvoker.cpp
            CallbackHandler.cpp
            ContextItemAddonInvoker.cpp
            InterpreterContext.cpp
            PythonInvoker.cpp
            PythonToCppException.cpp
            XBPython.cpp
            PyContext.cpp)

set(HEADERS AddonPythonInvoker.h
            CallbackHandler.h
            ContextItemAddonInvoker.h
            InterpreterContext.h
            PyContext.h
            PythonInvoker.h
            PythonToCppException.h
            pythreadstate.h
            XBPython.h)

core_add_library(python_interface)
