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
  XBMCAddon::SetInterpreterContextGuard guard{
      XBMCAddon::InterpreterContext::GetIfExists(PyThreadState_Get()->interp).get()};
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
      value->Acquire();
      m_value = std::shared_ptr<T>(value, &Release);
      XBMCAddon::InterpreterContext::GetIfExists(PyThreadState_Get()->interp)
          ->RegisterAddonClassInstance(value);
    }
  }

  T* get() const { return m_value.get(); }

private:
  static void Release(T* value)
  {
    if (!value)
      return;
    XBMCAddon::InterpreterContext::GetIfExists(PyThreadState_Get()->interp)
        ->UnregisterAddonClassInstance(value);
    if constexpr (std::is_base_of_v<XBMCAddon::xbmcgui::Window, T>)
      value->dispose();
    value->Release();
  }

  std::shared_ptr<T> m_value;
};
} // namespace KODI::PYTHON

PYBIND11_DECLARE_HOLDER_TYPE(T, KODI::PYTHON::BindingRef<T>);

namespace KODI::PYTHON
{
inline int SetClassAttribute(PyObject* cls, PyObject* name, PyObject* value)
{
  // Only the wrapped class has the marker in its own dictionary. Subclasses can set attributes.
  const auto dict =
      py::reinterpret_steal<py::dict>(PyType_GetDict(reinterpret_cast<PyTypeObject*>(cls)));
  if (PyDict_GetItemString(dict.ptr(), "_kodi_bound"))
  {
    PyErr_Format(PyExc_AttributeError, "Cannot set attribute %R on %R", name, cls);
    return -1;
  }
  return py::detail::pybind11_meta_setattro(cls, name, value);
}

// pybind11 delegates to type's slots, which omit the reference to the heap metaclass.
inline int TraverseClass(PyObject* cls, visitproc visit, void* arg)
{
  Py_VISIT(Py_TYPE(cls));
  return PyType_Type.tp_traverse(cls, visit, arg);
}

// pybind11 stores keep_alive references outside the instance dictionary. A ListItem
// can cache an info tag that keeps the item alive, so the GC must see both references.
inline int TraverseInstance(PyObject* self, visitproc visit, void* arg)
{
  if (reinterpret_cast<py::detail::instance*>(self)->has_patients)
  {
    const auto& patients = py::detail::get_internals().patients;
    if (const auto it = patients.find(self); it != patients.end())
    {
      for (auto* patient : it->second)
        Py_VISIT(patient);
    }
  }
  return py::detail::pybind11_traverse(self, visit, arg);
}

inline void DeallocateClass(PyObject* cls)
{
  PyTypeObject* meta = Py_TYPE(cls);
  py::detail::pybind11_meta_dealloc(cls);
  Py_DECREF(meta);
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
    auto& internals = py::detail::get_internals();
    internals.default_metaclass->tp_traverse = TraverseClass;
    internals.default_metaclass->tp_dealloc = DeallocateClass;
    auto* base = reinterpret_cast<PyObject*>(internals.default_metaclass);
    auto meta = py::reinterpret_steal<py::object>(PyType_FromSpecWithBases(&spec, base));
    if (!meta)
      throw py::error_already_set();

    // pybind11 3.1 keeps the creation references to its heap types in raw pointers.
    // Let the interpreter release those references before its final garbage collection.
    py::tuple types(4);
    PyTuple_SET_ITEM(types.ptr(), 0, internals.instance_base);
    PyTuple_SET_ITEM(types.ptr(), 1, internals.static_property_type);
    PyTuple_SET_ITEM(types.ptr(), 2, base);
    PyTuple_SET_ITEM(types.ptr(), 3, py::detail::get_function_record_PyTypeObject());
    state["kodi.bindings.types"] = types;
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
          scope,
          name,
          py::dynamic_attr(),
          py::metaclass(KodiMetaclass()),
          // PyType_Ready needs an explicit slot to give super().__new__ a wrapper for this class.
          py::custom_type_setup(
              [](PyHeapTypeObject* type)
              {
                type->ht_type.tp_new = type->ht_type.tp_base->tp_new;
                type->ht_type.tp_traverse = TraverseInstance;
              }))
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
    // Add-ons can override callbacks per instance.
    const py::object instance = py::cast(self, py::return_value_policy::reference);
    const py::function method = py::getattr(instance, name);
    if (PyMethod_Check(method.ptr()) && PyMethod_GET_SELF(method.ptr()) == instance.ptr())
    {
      const py::function base = py::getattr(py::type::of<Class>(), name);
      if (PyMethod_GET_FUNCTION(method.ptr()) == base.cpp_function().ptr())
        return false;
    }

    method(CallbackArgument(std::forward<Args>(args))...);
    return true;
  }
  catch (py::error_already_set& e)
  {
    e.restore();
    throw PythonBindings::PythonToCppException();
  }
}
} // namespace KODI::PYTHON
