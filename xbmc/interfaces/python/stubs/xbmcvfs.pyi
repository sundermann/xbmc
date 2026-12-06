# SPDX-License-Identifier: GPL-2.0-or-later

import typing

class File(object):


    def __init__(self, filepath: "str", mode: "typing.Optional[str]"=None):
        ...

    def __enter__(self) -> "File":
        r"""__enter__(self) -> File"""
        ...

    def read(self, numBytes: "int"=0) -> "str":
        r"""read(self, numBytes=0) -> XBMCAddon::String"""
        ...

    def readBytes(self, numBytes: "int"=0) -> "bytearray":
        r"""readBytes(self, numBytes=0) -> XbmcCommons::Buffer"""
        ...

    def write(self, buffer: "typing.Union[str, bytes, bytearray]") -> "bool":
        r"""write(self, buffer) -> bool"""
        ...

    def size(self) -> "int":
        r"""size(self) -> long long"""
        ...

    def seek(self, *args, **kwargs) -> "int":
        r"""seek(self, seekBytes, iWhence=SEEK_SET) -> long long"""
        ...

    def tell(self) -> "int":
        r"""tell(self) -> long long"""
        ...

    def close(self) -> "None":
        r"""close(self)"""
        ...

    def __exit__(self, exc_type: "typing.Any"=None, exc_value: "typing.Any"=None, traceback: "typing.Any"=None) -> "None":
        r"""__exit__(self, exc_type=None, exc_value=None, traceback=None)"""
        ...
class Stat(object):


    def __init__(self, path: "str"):
        ...

    def st_mode(self) -> "int":
        r"""st_mode(self) -> long long"""
        ...

    def st_ino(self) -> "int":
        r"""st_ino(self) -> long long"""
        ...

    def st_dev(self) -> "int":
        r"""st_dev(self) -> long long"""
        ...

    def st_nlink(self) -> "int":
        r"""st_nlink(self) -> long long"""
        ...

    def st_uid(self) -> "int":
        r"""st_uid(self) -> long long"""
        ...

    def st_gid(self) -> "int":
        r"""st_gid(self) -> long long"""
        ...

    def st_size(self) -> "int":
        r"""st_size(self) -> long long"""
        ...

    def st_atime(self) -> "int":
        r"""st_atime(self) -> long long"""
        ...

    def st_mtime(self) -> "int":
        r"""st_mtime(self) -> long long"""
        ...

    def st_ctime(self) -> "int":
        r"""st_ctime(self) -> long long"""
        ...

def copy(strSource: "str", strDestination: "str") -> "bool":
    r"""copy(strSource, strDestination) -> bool"""
    ...

def delete(file: "str") -> "bool":
    r"""delete(file) -> bool"""
    ...

def rename(file: "str", newFile: "str") -> "bool":
    r"""rename(file, newFile) -> bool"""
    ...

def exists(path: "str") -> "bool":
    r"""exists(path) -> bool"""
    ...

def makeLegalFilename(filename: "str") -> "str":
    r"""makeLegalFilename(filename) -> XBMCAddon::String"""
    ...

def translatePath(path: "str") -> "str":
    r"""translatePath(path) -> XBMCAddon::String"""
    ...

def validatePath(path: "str") -> "str":
    r"""validatePath(path) -> XBMCAddon::String"""
    ...

def mkdir(path: "str") -> "bool":
    r"""mkdir(path) -> bool"""
    ...

def mkdirs(path: "str") -> "bool":
    r"""mkdirs(path) -> bool"""
    ...

def rmdir(path: "str", force: "bool"=False) -> "bool":
    r"""rmdir(path, force=False) -> bool"""
    ...

def listdir(path: "str") -> "typing.Tuple[typing.List[str], typing.List[str]]":
    r"""listdir(path) -> XBMCAddon::Tuple< std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >,std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > > >"""
    ...
