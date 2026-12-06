/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

struct _object;

namespace XBMCAddon::xbmcgui
{
class ListItem;
}

namespace XBMCAddon::xbmcwsgi
{
class WsgiErrorStream;
class WsgiInputStream;
class WsgiResponse;
} // namespace XBMCAddon::xbmcwsgi

namespace KODI::PYTHON
{
_object* WrapListItem(XBMCAddon::xbmcgui::ListItem* value);
_object* WrapWsgiErrorStream(XBMCAddon::xbmcwsgi::WsgiErrorStream* value);
_object* WrapWsgiInputStream(XBMCAddon::xbmcwsgi::WsgiInputStream* value);
_object* WrapWsgiResponse(XBMCAddon::xbmcwsgi::WsgiResponse* value);
} // namespace KODI::PYTHON
