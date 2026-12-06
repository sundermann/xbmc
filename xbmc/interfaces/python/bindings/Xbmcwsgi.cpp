/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "BindingObjects.h"
#include "Bindings.h"
#include "interfaces/legacy/wsgi/WsgiErrorStream.h"
#include "interfaces/legacy/wsgi/WsgiInputStream.h"
#include "interfaces/legacy/wsgi/WsgiResponse.h"
#include "interfaces/legacy/wsgi/WsgiResponseBody.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcwsgi;
using namespace KODI::PYTHON;

PYBIND11_MODULE(xbmcwsgi, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);

  auto wsgiErrorStream = Class<WsgiErrorStream>(m, "WsgiErrorStream");
  wsgiErrorStream.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(wsgiErrorStream);
  wsgiErrorStream.def("flush", &WsgiErrorStream::flush, WITH_CONTEXT);
  wsgiErrorStream.def("write", &WsgiErrorStream::write, py::arg("str"), WITH_CONTEXT);
  wsgiErrorStream.def("writelines", &WsgiErrorStream::writelines, py::arg("seq"), WITH_CONTEXT);

  auto wsgiInputStreamIterator = Class<WsgiInputStreamIterator>(m, "WsgiInputStreamIterator");
  wsgiInputStreamIterator.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(wsgiInputStreamIterator);
  wsgiInputStreamIterator.def(
      "__iter__", [](WsgiInputStreamIterator& self) { return &self; },
      py::return_value_policy::reference_internal, WITH_CONTEXT);
  wsgiInputStreamIterator.def(
      "__next__",
      [](WsgiInputStreamIterator& self)
      {
        if (self.end())
          throw py::stop_iteration();
        std::string line = *self;
        ++self;
        return line;
      },
      WITH_CONTEXT);
  wsgiInputStreamIterator.def("read", &WsgiInputStreamIterator::read, py::arg("size") = 0,
                              WITH_CONTEXT);
  wsgiInputStreamIterator.def("readline", &WsgiInputStreamIterator::readline, py::arg("size") = 0,
                              WITH_CONTEXT);
  wsgiInputStreamIterator.def("readlines", &WsgiInputStreamIterator::readlines,
                              py::arg("sizehint") = 0, WITH_CONTEXT);

  auto wsgiInputStream = Class<WsgiInputStream, WsgiInputStreamIterator>(m, "WsgiInputStream");
  wsgiInputStream.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(wsgiInputStream);
  wsgiInputStream.def("__iter__", &WsgiInputStream::begin, py::return_value_policy::take_ownership,
                      WITH_CONTEXT);

  auto wsgiResponseBody = Class<WsgiResponseBody>(m, "WsgiResponseBody");
  wsgiResponseBody.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(wsgiResponseBody);
  wsgiResponseBody.def("__call__", &WsgiResponseBody::operator(), py::arg("data"), WITH_CONTEXT);

  auto wsgiResponse = Class<WsgiResponse>(m, "WsgiResponse");
  wsgiResponse.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(wsgiResponse);
  wsgiResponse.def(
      "__call__",
      [](WsgiResponse& self, const String& status, const std::vector<WsgiHttpHeader>& headers,
         py::handle excInfo)
      { return self(status, headers, excInfo.is_none() ? nullptr : excInfo.ptr()); },
      py::return_value_policy::reference_internal, py::arg("status"), py::arg("response_headers"),
      py::arg("exc_info") = py::none(), WITH_CONTEXT);
  FinishModule(m);
}

namespace KODI::PYTHON
{
PyObject* WrapWsgiResponse(WsgiResponse* value)
{
  py::module_::import("xbmcwsgi");
  return py::cast(value, py::return_value_policy::reference).release().ptr();
}

PyObject* WrapWsgiInputStream(WsgiInputStream* value)
{
  py::module_::import("xbmcwsgi");
  return py::cast(value, py::return_value_policy::take_ownership).release().ptr();
}

PyObject* WrapWsgiErrorStream(WsgiErrorStream* value)
{
  py::module_::import("xbmcwsgi");
  return py::cast(value, py::return_value_policy::take_ownership).release().ptr();
}

} // namespace KODI::PYTHON
