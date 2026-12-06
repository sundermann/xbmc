# SPDX-License-Identifier: GPL-2.0-or-later

import typing

class WsgiErrorStream(object):


    def __init__(self):
        ...

    def flush(self) -> "None":
        r"""flush(self)"""
        ...

    def write(self, str: "str") -> "None":
        r"""write(self, str)"""
        ...

    def writelines(self, seq: "typing.List[str]") -> "None":
        r"""writelines(self, seq)"""
        ...
class WsgiInputStreamIterator(object):


    def __init__(self):
        ...

    def read(self, size: "int"=0) -> "str":
        r"""read(self, size=0) -> XBMCAddon::String"""
        ...

    def readline(self, size: "int"=0) -> "str":
        r"""readline(self, size=0) -> XBMCAddon::String"""
        ...

    def readlines(self, sizehint: "int"=0) -> "typing.List[str]":
        r"""readlines(self, sizehint=0) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def __iter__(self) -> "typing.Any":
        r"""__iter__(self) -> PyObject *"""
        ...

    def __next__(self) -> "typing.Any":
        r"""__next__(self) -> PyObject *"""
        ...
class WsgiInputStream(WsgiInputStreamIterator):


    def __init__(self):
        ...

    def __iter__(self) -> "WsgiInputStreamIterator":
        r"""__iter__(self) -> WsgiInputStreamIterator"""
        ...
class WsgiResponseBody(object):


    def __init__(self):
        ...

    def __call__(self, data: "str") -> "None":
        r"""__call__(self, data)"""
        ...
class WsgiResponse(object):


    def __init__(self):
        ...

    def __call__(self, status: "str", response_headers: "typing.List[typing.Tuple[str, str]]", exc_info: "typing.Any"=None) -> "WsgiResponseBody":
        r"""__call__(self, status, response_headers, exc_info=None) -> WsgiResponseBody"""
        ...
