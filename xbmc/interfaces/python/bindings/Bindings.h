/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "CompileInfo.h"
#include "Conversions.h"
#include "commons/Exception.h"
#include "interfaces/legacy/AddonClass.h"
#include "interfaces/legacy/Exception.h"
#include "interfaces/legacy/Window.h"
#include "interfaces/python/InterpreterContext.h"
#include "interfaces/python/PythonToCppException.h"
#include "utils/log.h"

#include <memory>
#include <vector>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#ifdef Py_GIL_DISABLED
#error Kodi requires a GIL-enabled CPython build
#endif

namespace KODI::PYTHON
{
namespace py = pybind11;

struct BindingCall
{
  XBMCAddon::SetInterpreterContextGuard guard{XBMCAddon::InterpreterContext::Get().get()};
};

inline constexpr py::call_guard<BindingCall> WITH_CONTEXT;

template<typename T>
class BindingRef
{
public:
  explicit BindingRef(T* value)
  {
    if (value)
    {
      const auto context = XBMCAddon::InterpreterContext::Get();
      value->Acquire();
      m_value = std::shared_ptr<T>(value,
                                   [context](T* object)
                                   {
                                     context->UnregisterAddonClassInstance(object);
                                     if constexpr (std::is_base_of_v<XBMCAddon::xbmcgui::Window, T>)
                                       object->dispose();
                                     object->Release();
                                   });
      context->RegisterAddonClassInstance(value);
    }
  }

  T* get() const { return m_value.get(); }

private:
  std::shared_ptr<T> m_value;
};
} // namespace KODI::PYTHON

PYBIND11_DECLARE_HOLDER_TYPE(T, KODI::PYTHON::BindingRef<T>);

namespace KODI::PYTHON
{
inline int SetClassAttribute(PyObject* cls, PyObject* name, PyObject* value)
{
  // Only the wrapped class has the marker in its own dictionary. Subclasses can set attributes.
  if (PyDict_GetItemString(PyType_GetDict(reinterpret_cast<PyTypeObject*>(cls)), "_kodi_bound"))
  {
    PyErr_Format(PyExc_AttributeError, "Cannot set attribute %R on %R", name, cls);
    return -1;
  }
  return py::detail::pybind11_meta_setattro(cls, name, value);
}

inline py::object KodiMetaclass()
{
  constexpr auto key = "kodi.bindings.metaclass";
  auto state =
      py::reinterpret_borrow<py::dict>(PyInterpreterState_GetDict(PyInterpreterState_Get()));
  if (!state.contains(key))
  {
    PyType_Slot slots[] = {{Py_tp_setattro, reinterpret_cast<void*>(SetClassAttribute)},
                           {0, nullptr}};
    PyType_Spec spec{"xbmc.KodiType", 0, 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE, slots};
    auto* base = reinterpret_cast<PyObject*>(py::detail::get_internals().default_metaclass);
    auto meta = py::reinterpret_steal<py::object>(PyType_FromSpecWithBases(&spec, base));
    if (!meta)
      throw py::error_already_set();
    state[key] = meta;
  }
  return state[key];
}

inline void FinishModule(py::module_& module)
{
  const py::object meta = KodiMetaclass();
  for (auto [name, value] : py::dict(module.attr("__dict__")))
  {
    if (py::type::of(value).is(meta))
      value.attr("_kodi_bound") = true;
  }
}

template<typename T, typename... Options>
struct Class : py::class_<T, BindingRef<T>, Options...>
{
  Class(py::handle scope, const char* name)
    : py::class_<T, BindingRef<T>, Options...>(
          scope, name, py::dynamic_attr(), py::metaclass(KodiMetaclass()))
  {
  }
};

inline void InitializeModule(py::module_& module)
{
  module.attr("__author__") = "Team Kodi <http://kodi.tv>";
  module.attr("__date__") = CCompileInfo::GetBuildDate();
  module.attr("__version__") = KODI_PYTHON_API_VERSION;
  module.attr("__credits__") = "Team Kodi";
  module.attr("__platform__") = "ALL";

  py::register_local_exception_translator(
      [](std::exception_ptr error)
      {
        try
        {
          std::rethrow_exception(error);
        }
        catch (const XBMCAddon::WrongTypeException& e)
        {
          PyErr_SetString(PyExc_TypeError, e.GetExMessage());
        }
        catch (const XbmcCommons::Exception& e)
        {
          PyErr_SetString(PyExc_RuntimeError, e.GetExMessage());
        }
      });
}

inline bool InitInstance(py::handle constructor,
                         py::handle instance,
                         PyObject* args,
                         PyObject* kwargs)
{
  const Py_ssize_t count = args ? PyTuple_GET_SIZE(args) : 0;
  std::vector<PyObject*> arguments(count + 1, instance.ptr());
  for (Py_ssize_t i = 0; i < count; ++i)
    arguments[i + 1] = PyTuple_GET_ITEM(args, i);
  return static_cast<bool>(py::reinterpret_steal<py::object>(
      PyObject_VectorcallDict(constructor.ptr(), arguments.data(), arguments.size(), kwargs)));
}

template<typename T>
PyObject* Construct(PyTypeObject* subtype, PyObject* args, PyObject* kwargs)
{
  try
  {
    const py::type base = py::type::of<T>();
    const py::object constructor = base.attr("_kodi_construct");
    const bool customInit =
        reinterpret_cast<PyObject*>(subtype) != base.ptr() &&
        !py::getattr(py::handle(reinterpret_cast<PyObject*>(subtype)), "__init__")
             .is(py::getattr(base, "__init__"));
    auto instance =
        py::reinterpret_steal<py::object>(py::detail::pybind11_object_new(subtype, args, kwargs));
    if (!instance)
      return nullptr;

    if (InitInstance(constructor, instance, args, kwargs))
      return instance.release().ptr();
    if (!customInit || !PyErr_ExceptionMatches(PyExc_TypeError))
      return nullptr;

    if (kwargs)
    {
      PyErr_Clear();
      if (InitInstance(constructor, instance, args, nullptr))
        return instance.release().ptr();
      if (!PyErr_ExceptionMatches(PyExc_TypeError))
        return nullptr;
    }
    PyErr_Clear();
    return InitInstance(constructor, instance, nullptr, nullptr) ? instance.release().ptr()
                                                                 : nullptr;
  }
  catch (py::error_already_set& e)
  {
    e.restore();
  }
  catch (const std::bad_alloc&)
  {
    PyErr_NoMemory();
  }
  return nullptr;
}

template<typename T, typename... Options>
void ConstructInNew(py::class_<T, Options...>& cls)
{
  // Add-ons can override __init__ without calling the base constructor.
  cls.attr("_kodi_construct") = cls.attr("__init__");
  cls.attr("__init__") =
      py::cpp_function([](py::object, py::args, py::kwargs) {}, py::is_method(cls));
  auto* type = reinterpret_cast<PyTypeObject*>(cls.ptr());
  type->tp_new = Construct<T>;
  PyType_Modified(type);
}

template<typename T>
decltype(auto) CallbackArgument(T&& value)
{
  using Target = std::remove_pointer_t<std::remove_reference_t<T>>;
  if constexpr (std::is_base_of_v<XBMCAddon::AddonClass, Target>)
    return py::cast(value, py::return_value_policy::take_ownership);
  else
    return std::forward<T>(value);
}

template<typename Class, typename... Args>
bool CallOverride(const Class* self, const char* name, Args&&... args)
{
  try
  {
    if (const py::function callback = py::get_override(self, name))
    {
      callback(CallbackArgument(std::forward<Args>(args))...);
      return true;
    }
  }
  catch (py::error_already_set& e)
  {
    e.restore();
    throw PythonBindings::PythonToCppException();
  }
  return false;
}
} // namespace KODI::PYTHON
