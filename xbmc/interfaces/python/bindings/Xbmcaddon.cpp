/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Bindings.h"
#include "interfaces/legacy/Addon.h"
#include "interfaces/legacy/Settings.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcaddon;
using namespace KODI::PYTHON;

PYBIND11_MODULE(xbmcaddon, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);

  auto addon = Class<Addon>(m, "Addon");
  addon.def(py::init<const char*>(), py::arg("id") = py::none(), WITH_CONTEXT);
  ConstructInNew(addon);
  addon.def("getLocalizedString", &Addon::getLocalizedString, py::arg("id"), WITH_CONTEXT);
  addon.def("getSettings", &Addon::getSettings, py::return_value_policy::take_ownership,
            WITH_CONTEXT);
  addon.def("getSetting", &Addon::getSetting, py::arg("id"), WITH_CONTEXT);
  addon.def("getSettingBool", &Addon::getSettingBool, py::arg("id"), WITH_CONTEXT);
  addon.def("getSettingInt", &Addon::getSettingInt, py::arg("id"), WITH_CONTEXT);
  addon.def("getSettingNumber", &Addon::getSettingNumber, py::arg("id"), WITH_CONTEXT);
  addon.def("getSettingString", &Addon::getSettingString, py::arg("id"), WITH_CONTEXT);
  addon.def("setSetting", &Addon::setSetting, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  addon.def("setSettingBool", &Addon::setSettingBool, py::arg("id"), py::arg("value"),
            WITH_CONTEXT);
  addon.def("setSettingInt", &Addon::setSettingInt, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  addon.def("setSettingNumber", &Addon::setSettingNumber, py::arg("id"), py::arg("value"),
            WITH_CONTEXT);
  addon.def("setSettingString", &Addon::setSettingString, py::arg("id"), py::arg("value"),
            WITH_CONTEXT);
  addon.def("openSettings", &Addon::openSettings, WITH_CONTEXT);
  addon.def("getAddonInfo", &Addon::getAddonInfo, py::arg("id"), WITH_CONTEXT);

  auto settings = Class<Settings>(m, "Settings");
  settings.def("getBool", &Settings::getBool, py::arg("id"), WITH_CONTEXT);
  settings.def("getInt", &Settings::getInt, py::arg("id"), WITH_CONTEXT);
  settings.def("getNumber", &Settings::getNumber, py::arg("id"), WITH_CONTEXT);
  settings.def("getString", &Settings::getString, py::arg("id"), WITH_CONTEXT);
  settings.def("getBoolList", &Settings::getBoolList, py::arg("id"), WITH_CONTEXT);
  settings.def("getIntList", &Settings::getIntList, py::arg("id"), WITH_CONTEXT);
  settings.def("getNumberList", &Settings::getNumberList, py::arg("id"), WITH_CONTEXT);
  settings.def("getStringList", &Settings::getStringList, py::arg("id"), WITH_CONTEXT);
  settings.def("setBool", &Settings::setBool, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  settings.def("setInt", &Settings::setInt, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  settings.def("setNumber", &Settings::setNumber, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  settings.def("setString", &Settings::setString, py::arg("id"), py::arg("value"), WITH_CONTEXT);
  settings.def("setBoolList", &Settings::setBoolList, py::arg("id"), py::arg("values"),
               WITH_CONTEXT);
  settings.def("setIntList", &Settings::setIntList, py::arg("id"), py::arg("values"), WITH_CONTEXT);
  settings.def("setNumberList", &Settings::setNumberList, py::arg("id"), py::arg("values"),
               WITH_CONTEXT);
  settings.def("setStringList", &Settings::setStringList, py::arg("id"), py::arg("values"),
               WITH_CONTEXT);
  FinishModule(m);
}
