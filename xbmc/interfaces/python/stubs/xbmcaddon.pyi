# SPDX-License-Identifier: GPL-2.0-or-later

import typing

class Addon(object):


    def __init__(self, id: "typing.Optional[str]"=None):
        ...

    def getLocalizedString(self, id: "int") -> "str":
        r"""getLocalizedString(self, id) -> XBMCAddon::String"""
        ...

    def getSettings(self) -> "Settings":
        r"""getSettings(self) -> Settings"""
        ...

    def getSetting(self, id: "typing.Optional[str]") -> "str":
        r"""getSetting(self, id) -> XBMCAddon::String"""
        ...

    def getSettingBool(self, id: "typing.Optional[str]") -> "bool":
        r"""getSettingBool(self, id) -> bool"""
        ...

    def getSettingInt(self, id: "typing.Optional[str]") -> "int":
        r"""getSettingInt(self, id) -> int"""
        ...

    def getSettingNumber(self, id: "typing.Optional[str]") -> "float":
        r"""getSettingNumber(self, id) -> double"""
        ...

    def getSettingString(self, id: "typing.Optional[str]") -> "str":
        r"""getSettingString(self, id) -> XBMCAddon::String"""
        ...

    def setSetting(self, id: "typing.Optional[str]", value: "str") -> "None":
        r"""setSetting(self, id, value)"""
        ...

    def setSettingBool(self, id: "typing.Optional[str]", value: "bool") -> "bool":
        r"""setSettingBool(self, id, value) -> bool"""
        ...

    def setSettingInt(self, id: "typing.Optional[str]", value: "int") -> "bool":
        r"""setSettingInt(self, id, value) -> bool"""
        ...

    def setSettingNumber(self, id: "typing.Optional[str]", value: "float") -> "bool":
        r"""setSettingNumber(self, id, value) -> bool"""
        ...

    def setSettingString(self, id: "typing.Optional[str]", value: "str") -> "bool":
        r"""setSettingString(self, id, value) -> bool"""
        ...

    def openSettings(self) -> "None":
        r"""openSettings(self)"""
        ...

    def getAddonInfo(self, id: "typing.Optional[str]") -> "str":
        r"""getAddonInfo(self, id) -> XBMCAddon::String"""
        ...
class Settings(object):


    def getBool(self, id: "typing.Optional[str]") -> "bool":
        r"""getBool(self, id) -> bool"""
        ...

    def getInt(self, id: "typing.Optional[str]") -> "int":
        r"""getInt(self, id) -> int"""
        ...

    def getNumber(self, id: "typing.Optional[str]") -> "float":
        r"""getNumber(self, id) -> double"""
        ...

    def getString(self, id: "typing.Optional[str]") -> "str":
        r"""getString(self, id) -> XBMCAddon::String"""
        ...

    def getBoolList(self, id: "typing.Optional[str]") -> "typing.List[bool]":
        r"""getBoolList(self, id) -> std::vector< bool,std::allocator< bool > >"""
        ...

    def getIntList(self, id: "typing.Optional[str]") -> "typing.List[int]":
        r"""getIntList(self, id) -> std::vector< int,std::allocator< int > >"""
        ...

    def getNumberList(self, id: "typing.Optional[str]") -> "typing.List[float]":
        r"""getNumberList(self, id) -> std::vector< double,std::allocator< double > >"""
        ...

    def getStringList(self, id: "typing.Optional[str]") -> "typing.List[str]":
        r"""getStringList(self, id) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def setBool(self, id: "typing.Optional[str]", value: "bool") -> "None":
        r"""setBool(self, id, value)"""
        ...

    def setInt(self, id: "typing.Optional[str]", value: "int") -> "None":
        r"""setInt(self, id, value)"""
        ...

    def setNumber(self, id: "typing.Optional[str]", value: "float") -> "None":
        r"""setNumber(self, id, value)"""
        ...

    def setString(self, id: "typing.Optional[str]", value: "str") -> "None":
        r"""setString(self, id, value)"""
        ...

    def setBoolList(self, id: "typing.Optional[str]", values: "typing.List[bool]") -> "None":
        r"""setBoolList(self, id, values)"""
        ...

    def setIntList(self, id: "typing.Optional[str]", values: "typing.List[int]") -> "None":
        r"""setIntList(self, id, values)"""
        ...

    def setNumberList(self, id: "typing.Optional[str]", values: "typing.List[float]") -> "None":
        r"""setNumberList(self, id, values)"""
        ...

    def setStringList(self, id: "typing.Optional[str]", values: "typing.List[str]") -> "None":
        r"""setStringList(self, id, values)"""
        ...
