/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Bindings.h"
#include "interfaces/legacy/File.h"
#include "interfaces/legacy/ModuleXbmcvfs.h"
#include "interfaces/legacy/Stat.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcvfs;
using namespace KODI::PYTHON;

PYBIND11_MODULE(xbmcvfs, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);

  m.def("copy", &copy, py::arg("strSource"), py::arg("strDestination"), WITH_CONTEXT);
  m.def("delete", &deleteFile, py::arg("file"), WITH_CONTEXT);
  m.def("rename", &xbmcvfs::rename, py::arg("file"), py::arg("newFile"), WITH_CONTEXT);
  m.def("exists", &exists, py::arg("path"), WITH_CONTEXT);
  m.def("makeLegalFilename", &makeLegalFilename, py::arg("filename"), WITH_CONTEXT);
  m.def("translatePath", &translatePath, py::arg("path"), WITH_CONTEXT);
  m.def("validatePath", &validatePath, py::arg("path"), WITH_CONTEXT);
  m.def("mkdir", &xbmcvfs::mkdir, py::arg("path"), WITH_CONTEXT);
  m.def("mkdirs", &mkdirs, py::arg("path"), WITH_CONTEXT);
  m.def("rmdir", &xbmcvfs::rmdir, py::arg("path"), py::arg("force") = false, WITH_CONTEXT);
  m.def("listdir", &listdir, py::arg("path"), WITH_CONTEXT);

  auto file = Class<File>(m, "File");
  file.def(py::init<const String&, const char*>(), py::arg("filepath"),
           py::arg("mode") = py::none(), WITH_CONTEXT);
  ConstructInNew(file);
  file.def(
      "__exit__", [](File& self, py::handle, py::handle, py::handle) { self.close(); },
      py::arg("exc_type") = py::none(), py::arg("exc_value") = py::none(),
      py::arg("traceback") = py::none(), WITH_CONTEXT);
  file.def("__enter__", &File::__enter__, py::return_value_policy::reference_internal,
           WITH_CONTEXT);
  file.def(
      "read",
      [](File& self, unsigned long bytes)
      {
        const auto text = self.read(bytes);
        auto result =
            py::reinterpret_steal<py::str>(PyUnicode_DecodeUTF8(text.data(), text.size(), nullptr));
        if (!result)
          throw py::error_already_set();
        return result;
      },
      py::arg("numBytes") = 0, WITH_CONTEXT);
  file.def("readBytes", &File::readBytes, py::arg("numBytes") = 0, WITH_CONTEXT);
  file.def("write", &File::write, py::arg("buffer"), WITH_CONTEXT);
  file.def("size", &File::size, WITH_CONTEXT);
  file.def("seek", &File::seek, py::arg("seekBytes"), py::arg("iWhence") = SEEK_SET, WITH_CONTEXT);
  file.def("tell", &File::tell, WITH_CONTEXT);
  file.def("close", &File::close, WITH_CONTEXT);

  auto stat = Class<Stat>(m, "Stat");
  stat.def(py::init<const String&>(), py::arg("path"), WITH_CONTEXT);
  ConstructInNew(stat);
  stat.def("st_mode", &Stat::st_mode, WITH_CONTEXT);
  stat.def("st_ino", &Stat::st_ino, WITH_CONTEXT);
  stat.def("st_dev", &Stat::st_dev, WITH_CONTEXT);
  stat.def("st_nlink", &Stat::st_nlink, WITH_CONTEXT);
  stat.def("st_uid", &Stat::st_uid, WITH_CONTEXT);
  stat.def("st_gid", &Stat::st_gid, WITH_CONTEXT);
  stat.def("st_size", &Stat::st_size, WITH_CONTEXT);
  stat.def("st_atime", &Stat::atime, WITH_CONTEXT);
  stat.def("st_mtime", &Stat::mtime, WITH_CONTEXT);
  stat.def("st_ctime", &Stat::ctime, WITH_CONTEXT);
  FinishModule(m);
}
