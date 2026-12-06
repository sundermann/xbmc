/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Bindings.h"
#include "interfaces/legacy/ListItem.h"
#include "interfaces/legacy/ModuleXbmcplugin.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcplugin;
using namespace KODI::PYTHON;

PYBIND11_MODULE(xbmcplugin, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);
  py::module_::import("xbmcgui");

  m.def("addDirectoryItem", &addDirectoryItem, py::arg("handle"), py::arg("url"),
        py::arg("listitem"), py::arg("isFolder") = false, py::arg("totalItems") = 0, WITH_CONTEXT);
  m.def("addDirectoryItems", &addDirectoryItems, py::arg("handle"), py::arg("items"),
        py::arg("totalItems") = 0, WITH_CONTEXT);
  m.def("endOfDirectory", &endOfDirectory, py::arg("handle"), py::arg("succeeded") = true,
        py::arg("updateListing") = false, py::arg("cacheToDisc") = true, WITH_CONTEXT);
  m.def("setResolvedUrl", &setResolvedUrl, py::arg("handle"), py::arg("succeeded"),
        py::arg("listitem"), WITH_CONTEXT);
  m.def("addSortMethod", &addSortMethod, py::arg("handle"), py::arg("sortMethod"),
        py::arg("labelMask") = XBMCAddon::emptyString,
        py::arg("label2Mask") = XBMCAddon::emptyString, WITH_CONTEXT);
  m.def("getSetting", &getSetting, py::arg("handle"), py::arg("id"), WITH_CONTEXT);
  m.def("setSetting", &setSetting, py::arg("handle"), py::arg("id"), py::arg("value"),
        WITH_CONTEXT);
  m.def("setContent", &setContent, py::arg("handle"), py::arg("content"), WITH_CONTEXT);
  m.def("setPluginCategory", &setPluginCategory, py::arg("handle"), py::arg("category"),
        WITH_CONTEXT);
  m.def("setPluginFanart", &setPluginFanart, py::arg("handle"), py::arg("image") = py::none(),
        py::arg("color1") = py::none(), py::arg("color2") = py::none(),
        py::arg("color3") = py::none(), WITH_CONTEXT);
  m.def("setProperty", &setProperty, py::arg("handle"), py::arg("key"), py::arg("value"),
        WITH_CONTEXT);
  m.attr("SORT_METHOD_NONE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::NONE)));
  m.attr("SORT_METHOD_LABEL") = py::cast(static_cast<int>(static_cast<int>(SortMethod::LABEL)));
  m.attr("SORT_METHOD_LABEL_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::LABEL_IGNORE_THE)));
  m.attr("SORT_METHOD_DATE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::DATE)));
  m.attr("SORT_METHOD_SIZE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::SIZE)));
  m.attr("SORT_METHOD_FILE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::FILE)));
  m.attr("SORT_METHOD_DRIVE_TYPE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::DRIVE_TYPE)));
  m.attr("SORT_METHOD_TRACKNUM") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::TRACKNUM)));
  m.attr("SORT_METHOD_DURATION") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::DURATION)));
  m.attr("SORT_METHOD_TITLE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::TITLE)));
  m.attr("SORT_METHOD_TITLE_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::TITLE_IGNORE_THE)));
  m.attr("SORT_METHOD_ARTIST") = py::cast(static_cast<int>(static_cast<int>(SortMethod::ARTIST)));
  m.attr("SORT_METHOD_ARTIST_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::ARTIST_IGNORE_THE)));
  m.attr("SORT_METHOD_ALBUM") = py::cast(static_cast<int>(static_cast<int>(SortMethod::ALBUM)));
  m.attr("SORT_METHOD_ALBUM_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::ALBUM_IGNORE_THE)));
  m.attr("SORT_METHOD_GENRE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::GENRE)));
  m.attr("SORT_METHOD_VIDEO_YEAR") = py::cast(static_cast<int>(static_cast<int>(SortMethod::YEAR)));
  m.attr("SORT_METHOD_VIDEO_RATING") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_RATING)));
  m.attr("SORT_METHOD_PROGRAM_COUNT") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::PROGRAM_COUNT)));
  m.attr("SORT_METHOD_PLAYLIST_ORDER") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::PLAYLIST_ORDER)));
  m.attr("SORT_METHOD_EPISODE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::EPISODE)));
  m.attr("SORT_METHOD_VIDEO_TITLE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_TITLE)));
  m.attr("SORT_METHOD_VIDEO_SORT_TITLE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_SORT_TITLE)));
  m.attr("SORT_METHOD_VIDEO_SORT_TITLE_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_SORT_TITLE_IGNORE_THE)));
  m.attr("SORT_METHOD_VIDEO_ORIGINAL_TITLE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_ORIGINAL_TITLE)));
  m.attr("SORT_METHOD_VIDEO_ORIGINAL_TITLE_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_ORIGINAL_TITLE_IGNORE_THE)));
  m.attr("SORT_METHOD_PRODUCTIONCODE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::PRODUCTIONCODE)));
  m.attr("SORT_METHOD_SONG_RATING") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::SONG_RATING)));
  m.attr("SORT_METHOD_MPAA_RATING") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::MPAA_RATING)));
  m.attr("SORT_METHOD_VIDEO_RUNTIME") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_RUNTIME)));
  m.attr("SORT_METHOD_STUDIO") = py::cast(static_cast<int>(static_cast<int>(SortMethod::STUDIO)));
  m.attr("SORT_METHOD_STUDIO_IGNORE_THE") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::STUDIO_IGNORE_THE)));
  m.attr("SORT_METHOD_UNSORTED") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::UNSORTED)));
  m.attr("SORT_METHOD_BITRATE") = py::cast(static_cast<int>(static_cast<int>(SortMethod::BITRATE)));
  m.attr("SORT_METHOD_LISTENERS") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::LISTENERS)));
  m.attr("SORT_METHOD_COUNTRY") = py::cast(static_cast<int>(static_cast<int>(SortMethod::COUNTRY)));
  m.attr("SORT_METHOD_DATEADDED") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::DATEADDED)));
  m.attr("SORT_METHOD_FULLPATH") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::FULLPATH)));
  m.attr("SORT_METHOD_LABEL_IGNORE_FOLDERS") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::LABEL_IGNORE_FOLDERS)));
  m.attr("SORT_METHOD_LASTPLAYED") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::LASTPLAYED)));
  m.attr("SORT_METHOD_PLAYCOUNT") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::PLAYCOUNT)));
  m.attr("SORT_METHOD_CHANNEL") = py::cast(static_cast<int>(static_cast<int>(SortMethod::CHANNEL)));
  m.attr("SORT_METHOD_DATE_TAKEN") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::DATE_TAKEN)));
  m.attr("SORT_METHOD_VIDEO_USER_RATING") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::VIDEO_USER_RATING)));
  m.attr("SORT_METHOD_SONG_USER_RATING") =
      py::cast(static_cast<int>(static_cast<int>(SortMethod::SONG_USER_RATING)));
}
