/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "commons/Buffer.h"
#include "interfaces/legacy/Alternative.h"
#include "interfaces/legacy/Dictionary.h"
#include "interfaces/legacy/Tuple.h"

#include <type_traits>
#include <vector>

#include <pybind11/cast.h>
#include <pybind11/stl.h>

namespace pybind11::detail
{
template<typename T>
struct type_caster<std::vector<T>> : list_caster<std::vector<T>, T>
{
  using Base = list_caster<std::vector<T>, T>;

  bool load(handle src, bool convert)
  {
    if constexpr (!std::is_pointer_v<T>)
    {
      if (PyList_CheckExact(src.ptr()) || PyTuple_CheckExact(src.ptr()))
        return Base::load(src, convert);
    }
    if (!isinstance<sequence>(src) && (!convert || !isinstance<iterable>(src)))
      return false;

    const tuple items{reinterpret_borrow<iterable>(src)};
    // The temporary sequence created from a generator may own the objects behind these pointers.
    if constexpr (std::is_pointer_v<T>)
      loader_life_support::add_patient(items);
    return Base::load(items, convert);
  }
};

template<>
struct type_caster<std::string> : string_caster<std::string>
{
  bool load(handle src, bool convert)
  {
    if (src.is_none())
    {
      value.clear();
      return true;
    }

    if (src && PyBytes_Check(src.ptr()))
    {
      const auto text = reinterpret_steal<object>(
          PyUnicode_DecodeUTF8(PyBytes_AS_STRING(src.ptr()), PyBytes_GET_SIZE(src.ptr()), nullptr));
      if (!text)
      {
        PyErr_Clear();
        return false;
      }
      return string_caster::load(text, convert);
    }
    return src && PyUnicode_Check(src.ptr()) && string_caster::load(src, convert);
  }

  static handle cast(const std::string& value, return_value_policy, handle)
  {
    return PyUnicode_DecodeUTF8(value.data(), value.size(), "surrogateescape");
  }
};

template<>
struct type_caster<XbmcCommons::Buffer>
{
  PYBIND11_TYPE_CASTER(XbmcCommons::Buffer, const_name("bytearray"));

  bool load(handle src, bool)
  {
    if (!src)
      return false;
    const char* data = nullptr;
    Py_ssize_t size = 0;
    if (PyUnicode_Check(src.ptr()))
      data = PyUnicode_AsUTF8AndSize(src.ptr(), &size);
    else if (PyBytes_Check(src.ptr()))
    {
      data = PyBytes_AS_STRING(src.ptr());
      size = PyBytes_GET_SIZE(src.ptr());
    }
    else if (PyByteArray_Check(src.ptr()))
    {
      data = PyByteArray_AS_STRING(src.ptr());
      size = PyByteArray_GET_SIZE(src.ptr());
    }
    if (!data)
      return false;
    value.allocate(size);
    value.put(data, size);
    value.flip();
    return true;
  }

  static handle cast(XbmcCommons::Buffer&& buffer, return_value_policy, handle)
  {
    return PyByteArray_FromStringAndSize(reinterpret_cast<const char*>(buffer.curPosition()),
                                         buffer.remaining());
  }
};

template<typename T>
struct type_caster<XBMCAddon::Dictionary<T>>
{
  using Dictionary = XBMCAddon::Dictionary<T>;
  using Map = std::map<std::string, T, std::less<>>;
  PYBIND11_TYPE_CASTER(Dictionary, const_name("dict"));

  bool load(handle src, bool convert)
  {
    if (!src || !PyDict_Check(src.ptr()))
      return false;
    for (const auto& [key, element] : reinterpret_borrow<dict>(src))
    {
      make_caster<std::string> keyCaster;
      if (!keyCaster.load(key, convert))
        return false;
      const object input = (PyLong_Check(element.ptr()) || PyFloat_Check(element.ptr()))
                               ? static_cast<object>(str(element))
                               : reinterpret_borrow<object>(element);
      make_caster<T> valueCaster;
      if (!valueCaster.load(input, convert))
        return false;
      value.emplace(cast_op<std::string&&>(std::move(keyCaster)),
                    cast_op<T&&>(std::move(valueCaster)));
    }
    return true;
  }

  static handle cast(const Dictionary& dictionary, return_value_policy policy, handle parent)
  {
    return make_caster<Map>::cast(static_cast<const Map&>(dictionary), policy, parent);
  }
};

template<typename A, typename B, typename C>
struct type_caster<XBMCAddon::Tuple<A, B, C>>
{
  using Tuple = XBMCAddon::Tuple<A, B, C>;
  static constexpr bool HAS_THIRD = !std::is_same_v<C, XBMCAddon::tuple_null_type>;
  PYBIND11_TYPE_CASTER(Tuple, const_name("tuple"));

  template<typename T>
  static bool LoadPart(handle src, Py_ssize_t index, bool convert, T& result)
  {
    auto item = reinterpret_steal<object>(PySequence_GetItem(src.ptr(), index));
    make_caster<T> caster;
    if (!item || !caster.load(item, convert))
      return false;
    if constexpr (std::is_pointer_v<T>)
      loader_life_support::add_patient(item);
    result = cast_op<T&&>(std::move(caster));
    return true;
  }

  bool load(handle src, bool convert)
  {
    if (!src || !PySequence_Check(src.ptr()))
      return false;
    const Py_ssize_t count = PySequence_Size(src.ptr());
    if (count < (HAS_THIRD ? 2 : 0))
      return false;
    if (count > 0 && !LoadPart(src, 0, convert, value.first()))
      return false;
    if (count > 1 && !LoadPart(src, 1, convert, value.second()))
      return false;
    if constexpr (HAS_THIRD)
    {
      if (count > 2 && !LoadPart(src, 2, convert, value.third()))
        return false;
    }
    return true;
  }

  static handle cast(const Tuple& value, return_value_policy policy, handle parent)
  {
    const int count = value.GetNumValuesSet();
    tuple result(count);
    if (count > 0)
      result[0] = pybind11::cast(value.first(), policy, parent);
    if (count > 1)
      result[1] = pybind11::cast(value.second(), policy, parent);
    if constexpr (HAS_THIRD)
    {
      if (count > 2)
        result[2] = pybind11::cast(value.third(), policy, parent);
    }
    return result.release();
  }
};

template<typename A, typename B>
struct type_caster<XBMCAddon::Alternative<A, B>>
{
  using Alternative = XBMCAddon::Alternative<A, B>;
  PYBIND11_TYPE_CASTER(Alternative, const_name("object"));

  bool load(handle src, bool convert)
  {
    make_caster<A> first;
    if (first.load(src, convert))
    {
      value.former() = cast_op<A&&>(std::move(first));
      return true;
    }
    make_caster<B> second;
    if (second.load(src, convert))
    {
      if constexpr (std::is_pointer_v<B>)
        loader_life_support::add_patient(src);
      value.later() = cast_op<B&&>(std::move(second));
      return true;
    }
    return false;
  }

  static handle cast(const Alternative& value, return_value_policy policy, handle parent)
  {
    if (value.which() == XBMCAddon::first)
      return make_caster<A>::cast(value.former(), policy, parent);
    if (value.which() == XBMCAddon::second)
      return make_caster<B>::cast(value.later(), policy, parent);
    return none().release();
  }
};
} // namespace pybind11::detail
