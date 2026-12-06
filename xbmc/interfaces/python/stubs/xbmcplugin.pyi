# SPDX-License-Identifier: GPL-2.0-or-later

import typing


def addDirectoryItem(handle: "int", url: "str", listitem: "ListItem", isFolder: "bool"=False, totalItems: "int"=0) -> "bool":
    r"""addDirectoryItem(handle, url, listitem, isFolder=False, totalItems=0) -> bool"""
    ...

def addDirectoryItems(handle: "int", items: "typing.List[typing.Tuple[str, ListItem, bool]]", totalItems: "int"=0) -> "bool":
    r"""addDirectoryItems(handle, items, totalItems=0) -> bool"""
    ...

def endOfDirectory(handle: "int", succeeded: "bool"=True, updateListing: "bool"=False, cacheToDisc: "bool"=True) -> "None":
    r"""endOfDirectory(handle, succeeded=True, updateListing=False, cacheToDisc=True)"""
    ...

def setResolvedUrl(handle: "int", succeeded: "bool", listitem: "ListItem") -> "None":
    r"""setResolvedUrl(handle, succeeded, listitem)"""
    ...

def addSortMethod(*args, **kwargs) -> "None":
    r"""addSortMethod(handle, sortMethod, labelMask=, label2Mask=)"""
    ...

def getSetting(handle: "int", id: "typing.Optional[str]") -> "str":
    r"""getSetting(handle, id) -> XBMCAddon::String"""
    ...

def setSetting(handle: "int", id: "str", value: "str") -> "None":
    r"""setSetting(handle, id, value)"""
    ...

def setContent(handle: "int", content: "typing.Optional[str]") -> "None":
    r"""setContent(handle, content)"""
    ...

def setPluginCategory(handle: "int", category: "str") -> "None":
    r"""setPluginCategory(handle, category)"""
    ...

def setPluginFanart(handle: "int", image: "typing.Optional[str]"=None, color1: "typing.Optional[str]"=None, color2: "typing.Optional[str]"=None, color3: "typing.Optional[str]"=None) -> "None":
    r"""setPluginFanart(handle, image=None, color1=None, color2=None, color3=None)"""
    ...

def setProperty(handle: "int", key: "typing.Optional[str]", value: "str") -> "None":
    r"""setProperty(handle, key, value)"""
    ...
SORT_METHOD_NONE: "int"

SORT_METHOD_LABEL: "int"

SORT_METHOD_LABEL_IGNORE_THE: "int"

SORT_METHOD_DATE: "int"

SORT_METHOD_SIZE: "int"

SORT_METHOD_FILE: "int"

SORT_METHOD_DRIVE_TYPE: "int"

SORT_METHOD_TRACKNUM: "int"

SORT_METHOD_DURATION: "int"

SORT_METHOD_TITLE: "int"

SORT_METHOD_TITLE_IGNORE_THE: "int"

SORT_METHOD_ARTIST: "int"

SORT_METHOD_ARTIST_IGNORE_THE: "int"

SORT_METHOD_ALBUM: "int"

SORT_METHOD_ALBUM_IGNORE_THE: "int"

SORT_METHOD_GENRE: "int"

SORT_METHOD_VIDEO_YEAR: "int"

SORT_METHOD_VIDEO_RATING: "int"

SORT_METHOD_PROGRAM_COUNT: "int"

SORT_METHOD_PLAYLIST_ORDER: "int"

SORT_METHOD_EPISODE: "int"

SORT_METHOD_VIDEO_TITLE: "int"

SORT_METHOD_VIDEO_SORT_TITLE: "int"

SORT_METHOD_VIDEO_SORT_TITLE_IGNORE_THE: "int"

SORT_METHOD_VIDEO_ORIGINAL_TITLE: "int"

SORT_METHOD_VIDEO_ORIGINAL_TITLE_IGNORE_THE: "int"

SORT_METHOD_PRODUCTIONCODE: "int"

SORT_METHOD_SONG_RATING: "int"

SORT_METHOD_MPAA_RATING: "int"

SORT_METHOD_VIDEO_RUNTIME: "int"

SORT_METHOD_STUDIO: "int"

SORT_METHOD_STUDIO_IGNORE_THE: "int"

SORT_METHOD_UNSORTED: "int"

SORT_METHOD_BITRATE: "int"

SORT_METHOD_LISTENERS: "int"

SORT_METHOD_COUNTRY: "int"

SORT_METHOD_DATEADDED: "int"

SORT_METHOD_FULLPATH: "int"

SORT_METHOD_LABEL_IGNORE_FOLDERS: "int"

SORT_METHOD_LASTPLAYED: "int"

SORT_METHOD_PLAYCOUNT: "int"

SORT_METHOD_CHANNEL: "int"

SORT_METHOD_DATE_TAKEN: "int"

SORT_METHOD_VIDEO_USER_RATING: "int"

SORT_METHOD_SONG_USER_RATING: "int"
