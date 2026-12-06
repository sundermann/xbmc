# SPDX-License-Identifier: GPL-2.0-or-later

import typing

class CryptoSession(object):


    def __init__(self, UUID: "str", cipherAlgorithm: "str", macAlgorithm: "str"):
        ...

    def GetKeyRequest(self, init: "typing.Union[str, bytes, bytearray]", mimeType: "str", offlineKey: "bool", optionalParameters: "typing.Dict[str, str]") -> "bytearray":
        r"""GetKeyRequest(self, init, mimeType, offlineKey, optionalParameters) -> XbmcCommons::Buffer"""
        ...

    def GetPropertyString(self, name: "str") -> "str":
        r"""GetPropertyString(self, name) -> XBMCAddon::String"""
        ...

    def ProvideKeyResponse(self, response: "typing.Union[str, bytes, bytearray]") -> "str":
        r"""ProvideKeyResponse(self, response) -> XBMCAddon::String"""
        ...

    def RemoveKeys(self) -> "None":
        r"""RemoveKeys(self)"""
        ...

    def RestoreKeys(self, keySetId: "str") -> "None":
        r"""RestoreKeys(self, keySetId)"""
        ...

    def SetPropertyString(self, name: "str", value: "str") -> "None":
        r"""SetPropertyString(self, name, value)"""
        ...

    def Decrypt(self, cipherKeyId: "typing.Union[str, bytes, bytearray]", input: "typing.Union[str, bytes, bytearray]", iv: "typing.Union[str, bytes, bytearray]") -> "bytearray":
        r"""Decrypt(self, cipherKeyId, input, iv) -> XbmcCommons::Buffer"""
        ...

    def Encrypt(self, cipherKeyId: "typing.Union[str, bytes, bytearray]", input: "typing.Union[str, bytes, bytearray]", iv: "typing.Union[str, bytes, bytearray]") -> "bytearray":
        r"""Encrypt(self, cipherKeyId, input, iv) -> XbmcCommons::Buffer"""
        ...

    def Sign(self, macKeyId: "typing.Union[str, bytes, bytearray]", message: "typing.Union[str, bytes, bytearray]") -> "bytearray":
        r"""Sign(self, macKeyId, message) -> XbmcCommons::Buffer"""
        ...

    def Verify(self, macKeyId: "typing.Union[str, bytes, bytearray]", message: "typing.Union[str, bytes, bytearray]", signature: "typing.Union[str, bytes, bytearray]") -> "bool":
        r"""Verify(self, macKeyId, message, signature) -> bool"""
        ...
