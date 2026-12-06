# SPDX-License-Identifier: GPL-2.0-or-later

import typing


def getCurrentWindowId() -> "int":
    r"""getCurrentWindowId() -> long"""
    ...

def getCurrentWindowDialogId() -> "int":
    r"""getCurrentWindowDialogId() -> long"""
    ...

def getScreenHeight() -> "int":
    r"""getScreenHeight() -> long"""
    ...

def getScreenWidth() -> "int":
    r"""getScreenWidth() -> long"""
    ...
ICON_OVERLAY_NONE: "int"

ICON_OVERLAY_RAR: "int"

ICON_OVERLAY_ZIP: "int"

ICON_OVERLAY_LOCKED: "int"

ICON_OVERLAY_UNWATCHED: "int"

ICON_OVERLAY_WATCHED: "int"

ICON_OVERLAY_HD: "int"

INPUT_TYPE_TEXT: "int"

INPUT_TYPE_NUMBER: "int"

INPUT_TYPE_DATE: "int"

INPUT_TYPE_TIME: "int"

INPUT_TYPE_IPADDRESS: "int"

INPUT_TYPE_PASSWORD: "int"

INPUT_TYPE_PASSWORD_MD5: "int"

INPUT_TYPE_SECONDS: "int"

INPUT_TYPE_PASSWORD_NUMBER_VERIFY_NEW: "int"

NOTIFICATION_INFO: "typing.Optional[str]"

NOTIFICATION_WARNING: "typing.Optional[str]"

NOTIFICATION_ERROR: "typing.Optional[str]"

INPUT_ALPHANUM: "int"

INPUT_NUMERIC: "int"

INPUT_DATE: "int"

INPUT_TIME: "int"

INPUT_IPADDRESS: "int"

INPUT_PASSWORD: "int"

HORIZONTAL: "int"

VERTICAL: "int"

PASSWORD_VERIFY: "int"

ALPHANUM_HIDE_INPUT: "int"

class ListItem(object):


    def __init__(self, *args, **kwargs):
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def getLabel2(self) -> "str":
        r"""getLabel2(self) -> XBMCAddon::String"""
        ...

    def setLabel(self, label: "str") -> "None":
        r"""setLabel(self, label)"""
        ...

    def setLabel2(self, label: "str") -> "None":
        r"""setLabel2(self, label)"""
        ...

    def getDateTime(self) -> "str":
        r"""getDateTime(self) -> XBMCAddon::String"""
        ...

    def setDateTime(self, dateTime: "str") -> "None":
        r"""setDateTime(self, dateTime)"""
        ...

    def setArt(self, dictionary: "typing.Dict[str, str]") -> "None":
        r"""setArt(self, dictionary)"""
        ...

    def setIsFolder(self, isFolder: "bool") -> "None":
        r"""setIsFolder(self, isFolder)"""
        ...

    def setUniqueIDs(self, *args, **kwargs) -> "None":
        r"""setUniqueIDs(self, dictionary, defaultrating="")"""
        ...

    def setRating(self, type: "str", rating: "float", votes: "int"=0, defaultt: "bool"=False) -> "None":
        r"""setRating(self, type, rating, votes=0, defaultt=False)"""
        ...

    def addSeason(self, *args, **kwargs) -> "None":
        r"""addSeason(self, number, name="")"""
        ...

    def getArt(self, key: "typing.Optional[str]") -> "str":
        r"""getArt(self, key) -> XBMCAddon::String"""
        ...

    def isFolder(self) -> "bool":
        r"""isFolder(self) -> bool"""
        ...

    def getUniqueID(self, key: "typing.Optional[str]") -> "str":
        r"""getUniqueID(self, key) -> XBMCAddon::String"""
        ...

    def getRating(self, key: "typing.Optional[str]") -> "float":
        r"""getRating(self, key) -> float"""
        ...

    def getVotes(self, key: "typing.Optional[str]") -> "int":
        r"""getVotes(self, key) -> int"""
        ...

    def select(self, selected: "bool") -> "None":
        r"""select(self, selected)"""
        ...

    def isSelected(self) -> "bool":
        r"""isSelected(self) -> bool"""
        ...

    def setInfo(self, type: "typing.Optional[str]", infoLabels: "typing.Dict[str, typing.Any]") -> "None":
        r"""setInfo(self, type, infoLabels)"""
        ...

    def setCast(self, actors: "typing.List[typing.Dict[str, str]]") -> "None":
        r"""setCast(self, actors)"""
        ...

    def setAvailableFanart(self, images: "typing.List[typing.Dict[str, str]]") -> "None":
        r"""setAvailableFanart(self, images)"""
        ...

    def addAvailableArtwork(self, *args, **kwargs) -> "None":
        r"""addAvailableArtwork(self, url, art_type="", preview="", referrer="", season=-1)"""
        ...

    def addStreamInfo(self, cType: "typing.Optional[str]", dictionary: "typing.Dict[str, str]") -> "None":
        r"""addStreamInfo(self, cType, dictionary)"""
        ...

    def addContextMenuItems(self, items: "typing.List[typing.Tuple[str, str]]", replaceItems: "bool"=False) -> "None":
        r"""addContextMenuItems(self, items, replaceItems=False)"""
        ...

    def setProperty(self, key: "typing.Optional[str]", value: "str") -> "None":
        r"""setProperty(self, key, value)"""
        ...

    def setProperties(self, dictionary: "typing.Dict[str, str]") -> "None":
        r"""setProperties(self, dictionary)"""
        ...

    def getProperty(self, key: "typing.Optional[str]") -> "str":
        r"""getProperty(self, key) -> XBMCAddon::String"""
        ...

    def setPath(self, path: "str") -> "None":
        r"""setPath(self, path)"""
        ...

    def setMimeType(self, mimetype: "str") -> "None":
        r"""setMimeType(self, mimetype)"""
        ...

    def setContentLookup(self, enable: "bool") -> "None":
        r"""setContentLookup(self, enable)"""
        ...

    def setFileTitle(self, title: "str") -> "None":
        r"""setFileTitle(self, title)"""
        ...

    def setCount(self, count: "int") -> "None":
        r"""setCount(self, count)"""
        ...

    def setSize(self, size: "int") -> "None":
        r"""setSize(self, size)"""
        ...

    def setOverlay(self, overlay: "int") -> "None":
        r"""setOverlay(self, overlay)"""
        ...

    def setSubtitles(self, subtitleFiles: "typing.List[str]") -> "None":
        r"""setSubtitles(self, subtitleFiles)"""
        ...

    def getPath(self) -> "str":
        r"""getPath(self) -> XBMCAddon::String"""
        ...

    def getVideoInfoTag(self) -> "InfoTagVideo":
        r"""getVideoInfoTag(self) -> XBMCAddon::xbmc::InfoTagVideo *"""
        ...

    def getMusicInfoTag(self) -> "InfoTagMusic":
        r"""getMusicInfoTag(self) -> XBMCAddon::xbmc::InfoTagMusic *"""
        ...

    def getPictureInfoTag(self) -> "InfoTagPicture":
        r"""getPictureInfoTag(self) -> XBMCAddon::xbmc::InfoTagPicture *"""
        ...

    def getGameInfoTag(self) -> "InfoTagGame":
        r"""getGameInfoTag(self) -> XBMCAddon::xbmc::InfoTagGame *"""
        ...
CONTROL_TEXT_OFFSET_X: "int"

CONTROL_TEXT_OFFSET_Y: "int"

class Control(object):


    def canAcceptMessages(self, actionId: "int") -> "bool":
        r"""canAcceptMessages(self, actionId) -> bool"""
        ...

    def getId(self) -> "int":
        r"""getId(self) -> int"""
        ...

    def __eq__(self, other: "Control") -> "bool":
        r"""__eq__(self, other) -> bool"""
        ...

    def __gt__(self, other: "Control") -> "bool":
        r"""__gt__(self, other) -> bool"""
        ...

    def __lt__(self, other: "Control") -> "bool":
        r"""__lt__(self, other) -> bool"""
        ...

    def getPosition(self) -> "typing.List[int]":
        r"""getPosition(self) -> std::vector< int,std::allocator< int > >"""
        ...

    def getX(self) -> "int":
        r"""getX(self) -> int"""
        ...

    def getY(self) -> "int":
        r"""getY(self) -> int"""
        ...

    def getHeight(self) -> "int":
        r"""getHeight(self) -> int"""
        ...

    def getWidth(self) -> "int":
        r"""getWidth(self) -> int"""
        ...

    def setEnabled(self, enabled: "bool") -> "None":
        r"""setEnabled(self, enabled)"""
        ...

    def setVisible(self, visible: "bool") -> "None":
        r"""setVisible(self, visible)"""
        ...

    def isVisible(self) -> "bool":
        r"""isVisible(self) -> bool"""
        ...

    def setVisibleCondition(self, visible: "typing.Optional[str]", allowHiddenFocus: "bool"=False) -> "None":
        r"""setVisibleCondition(self, visible, allowHiddenFocus=False)"""
        ...

    def setEnableCondition(self, enable: "typing.Optional[str]") -> "None":
        r"""setEnableCondition(self, enable)"""
        ...

    def setAnimations(self, eventAttr: "typing.List[typing.Tuple[str, str]]") -> "None":
        r"""setAnimations(self, eventAttr)"""
        ...

    def setPosition(self, x: "int", y: "int") -> "None":
        r"""setPosition(self, x, y)"""
        ...

    def setWidth(self, width: "int") -> "None":
        r"""setWidth(self, width)"""
        ...

    def setHeight(self, height: "int") -> "None":
        r"""setHeight(self, height)"""
        ...

    def setNavigation(self, up: "Control", down: "Control", left: "Control", right: "Control") -> "None":
        r"""setNavigation(self, up, down, left, right)"""
        ...

    def controlUp(self, up: "Control") -> "None":
        r"""controlUp(self, up)"""
        ...

    def controlDown(self, control: "Control") -> "None":
        r"""controlDown(self, control)"""
        ...

    def controlLeft(self, control: "Control") -> "None":
        r"""controlLeft(self, control)"""
        ...

    def controlRight(self, control: "Control") -> "None":
        r"""controlRight(self, control)"""
        ...
class ControlSpin(Control):


    def setTextures(self, up: "typing.Optional[str]", down: "typing.Optional[str]", upFocus: "typing.Optional[str]", downFocus: "typing.Optional[str]", upDisabled: "typing.Optional[str]", downDisabled: "typing.Optional[str]") -> "None":
        r"""setTextures(self, up, down, upFocus, downFocus, upDisabled, downDisabled)"""
        ...
class ControlLabel(Control):


    def __init__(self, *args, **kwargs):
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def setLabel(self, *args, **kwargs) -> "None":
        r"""setLabel(self, label=, font=None, textColor=None, disabledColor=None, shadowColor=None, focusedColor=None, label2=)"""
        ...
class ControlEdit(Control):


    def __init__(self, *args, **kwargs):
        ...

    def setLabel(self, *args, **kwargs) -> "None":
        r"""setLabel(self, label=, font=None, textColor=None, disabledColor=None, shadowColor=None, focusedColor=None, label2=)"""
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def setText(self, text: "str") -> "None":
        r"""setText(self, text)"""
        ...

    def getText(self) -> "str":
        r"""getText(self) -> XBMCAddon::String"""
        ...

    def setType(self, type: "int", heading: "str") -> "None":
        r"""setType(self, type, heading)"""
        ...
class ControlList(Control):


    def __init__(self, *args, **kwargs):
        ...

    def addItem(self, item: "typing.Union[str, ListItem]", sendMessage: "bool"=True) -> "None":
        r"""addItem(self, item, sendMessage=True)"""
        ...

    def addItems(self, items: "typing.List[typing.Union[str, ListItem]]") -> "None":
        r"""addItems(self, items)"""
        ...

    def selectItem(self, item: "int") -> "None":
        r"""selectItem(self, item)"""
        ...

    def removeItem(self, index: "int") -> "None":
        r"""removeItem(self, index)"""
        ...

    def reset(self) -> "None":
        r"""reset(self)"""
        ...

    def getSpinControl(self) -> "Control":
        r"""getSpinControl(self) -> Control"""
        ...

    def getSelectedPosition(self) -> "int":
        r"""getSelectedPosition(self) -> long"""
        ...

    def getSelectedItem(self) -> "ListItem":
        r"""getSelectedItem(self) -> ListItem"""
        ...

    def setImageDimensions(self, imageWidth: "int", imageHeight: "int") -> "None":
        r"""setImageDimensions(self, imageWidth, imageHeight)"""
        ...

    def setItemHeight(self, height: "int") -> "None":
        r"""setItemHeight(self, height)"""
        ...

    def setSpace(self, space: "int") -> "None":
        r"""setSpace(self, space)"""
        ...

    def setPageControlVisible(self, visible: "bool") -> "None":
        r"""setPageControlVisible(self, visible)"""
        ...

    def size(self) -> "int":
        r"""size(self) -> long"""
        ...

    def getItemHeight(self) -> "int":
        r"""getItemHeight(self) -> long"""
        ...

    def getSpace(self) -> "int":
        r"""getSpace(self) -> long"""
        ...

    def getListItem(self, index: "int") -> "ListItem":
        r"""getListItem(self, index) -> ListItem"""
        ...

    def setStaticContent(self, items: "typing.List[ListItem]") -> "None":
        r"""setStaticContent(self, items)"""
        ...
class ControlFadeLabel(Control):


    def __init__(self, *args, **kwargs):
        ...

    def addLabel(self, label: "str") -> "None":
        r"""addLabel(self, label)"""
        ...

    def setScrolling(self, scroll: "bool") -> "None":
        r"""setScrolling(self, scroll)"""
        ...

    def reset(self) -> "None":
        r"""reset(self)"""
        ...
class ControlTextBox(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int", font: "typing.Optional[str]"=None, textColor: "typing.Optional[str]"=None):
        ...

    def setText(self, text: "str") -> "None":
        r"""setText(self, text)"""
        ...

    def getText(self) -> "str":
        r"""getText(self) -> XBMCAddon::String"""
        ...

    def reset(self) -> "None":
        r"""reset(self)"""
        ...

    def scroll(self, id: "int") -> "None":
        r"""scroll(self, id)"""
        ...

    def autoScroll(self, delay: "int", time: "int", repeat: "int") -> "None":
        r"""autoScroll(self, delay, time, repeat)"""
        ...
class ControlImage(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int", filename: "typing.Optional[str]", aspectRatio: "int"=0, colorDiffuse: "typing.Optional[str]"=None):
        ...

    def setImage(self, imageFilename: "typing.Optional[str]", useCache: "bool"=True) -> "None":
        r"""setImage(self, imageFilename, useCache=True)"""
        ...

    def setColorDiffuse(self, hexString: "typing.Optional[str]") -> "None":
        r"""setColorDiffuse(self, hexString)"""
        ...
class ControlProgress(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int", texturebg: "typing.Optional[str]"=None, textureleft: "typing.Optional[str]"=None, texturemid: "typing.Optional[str]"=None, textureright: "typing.Optional[str]"=None, textureoverlay: "typing.Optional[str]"=None):
        ...

    def setPercent(self, pct: "float") -> "None":
        r"""setPercent(self, pct)"""
        ...

    def getPercent(self) -> "float":
        r"""getPercent(self) -> float"""
        ...
class ControlButton(Control):


    def __init__(self, *args, **kwargs):
        ...

    def setLabel(self, *args, **kwargs) -> "None":
        r"""setLabel(self, label=, font=None, textColor=None, disabledColor=None, shadowColor=None, focusedColor=None, label2=)"""
        ...

    def setDisabledColor(self, color: "typing.Optional[str]") -> "None":
        r"""setDisabledColor(self, color)"""
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def getLabel2(self) -> "str":
        r"""getLabel2(self) -> XBMCAddon::String"""
        ...
class ControlGroup(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int"):
        ...
class ControlVideoWindow(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int"):
        ...
class ControlRadioButton(Control):


    def __init__(self, *args, **kwargs):
        ...

    def setSelected(self, selected: "bool") -> "None":
        r"""setSelected(self, selected)"""
        ...

    def isSelected(self) -> "bool":
        r"""isSelected(self) -> bool"""
        ...

    def setLabel(self, *args, **kwargs) -> "None":
        r"""setLabel(self, label=, font=None, textColor=None, disabledColor=None, shadowColor=None, focusedColor=None, label2=)"""
        ...

    def setRadioDimension(self, x: "int", y: "int", width: "int", height: "int") -> "None":
        r"""setRadioDimension(self, x, y, width, height)"""
        ...
class ControlSlider(Control):


    def __init__(self, x: "int", y: "int", width: "int", height: "int", textureback: "typing.Optional[str]"=None, texture: "typing.Optional[str]"=None, texturefocus: "typing.Optional[str]"=None, orientation: "int"=1, texturebackdisabled: "typing.Optional[str]"=None, texturedisabled: "typing.Optional[str]"=None):
        ...

    def getPercent(self) -> "float":
        r"""getPercent(self) -> float"""
        ...

    def setPercent(self, pct: "float") -> "None":
        r"""setPercent(self, pct)"""
        ...

    def getInt(self) -> "int":
        r"""getInt(self) -> int"""
        ...

    def setInt(self, value: "int", min: "int", delta: "int", max: "int") -> "None":
        r"""setInt(self, value, min, delta, max)"""
        ...

    def getFloat(self) -> "float":
        r"""getFloat(self) -> float"""
        ...

    def setFloat(self, value: "float", min: "float", delta: "float", max: "float") -> "None":
        r"""setFloat(self, value, min, delta, max)"""
        ...
class Dialog(object):


    def __init__(self):
        ...

    def yesno(self, *args, **kwargs) -> "bool":
        r"""yesno(self, heading, message, nolabel=, yeslabel=, autoclose=0, defaultbutton=CONTROL_NO_BUTTON) -> bool"""
        ...

    def yesnocustom(self, *args, **kwargs) -> "int":
        r"""yesnocustom(self, heading, message, customlabel, nolabel=, yeslabel=, autoclose=0, defaultbutton=CONTROL_NO_BUTTON) -> int"""
        ...

    def info(self, item: "ListItem") -> "bool":
        r"""info(self, item) -> bool"""
        ...

    def select(self, heading: "str", list: "typing.List[typing.Union[str, ListItem]]", autoclose: "int"=0, preselect: "int"=-1, useDetails: "bool"=False) -> "int":
        r"""select(self, heading, list, autoclose=0, preselect=-1, useDetails=False) -> int"""
        ...

    def contextmenu(self, list: "typing.List[str]") -> "int":
        r"""contextmenu(self, list) -> int"""
        ...

    def multiselect(self, *args, **kwargs) -> "typing.Optional[typing.List[int]]":
        r"""multiselect(self, heading, options, autoclose=0, preselect=std::vector< int >(), useDetails=False) -> std::unique_ptr< std::vector< int,std::allocator< int > > >"""
        ...

    def ok(self, heading: "str", message: "str") -> "bool":
        r"""ok(self, heading, message) -> bool"""
        ...

    def textviewer(self, heading: "str", text: "str", usemono: "bool"=False) -> "None":
        r"""textviewer(self, heading, text, usemono=False)"""
        ...

    def browse(self, *args, **kwargs) -> "typing.Union[str, typing.List[str]]":
        r"""browse(self, type, heading, shares, mask=, useThumbs=False, treatAsFolder=False, defaultt=, enableMultiple=False) -> XBMCAddon::Alternative< XBMCAddon::String,std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > > >"""
        ...

    def browseSingle(self, *args, **kwargs) -> "str":
        r"""browseSingle(self, type, heading, shares, mask=, useThumbs=False, treatAsFolder=False, defaultt=) -> XBMCAddon::String"""
        ...

    def browseMultiple(self, *args, **kwargs) -> "typing.List[str]":
        r"""browseMultiple(self, type, heading, shares, mask=, useThumbs=False, treatAsFolder=False, defaultt=) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def numeric(self, *args, **kwargs) -> "str":
        r"""numeric(self, type, heading, defaultt=, bHiddenInput=False) -> XBMCAddon::String"""
        ...

    def notification(self, *args, **kwargs) -> "None":
        r"""notification(self, heading, message, icon=, time=0, sound=True)"""
        ...

    def input(self, *args, **kwargs) -> "str":
        r"""input(self, heading, defaultt=, type=INPUT_ALPHANUM, option=0, autoclose=0) -> XBMCAddon::String"""
        ...

    def colorpicker(self, *args, **kwargs) -> "str":
        r"""colorpicker(self, heading, selectedcolor=, colorfile=, colorlist=std::vector< XBMCAddon::xbmcgui::ListItem const * >()) -> XBMCAddon::String"""
        ...
class DialogProgress(object):


    def __init__(self):
        ...

    def create(self, *args, **kwargs) -> "None":
        r"""create(self, heading, message=)"""
        ...

    def update(self, *args, **kwargs) -> "None":
        r"""update(self, percent, message=)"""
        ...

    def close(self) -> "None":
        r"""close(self)"""
        ...

    def iscanceled(self) -> "bool":
        r"""iscanceled(self) -> bool"""
        ...
class DialogProgressBG(object):


    def __init__(self):
        ...

    def create(self, *args, **kwargs) -> "None":
        r"""create(self, heading, message=)"""
        ...

    def update(self, *args, **kwargs) -> "None":
        r"""update(self, percent=0, heading=, message=)"""
        ...

    def close(self) -> "None":
        r"""close(self)"""
        ...

    def isFinished(self) -> "bool":
        r"""isFinished(self) -> bool"""
        ...
DLG_YESNO_NO_BTN: "int"

DLG_YESNO_YES_BTN: "int"

DLG_YESNO_CUSTOM_BTN: "int"

class Action(object):


    def __init__(self):
        ...

    def getId(self) -> "int":
        r"""getId(self) -> long"""
        ...

    def getButtonCode(self) -> "int":
        r"""getButtonCode(self) -> long"""
        ...

    def getAmount1(self) -> "float":
        r"""getAmount1(self) -> float"""
        ...

    def getAmount2(self) -> "float":
        r"""getAmount2(self) -> float"""
        ...

    def __eq__(self, obj2: "typing.Any") -> "typing.Any":
        r"""__eq__(self, obj2) -> PyObject *"""
        ...

    def __ne__(self, obj2: "typing.Any") -> "typing.Any":
        r"""__ne__(self, obj2) -> PyObject *"""
        ...
class Window(object):


    def __init__(self, existingWindowId: "int"=-1):
        ...

    def onAction(self, action: "Action") -> "None":
        r"""onAction(self, action)"""
        ...

    def onControl(self, control: "Control") -> "None":
        r"""onControl(self, control)"""
        ...

    def onClick(self, controlId: "int") -> "None":
        r"""onClick(self, controlId)"""
        ...

    def onDoubleClick(self, controlId: "int") -> "None":
        r"""onDoubleClick(self, controlId)"""
        ...

    def onFocus(self, controlId: "int") -> "None":
        r"""onFocus(self, controlId)"""
        ...

    def onInit(self) -> "None":
        r"""onInit(self)"""
        ...

    def show(self) -> "None":
        r"""show(self)"""
        ...

    def setFocus(self, pControl: "Control") -> "None":
        r"""setFocus(self, pControl)"""
        ...

    def setFocusId(self, iControlId: "int") -> "None":
        r"""setFocusId(self, iControlId)"""
        ...

    def getFocus(self) -> "Control":
        r"""getFocus(self) -> Control"""
        ...

    def getFocusId(self) -> "int":
        r"""getFocusId(self) -> long"""
        ...

    def removeControl(self, pControl: "Control") -> "None":
        r"""removeControl(self, pControl)"""
        ...

    def removeControls(self, pControls: "typing.List[Control]") -> "None":
        r"""removeControls(self, pControls)"""
        ...

    def getHeight(self) -> "int":
        r"""getHeight(self) -> long"""
        ...

    def getWidth(self) -> "int":
        r"""getWidth(self) -> long"""
        ...

    def setProperty(self, key: "typing.Optional[str]", value: "str") -> "None":
        r"""setProperty(self, key, value)"""
        ...

    def getProperty(self, key: "typing.Optional[str]") -> "str":
        r"""getProperty(self, key) -> XBMCAddon::String"""
        ...

    def clearProperty(self, key: "typing.Optional[str]") -> "None":
        r"""clearProperty(self, key)"""
        ...

    def clearProperties(self) -> "None":
        r"""clearProperties(self)"""
        ...

    def close(self) -> "None":
        r"""close(self)"""
        ...

    def doModal(self) -> "None":
        r"""doModal(self)"""
        ...

    def addControl(self, pControl: "Control") -> "None":
        r"""addControl(self, pControl)"""
        ...

    def addControls(self, pControls: "typing.List[Control]") -> "None":
        r"""addControls(self, pControls)"""
        ...

    def getControl(self, iControlId: "int") -> "Control":
        r"""getControl(self, iControlId) -> Control"""
        ...
class WindowDialog(Window):


    def __init__(self):
        ...
class WindowXML(Window):


    def __init__(self, *args, **kwargs):
        ...

    def addItem(self, *args, **kwargs) -> "None":
        r"""addItem(self, item, position=INT_MAX)"""
        ...

    def addItems(self, items: "typing.List[typing.Union[str, ListItem]]") -> "None":
        r"""addItems(self, items)"""
        ...

    def removeItem(self, position: "int") -> "None":
        r"""removeItem(self, position)"""
        ...

    def getCurrentListPosition(self) -> "int":
        r"""getCurrentListPosition(self) -> int"""
        ...

    def setCurrentListPosition(self, position: "int") -> "None":
        r"""setCurrentListPosition(self, position)"""
        ...

    def getListItem(self, position: "int") -> "ListItem":
        r"""getListItem(self, position) -> ListItem"""
        ...

    def getListSize(self) -> "int":
        r"""getListSize(self) -> int"""
        ...

    def clearList(self) -> "None":
        r"""clearList(self)"""
        ...

    def setContainerProperty(self, strProperty: "str", strValue: "str") -> "None":
        r"""setContainerProperty(self, strProperty, strValue)"""
        ...

    def setContent(self, strValue: "str") -> "None":
        r"""setContent(self, strValue)"""
        ...

    def getCurrentContainerId(self) -> "int":
        r"""getCurrentContainerId(self) -> int"""
        ...
class WindowXMLDialog(WindowXML):


    def __init__(self, *args, **kwargs):
        ...
ACTION_NONE: "int"

ACTION_MOVE_LEFT: "int"

ACTION_MOVE_RIGHT: "int"

ACTION_MOVE_UP: "int"

ACTION_MOVE_DOWN: "int"

ACTION_PAGE_UP: "int"

ACTION_PAGE_DOWN: "int"

ACTION_SELECT_ITEM: "int"

ACTION_HIGHLIGHT_ITEM: "int"

ACTION_PARENT_DIR: "int"

ACTION_PREVIOUS_MENU: "int"

ACTION_SHOW_INFO: "int"

ACTION_PAUSE: "int"

ACTION_STOP: "int"

ACTION_NEXT_ITEM: "int"

ACTION_PREV_ITEM: "int"

ACTION_FORWARD: "int"

ACTION_REWIND: "int"

ACTION_SHOW_GUI: "int"

ACTION_ASPECT_RATIO: "int"

ACTION_STEP_FORWARD: "int"

ACTION_STEP_BACK: "int"

ACTION_BIG_STEP_FORWARD: "int"

ACTION_BIG_STEP_BACK: "int"

ACTION_SHOW_OSD: "int"

ACTION_SHOW_SUBTITLES: "int"

ACTION_NEXT_SUBTITLE: "int"

ACTION_PLAYER_DEBUG: "int"

ACTION_NEXT_PICTURE: "int"

ACTION_PREV_PICTURE: "int"

ACTION_ZOOM_OUT: "int"

ACTION_ZOOM_IN: "int"

ACTION_TOGGLE_SOURCE_DEST: "int"

ACTION_SHOW_PLAYLIST: "int"

ACTION_QUEUE_ITEM: "int"

ACTION_REMOVE_ITEM: "int"

ACTION_SHOW_FULLSCREEN: "int"

ACTION_ZOOM_LEVEL_NORMAL: "int"

ACTION_ZOOM_LEVEL_1: "int"

ACTION_ZOOM_LEVEL_2: "int"

ACTION_ZOOM_LEVEL_3: "int"

ACTION_ZOOM_LEVEL_4: "int"

ACTION_ZOOM_LEVEL_5: "int"

ACTION_ZOOM_LEVEL_6: "int"

ACTION_ZOOM_LEVEL_7: "int"

ACTION_ZOOM_LEVEL_8: "int"

ACTION_ZOOM_LEVEL_9: "int"

ACTION_CALIBRATE_SWAP_ARROWS: "int"

ACTION_CALIBRATE_RESET: "int"

ACTION_ANALOG_MOVE: "int"

ACTION_ROTATE_PICTURE_CW: "int"

ACTION_ROTATE_PICTURE_CCW: "int"

ACTION_SUBTITLE_DELAY_MIN: "int"

ACTION_SUBTITLE_DELAY_PLUS: "int"

ACTION_AUDIO_DELAY_MIN: "int"

ACTION_AUDIO_DELAY_PLUS: "int"

ACTION_AUDIO_NEXT_LANGUAGE: "int"

ACTION_CHANGE_RESOLUTION: "int"

REMOTE_0: "int"

REMOTE_1: "int"

REMOTE_2: "int"

REMOTE_3: "int"

REMOTE_4: "int"

REMOTE_5: "int"

REMOTE_6: "int"

REMOTE_7: "int"

REMOTE_8: "int"

REMOTE_9: "int"

ACTION_PLAYER_PROCESS_INFO: "int"

ACTION_PLAYER_PROGRAM_SELECT: "int"

ACTION_PLAYER_RESOLUTION_SELECT: "int"

ACTION_SMALL_STEP_BACK: "int"

ACTION_PLAYER_FORWARD: "int"

ACTION_PLAYER_REWIND: "int"

ACTION_PLAYER_PLAY: "int"

ACTION_DELETE_ITEM: "int"

ACTION_COPY_ITEM: "int"

ACTION_MOVE_ITEM: "int"

ACTION_TAKE_SCREENSHOT: "int"

ACTION_RENAME_ITEM: "int"

ACTION_VOLUME_UP: "int"

ACTION_VOLUME_DOWN: "int"

ACTION_VOLAMP: "int"

ACTION_MUTE: "int"

ACTION_NAV_BACK: "int"

ACTION_VOLAMP_UP: "int"

ACTION_VOLAMP_DOWN: "int"

ACTION_CREATE_EPISODE_BOOKMARK: "int"

ACTION_CREATE_BOOKMARK: "int"

ACTION_CHAPTER_OR_BIG_STEP_FORWARD: "int"

ACTION_CHAPTER_OR_BIG_STEP_BACK: "int"

ACTION_CYCLE_SUBTITLE: "int"

ACTION_MOUSE_START: "int"

ACTION_MOUSE_LEFT_CLICK: "int"

ACTION_MOUSE_RIGHT_CLICK: "int"

ACTION_MOUSE_MIDDLE_CLICK: "int"

ACTION_MOUSE_DOUBLE_CLICK: "int"

ACTION_MOUSE_WHEEL_UP: "int"

ACTION_MOUSE_WHEEL_DOWN: "int"

ACTION_MOUSE_DRAG: "int"

ACTION_MOUSE_MOVE: "int"

ACTION_MOUSE_LONG_CLICK: "int"

ACTION_MOUSE_DRAG_END: "int"

ACTION_MOUSE_END: "int"

ACTION_BACKSPACE: "int"

ACTION_SCROLL_UP: "int"

ACTION_SCROLL_DOWN: "int"

ACTION_ANALOG_FORWARD: "int"

ACTION_ANALOG_REWIND: "int"

ACTION_MOVE_ITEM_UP: "int"

ACTION_MOVE_ITEM_DOWN: "int"

ACTION_CONTEXT_MENU: "int"

ACTION_SHIFT: "int"

ACTION_SYMBOLS: "int"

ACTION_CURSOR_LEFT: "int"

ACTION_CURSOR_RIGHT: "int"

ACTION_BUILT_IN_FUNCTION: "int"

ACTION_SHOW_OSD_TIME: "int"

ACTION_ANALOG_SEEK_FORWARD: "int"

ACTION_ANALOG_SEEK_BACK: "int"

ACTION_VIS_PRESET_SHOW: "int"

ACTION_VIS_PRESET_NEXT: "int"

ACTION_VIS_PRESET_PREV: "int"

ACTION_VIS_PRESET_LOCK: "int"

ACTION_VIS_PRESET_RANDOM: "int"

ACTION_VIS_RATE_PRESET_PLUS: "int"

ACTION_VIS_RATE_PRESET_MINUS: "int"

ACTION_SHOW_VIDEOMENU: "int"

ACTION_ENTER: "int"

ACTION_INCREASE_RATING: "int"

ACTION_DECREASE_RATING: "int"

ACTION_NEXT_SCENE: "int"

ACTION_PREV_SCENE: "int"

ACTION_NEXT_LETTER: "int"

ACTION_PREV_LETTER: "int"

ACTION_JUMP_SMS2: "int"

ACTION_JUMP_SMS3: "int"

ACTION_JUMP_SMS4: "int"

ACTION_JUMP_SMS5: "int"

ACTION_JUMP_SMS6: "int"

ACTION_JUMP_SMS7: "int"

ACTION_JUMP_SMS8: "int"

ACTION_JUMP_SMS9: "int"

ACTION_FILTER_CLEAR: "int"

ACTION_FILTER_SMS2: "int"

ACTION_FILTER_SMS3: "int"

ACTION_FILTER_SMS4: "int"

ACTION_FILTER_SMS5: "int"

ACTION_FILTER_SMS6: "int"

ACTION_FILTER_SMS7: "int"

ACTION_FILTER_SMS8: "int"

ACTION_FILTER_SMS9: "int"

ACTION_FIRST_PAGE: "int"

ACTION_LAST_PAGE: "int"

ACTION_AUDIO_DELAY: "int"

ACTION_SUBTITLE_DELAY: "int"

ACTION_MENU: "int"

ACTION_SET_RATING: "int"

ACTION_PREV_SUBTITLE: "int"

ACTION_RECORD: "int"

ACTION_PASTE: "int"

ACTION_NEXT_CONTROL: "int"

ACTION_PREV_CONTROL: "int"

ACTION_CHANNEL_SWITCH: "int"

ACTION_CHANNEL_UP: "int"

ACTION_CHANNEL_DOWN: "int"

ACTION_NEXT_CHANNELGROUP: "int"

ACTION_PREVIOUS_CHANNELGROUP: "int"

ACTION_PVR_PLAY: "int"

ACTION_PVR_PLAY_TV: "int"

ACTION_PVR_PLAY_RADIO: "int"

ACTION_PVR_SHOW_TIMER_RULE: "int"

ACTION_CHANNEL_NUMBER_SEP: "int"

ACTION_PVR_ANNOUNCE_REMINDERS: "int"

ACTION_TOGGLE_FULLSCREEN: "int"

ACTION_TOGGLE_WATCHED: "int"

ACTION_SCAN_ITEM: "int"

ACTION_TOGGLE_DIGITAL_ANALOG: "int"

ACTION_RELOAD_KEYMAPS: "int"

ACTION_GUIPROFILE_BEGIN: "int"

ACTION_TELETEXT_RED: "int"

ACTION_TELETEXT_GREEN: "int"

ACTION_TELETEXT_YELLOW: "int"

ACTION_TELETEXT_BLUE: "int"

ACTION_INCREASE_PAR: "int"

ACTION_DECREASE_PAR: "int"

ACTION_VSHIFT_UP: "int"

ACTION_VSHIFT_DOWN: "int"

ACTION_PLAYER_PLAYPAUSE: "int"

ACTION_SUBTITLE_VSHIFT_UP: "int"

ACTION_SUBTITLE_VSHIFT_DOWN: "int"

ACTION_SUBTITLE_ALIGN: "int"

ACTION_FILTER: "int"

ACTION_SWITCH_PLAYER: "int"

ACTION_STEREOMODE_NEXT: "int"

ACTION_STEREOMODE_PREVIOUS: "int"

ACTION_STEREOMODE_TOGGLE: "int"

ACTION_STEREOMODE_SELECT: "int"

ACTION_STEREOMODE_TOMONO: "int"

ACTION_STEREOMODE_SET: "int"

ACTION_SETTINGS_RESET: "int"

ACTION_SETTINGS_LEVEL_CHANGE: "int"

ACTION_TRIGGER_OSD: "int"

ACTION_INPUT_TEXT: "int"

ACTION_VOLUME_SET: "int"

ACTION_TOGGLE_COMMSKIP: "int"

ACTION_BROWSE_SUBTITLE: "int"

ACTION_PLAYER_RESET: "int"

ACTION_TOGGLE_FONT: "int"

ACTION_VIDEO_NEXT_STREAM: "int"

ACTION_QUEUE_ITEM_NEXT: "int"

ACTION_HDR_TOGGLE: "int"

ACTION_CYCLE_TONEMAP_METHOD: "int"

ACTION_PLAYER_DEBUG_VIDEO: "int"

ACTION_KEYBOARD_COMPOSING_KEY: "int"

ACTION_KEYBOARD_COMPOSING_KEY_CANCELLED: "int"

ACTION_KEYBOARD_COMPOSING_KEY_FINISHED: "int"

ACTION_PLAYER_INCREASE_TEMPO: "int"

ACTION_PLAYER_DECREASE_TEMPO: "int"

ACTION_CHAPTER_OR_SCENE_OR_BIG_STEP_FORWARD: "int"

ACTION_CHAPTER_OR_SCENE_OR_BIG_STEP_BACK: "int"

ACTION_DIALOG_SELECT_VIDEO: "int"

ACTION_DIALOG_SELECT_AUDIO: "int"

ACTION_DIALOG_SELECT_SUBTITLE: "int"

ACTION_VOICE_RECOGNIZE: "int"

ACTION_TOUCH_TAP: "int"

ACTION_TOUCH_TAP_TEN: "int"

ACTION_TOUCH_LONGPRESS: "int"

ACTION_TOUCH_LONGPRESS_TEN: "int"

ACTION_GESTURE_NOTIFY: "int"

ACTION_GESTURE_BEGIN: "int"

ACTION_GESTURE_ZOOM: "int"

ACTION_GESTURE_ROTATE: "int"

ACTION_GESTURE_PAN: "int"

ACTION_GESTURE_ABORT: "int"

ACTION_GESTURE_SWIPE_LEFT: "int"

ACTION_GESTURE_SWIPE_LEFT_TEN: "int"

ACTION_GESTURE_SWIPE_RIGHT: "int"

ACTION_GESTURE_SWIPE_RIGHT_TEN: "int"

ACTION_GESTURE_SWIPE_UP: "int"

ACTION_GESTURE_SWIPE_UP_TEN: "int"

ACTION_GESTURE_SWIPE_DOWN: "int"

ACTION_GESTURE_SWIPE_DOWN_TEN: "int"

ACTION_GESTURE_END: "int"

ACTION_ANALOG_MOVE_X_LEFT: "int"

ACTION_ANALOG_MOVE_X_RIGHT: "int"

ACTION_ANALOG_MOVE_Y_UP: "int"

ACTION_ANALOG_MOVE_Y_DOWN: "int"

ACTION_ERROR: "int"

ACTION_NOOP: "int"

KEY_BUTTON_A: "int"

KEY_BUTTON_B: "int"

KEY_BUTTON_X: "int"

KEY_BUTTON_Y: "int"

KEY_BUTTON_BLACK: "int"

KEY_BUTTON_WHITE: "int"

KEY_BUTTON_LEFT_TRIGGER: "int"

KEY_BUTTON_RIGHT_TRIGGER: "int"

KEY_BUTTON_LEFT_THUMB_STICK: "int"

KEY_BUTTON_RIGHT_THUMB_STICK: "int"

KEY_BUTTON_RIGHT_THUMB_STICK_UP: "int"

KEY_BUTTON_RIGHT_THUMB_STICK_DOWN: "int"

KEY_BUTTON_RIGHT_THUMB_STICK_LEFT: "int"

KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT: "int"

KEY_BUTTON_DPAD_UP: "int"

KEY_BUTTON_DPAD_DOWN: "int"

KEY_BUTTON_DPAD_LEFT: "int"

KEY_BUTTON_DPAD_RIGHT: "int"

KEY_BUTTON_START: "int"

KEY_BUTTON_BACK: "int"

KEY_BUTTON_LEFT_THUMB_BUTTON: "int"

KEY_BUTTON_RIGHT_THUMB_BUTTON: "int"

KEY_BUTTON_LEFT_ANALOG_TRIGGER: "int"

KEY_BUTTON_RIGHT_ANALOG_TRIGGER: "int"

KEY_BUTTON_LEFT_THUMB_STICK_UP: "int"

KEY_BUTTON_LEFT_THUMB_STICK_DOWN: "int"

KEY_BUTTON_LEFT_THUMB_STICK_LEFT: "int"

KEY_BUTTON_LEFT_THUMB_STICK_RIGHT: "int"

KEY_VKEY: "int"

KEY_VKEY_MAX: "int"

KEY_VKEY_MASK: "int"

KEY_UNICODE: "int"

KEY_VMOUSE: "int"

KEY_MOUSE_START: "int"

KEY_MOUSE_CLICK: "int"

KEY_MOUSE_RIGHTCLICK: "int"

KEY_MOUSE_MIDDLECLICK: "int"

KEY_MOUSE_DOUBLE_CLICK: "int"

KEY_MOUSE_LONG_CLICK: "int"

KEY_MOUSE_WHEEL_UP: "int"

KEY_MOUSE_WHEEL_DOWN: "int"

KEY_MOUSE_MOVE: "int"

KEY_MOUSE_DRAG: "int"

KEY_MOUSE_DRAG_START: "int"

KEY_MOUSE_DRAG_END: "int"

KEY_MOUSE_RDRAG: "int"

KEY_MOUSE_RDRAG_START: "int"

KEY_MOUSE_RDRAG_END: "int"

KEY_MOUSE_NOOP: "int"

KEY_MOUSE_END: "int"

KEY_APPCOMMAND: "int"

KEY_INVALID: "int"
