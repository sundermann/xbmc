/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "BindingObjects.h"
#include "Bindings.h"
#include "guilib/GUIEditControl.h"
#include "guilib/GUIListItem.h"
#include "interfaces/legacy/Control.h"
#include "interfaces/legacy/Dialog.h"
#include "interfaces/legacy/Exception.h"
#include "interfaces/legacy/InfoTagGame.h"
#include "interfaces/legacy/InfoTagMusic.h"
#include "interfaces/legacy/InfoTagPicture.h"
#include "interfaces/legacy/InfoTagVideo.h"
#include "interfaces/legacy/ListItem.h"
#include "interfaces/legacy/ModuleXbmcgui.h"
#include "interfaces/legacy/Window.h"
#include "interfaces/legacy/WindowDialog.h"
#include "interfaces/legacy/WindowXML.h"

#include <tuple>

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcgui;
using namespace KODI::PYTHON;

namespace
{
py::object CompareActions(const Action& self, py::handle other, int operation)
{
  if (py::isinstance<Action>(other))
  {
    const auto& action = other.cast<const Action&>();
    const bool equal =
        std::tie(self.id, self.buttonCode, self.fAmount1, self.fAmount2, self.fRepeat,
                 self.strAction) == std::tie(action.id, action.buttonCode, action.fAmount1,
                                             action.fAmount2, action.fRepeat, action.strAction);
    return py::bool_(operation == Py_EQ ? equal : !equal);
  }
  auto result = py::reinterpret_steal<py::object>(
      PyObject_RichCompare(py::int_(self.id).ptr(), other.ptr(), operation));
  if (!result)
    throw py::error_already_set();
  return result;
}

template<typename Base>
class PyWindow : public Base
{
public:
  using Base::Base;
  void onAction(xbmcgui::Action* action) override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onAction", action))
      Base::onAction(action);
  }

  void onControl(xbmcgui::Control* control) override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onControl", control))
      Base::onControl(control);
  }

  void onClick(int controlId) override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onClick", controlId))
      Base::onClick(controlId);
  }

  void onDoubleClick(int controlId) override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onDoubleClick", controlId))
      Base::onDoubleClick(controlId);
  }

  void onFocus(int controlId) override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onFocus", controlId))
      Base::onFocus(controlId);
  }

  void onInit() override
  {
    if (!CallOverride(static_cast<const Base*>(this), "onInit"))
      Base::onInit();
  }
};

} // namespace

PYBIND11_MODULE(xbmcgui, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);
  py::module_::import("xbmc");

  m.def("getCurrentWindowId", &getCurrentWindowId, WITH_CONTEXT);
  m.def("getCurrentWindowDialogId", &getCurrentWindowDialogId, WITH_CONTEXT);
  m.def("getScreenHeight", &getScreenHeight, WITH_CONTEXT);
  m.def("getScreenWidth", &getScreenWidth, WITH_CONTEXT);
  m.attr("ICON_OVERLAY_NONE") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_NONE));
  m.attr("ICON_OVERLAY_RAR") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_RAR));
  m.attr("ICON_OVERLAY_ZIP") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_ZIP));
  m.attr("ICON_OVERLAY_LOCKED") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_LOCKED));
  m.attr("ICON_OVERLAY_UNWATCHED") =
      py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_UNWATCHED));
  m.attr("ICON_OVERLAY_WATCHED") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_WATCHED));
  m.attr("ICON_OVERLAY_HD") = py::cast(static_cast<int>(CGUIListItem::ICON_OVERLAY_HD));
  m.attr("INPUT_TYPE_TEXT") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_TEXT));
  m.attr("INPUT_TYPE_NUMBER") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_NUMBER));
  m.attr("INPUT_TYPE_DATE") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_DATE));
  m.attr("INPUT_TYPE_TIME") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_TIME));
  m.attr("INPUT_TYPE_IPADDRESS") =
      py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_IPADDRESS));
  m.attr("INPUT_TYPE_PASSWORD") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_PASSWORD));
  m.attr("INPUT_TYPE_PASSWORD_MD5") =
      py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_PASSWORD_MD5));
  m.attr("INPUT_TYPE_SECONDS") = py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_SECONDS));
  m.attr("INPUT_TYPE_PASSWORD_NUMBER_VERIFY_NEW") =
      py::cast(static_cast<int>(CGUIEditControl::INPUT_TYPE_PASSWORD_NUMBER_VERIFY_NEW));
  m.attr("NOTIFICATION_INFO") = py::cast(getNOTIFICATION_INFO());
  m.attr("NOTIFICATION_WARNING") = py::cast(getNOTIFICATION_WARNING());
  m.attr("NOTIFICATION_ERROR") = py::cast(getNOTIFICATION_ERROR());
  m.attr("INPUT_ALPHANUM") = py::cast(static_cast<int>(INPUT_ALPHANUM));
  m.attr("INPUT_NUMERIC") = py::cast(static_cast<int>(INPUT_NUMERIC));
  m.attr("INPUT_DATE") = py::cast(static_cast<int>(INPUT_DATE));
  m.attr("INPUT_TIME") = py::cast(static_cast<int>(INPUT_TIME));
  m.attr("INPUT_IPADDRESS") = py::cast(static_cast<int>(INPUT_IPADDRESS));
  m.attr("INPUT_PASSWORD") = py::cast(static_cast<int>(INPUT_PASSWORD));
  m.attr("HORIZONTAL") = py::cast(static_cast<int>(HORIZONTAL));
  m.attr("VERTICAL") = py::cast(static_cast<int>(VERTICAL));
  m.attr("PASSWORD_VERIFY") = py::cast(static_cast<int>(PASSWORD_VERIFY));
  m.attr("ALPHANUM_HIDE_INPUT") = py::cast(static_cast<int>(ALPHANUM_HIDE_INPUT));
  m.attr("CONTROL_TEXT_OFFSET_X") = py::cast(static_cast<int>(10));
  m.attr("CONTROL_TEXT_OFFSET_Y") = py::cast(static_cast<int>(2));
  m.attr("DLG_YESNO_NO_BTN") = py::cast(static_cast<int>(CONTROL_NO_BUTTON));
  m.attr("DLG_YESNO_YES_BTN") = py::cast(static_cast<int>(CONTROL_YES_BUTTON));
  m.attr("DLG_YESNO_CUSTOM_BTN") = py::cast(static_cast<int>(CONTROL_CUSTOM_BUTTON));
  m.attr("ACTION_NONE") = py::cast(static_cast<int>(0));
  m.attr("ACTION_MOVE_LEFT") = py::cast(static_cast<int>(1));
  m.attr("ACTION_MOVE_RIGHT") = py::cast(static_cast<int>(2));
  m.attr("ACTION_MOVE_UP") = py::cast(static_cast<int>(3));
  m.attr("ACTION_MOVE_DOWN") = py::cast(static_cast<int>(4));
  m.attr("ACTION_PAGE_UP") = py::cast(static_cast<int>(5));
  m.attr("ACTION_PAGE_DOWN") = py::cast(static_cast<int>(6));
  m.attr("ACTION_SELECT_ITEM") = py::cast(static_cast<int>(7));
  m.attr("ACTION_HIGHLIGHT_ITEM") = py::cast(static_cast<int>(8));
  m.attr("ACTION_PARENT_DIR") = py::cast(static_cast<int>(9));
  m.attr("ACTION_PREVIOUS_MENU") = py::cast(static_cast<int>(10));
  m.attr("ACTION_SHOW_INFO") = py::cast(static_cast<int>(11));
  m.attr("ACTION_PAUSE") = py::cast(static_cast<int>(12));
  m.attr("ACTION_STOP") = py::cast(static_cast<int>(13));
  m.attr("ACTION_NEXT_ITEM") = py::cast(static_cast<int>(14));
  m.attr("ACTION_PREV_ITEM") = py::cast(static_cast<int>(15));
  m.attr("ACTION_FORWARD") = py::cast(static_cast<int>(16));
  m.attr("ACTION_REWIND") = py::cast(static_cast<int>(17));
  m.attr("ACTION_SHOW_GUI") = py::cast(static_cast<int>(18));
  m.attr("ACTION_ASPECT_RATIO") = py::cast(static_cast<int>(19));
  m.attr("ACTION_STEP_FORWARD") = py::cast(static_cast<int>(20));
  m.attr("ACTION_STEP_BACK") = py::cast(static_cast<int>(21));
  m.attr("ACTION_BIG_STEP_FORWARD") = py::cast(static_cast<int>(22));
  m.attr("ACTION_BIG_STEP_BACK") = py::cast(static_cast<int>(23));
  m.attr("ACTION_SHOW_OSD") = py::cast(static_cast<int>(24));
  m.attr("ACTION_SHOW_SUBTITLES") = py::cast(static_cast<int>(25));
  m.attr("ACTION_NEXT_SUBTITLE") = py::cast(static_cast<int>(26));
  m.attr("ACTION_PLAYER_DEBUG") = py::cast(static_cast<int>(27));
  m.attr("ACTION_NEXT_PICTURE") = py::cast(static_cast<int>(28));
  m.attr("ACTION_PREV_PICTURE") = py::cast(static_cast<int>(29));
  m.attr("ACTION_ZOOM_OUT") = py::cast(static_cast<int>(30));
  m.attr("ACTION_ZOOM_IN") = py::cast(static_cast<int>(31));
  m.attr("ACTION_TOGGLE_SOURCE_DEST") = py::cast(static_cast<int>(32));
  m.attr("ACTION_SHOW_PLAYLIST") = py::cast(static_cast<int>(33));
  m.attr("ACTION_QUEUE_ITEM") = py::cast(static_cast<int>(34));
  m.attr("ACTION_REMOVE_ITEM") = py::cast(static_cast<int>(35));
  m.attr("ACTION_SHOW_FULLSCREEN") = py::cast(static_cast<int>(36));
  m.attr("ACTION_ZOOM_LEVEL_NORMAL") = py::cast(static_cast<int>(37));
  m.attr("ACTION_ZOOM_LEVEL_1") = py::cast(static_cast<int>(38));
  m.attr("ACTION_ZOOM_LEVEL_2") = py::cast(static_cast<int>(39));
  m.attr("ACTION_ZOOM_LEVEL_3") = py::cast(static_cast<int>(40));
  m.attr("ACTION_ZOOM_LEVEL_4") = py::cast(static_cast<int>(41));
  m.attr("ACTION_ZOOM_LEVEL_5") = py::cast(static_cast<int>(42));
  m.attr("ACTION_ZOOM_LEVEL_6") = py::cast(static_cast<int>(43));
  m.attr("ACTION_ZOOM_LEVEL_7") = py::cast(static_cast<int>(44));
  m.attr("ACTION_ZOOM_LEVEL_8") = py::cast(static_cast<int>(45));
  m.attr("ACTION_ZOOM_LEVEL_9") = py::cast(static_cast<int>(46));
  m.attr("ACTION_CALIBRATE_SWAP_ARROWS") = py::cast(static_cast<int>(47));
  m.attr("ACTION_CALIBRATE_RESET") = py::cast(static_cast<int>(48));
  m.attr("ACTION_ANALOG_MOVE") = py::cast(static_cast<int>(49));
  m.attr("ACTION_ROTATE_PICTURE_CW") = py::cast(static_cast<int>(50));
  m.attr("ACTION_ROTATE_PICTURE_CCW") = py::cast(static_cast<int>(51));
  m.attr("ACTION_SUBTITLE_DELAY_MIN") = py::cast(static_cast<int>(52));
  m.attr("ACTION_SUBTITLE_DELAY_PLUS") = py::cast(static_cast<int>(53));
  m.attr("ACTION_AUDIO_DELAY_MIN") = py::cast(static_cast<int>(54));
  m.attr("ACTION_AUDIO_DELAY_PLUS") = py::cast(static_cast<int>(55));
  m.attr("ACTION_AUDIO_NEXT_LANGUAGE") = py::cast(static_cast<int>(56));
  m.attr("ACTION_CHANGE_RESOLUTION") = py::cast(static_cast<int>(57));
  m.attr("REMOTE_0") = py::cast(static_cast<int>(58));
  m.attr("REMOTE_1") = py::cast(static_cast<int>(59));
  m.attr("REMOTE_2") = py::cast(static_cast<int>(60));
  m.attr("REMOTE_3") = py::cast(static_cast<int>(61));
  m.attr("REMOTE_4") = py::cast(static_cast<int>(62));
  m.attr("REMOTE_5") = py::cast(static_cast<int>(63));
  m.attr("REMOTE_6") = py::cast(static_cast<int>(64));
  m.attr("REMOTE_7") = py::cast(static_cast<int>(65));
  m.attr("REMOTE_8") = py::cast(static_cast<int>(66));
  m.attr("REMOTE_9") = py::cast(static_cast<int>(67));
  m.attr("ACTION_PLAYER_PROCESS_INFO") = py::cast(static_cast<int>(69));
  m.attr("ACTION_PLAYER_PROGRAM_SELECT") = py::cast(static_cast<int>(70));
  m.attr("ACTION_PLAYER_RESOLUTION_SELECT") = py::cast(static_cast<int>(71));
  m.attr("ACTION_SMALL_STEP_BACK") = py::cast(static_cast<int>(76));
  m.attr("ACTION_PLAYER_FORWARD") = py::cast(static_cast<int>(77));
  m.attr("ACTION_PLAYER_REWIND") = py::cast(static_cast<int>(78));
  m.attr("ACTION_PLAYER_PLAY") = py::cast(static_cast<int>(79));
  m.attr("ACTION_DELETE_ITEM") = py::cast(static_cast<int>(80));
  m.attr("ACTION_COPY_ITEM") = py::cast(static_cast<int>(81));
  m.attr("ACTION_MOVE_ITEM") = py::cast(static_cast<int>(82));
  m.attr("ACTION_TAKE_SCREENSHOT") = py::cast(static_cast<int>(85));
  m.attr("ACTION_RENAME_ITEM") = py::cast(static_cast<int>(87));
  m.attr("ACTION_VOLUME_UP") = py::cast(static_cast<int>(88));
  m.attr("ACTION_VOLUME_DOWN") = py::cast(static_cast<int>(89));
  m.attr("ACTION_VOLAMP") = py::cast(static_cast<int>(90));
  m.attr("ACTION_MUTE") = py::cast(static_cast<int>(91));
  m.attr("ACTION_NAV_BACK") = py::cast(static_cast<int>(92));
  m.attr("ACTION_VOLAMP_UP") = py::cast(static_cast<int>(93));
  m.attr("ACTION_VOLAMP_DOWN") = py::cast(static_cast<int>(94));
  m.attr("ACTION_CREATE_EPISODE_BOOKMARK") = py::cast(static_cast<int>(95));
  m.attr("ACTION_CREATE_BOOKMARK") = py::cast(static_cast<int>(96));
  m.attr("ACTION_CHAPTER_OR_BIG_STEP_FORWARD") = py::cast(static_cast<int>(97));
  m.attr("ACTION_CHAPTER_OR_BIG_STEP_BACK") = py::cast(static_cast<int>(98));
  m.attr("ACTION_CYCLE_SUBTITLE") = py::cast(static_cast<int>(99));
  m.attr("ACTION_MOUSE_START") = py::cast(static_cast<int>(100));
  m.attr("ACTION_MOUSE_LEFT_CLICK") = py::cast(static_cast<int>(100));
  m.attr("ACTION_MOUSE_RIGHT_CLICK") = py::cast(static_cast<int>(101));
  m.attr("ACTION_MOUSE_MIDDLE_CLICK") = py::cast(static_cast<int>(102));
  m.attr("ACTION_MOUSE_DOUBLE_CLICK") = py::cast(static_cast<int>(103));
  m.attr("ACTION_MOUSE_WHEEL_UP") = py::cast(static_cast<int>(104));
  m.attr("ACTION_MOUSE_WHEEL_DOWN") = py::cast(static_cast<int>(105));
  m.attr("ACTION_MOUSE_DRAG") = py::cast(static_cast<int>(106));
  m.attr("ACTION_MOUSE_MOVE") = py::cast(static_cast<int>(107));
  m.attr("ACTION_MOUSE_LONG_CLICK") = py::cast(static_cast<int>(108));
  m.attr("ACTION_MOUSE_DRAG_END") = py::cast(static_cast<int>(109));
  m.attr("ACTION_MOUSE_END") = py::cast(static_cast<int>(109));
  m.attr("ACTION_BACKSPACE") = py::cast(static_cast<int>(110));
  m.attr("ACTION_SCROLL_UP") = py::cast(static_cast<int>(111));
  m.attr("ACTION_SCROLL_DOWN") = py::cast(static_cast<int>(112));
  m.attr("ACTION_ANALOG_FORWARD") = py::cast(static_cast<int>(113));
  m.attr("ACTION_ANALOG_REWIND") = py::cast(static_cast<int>(114));
  m.attr("ACTION_MOVE_ITEM_UP") = py::cast(static_cast<int>(115));
  m.attr("ACTION_MOVE_ITEM_DOWN") = py::cast(static_cast<int>(116));
  m.attr("ACTION_CONTEXT_MENU") = py::cast(static_cast<int>(117));
  m.attr("ACTION_SHIFT") = py::cast(static_cast<int>(118));
  m.attr("ACTION_SYMBOLS") = py::cast(static_cast<int>(119));
  m.attr("ACTION_CURSOR_LEFT") = py::cast(static_cast<int>(120));
  m.attr("ACTION_CURSOR_RIGHT") = py::cast(static_cast<int>(121));
  m.attr("ACTION_BUILT_IN_FUNCTION") = py::cast(static_cast<int>(122));
  m.attr("ACTION_SHOW_OSD_TIME") = py::cast(static_cast<int>(123));
  m.attr("ACTION_ANALOG_SEEK_FORWARD") = py::cast(static_cast<int>(124));
  m.attr("ACTION_ANALOG_SEEK_BACK") = py::cast(static_cast<int>(125));
  m.attr("ACTION_VIS_PRESET_SHOW") = py::cast(static_cast<int>(126));
  m.attr("ACTION_VIS_PRESET_NEXT") = py::cast(static_cast<int>(128));
  m.attr("ACTION_VIS_PRESET_PREV") = py::cast(static_cast<int>(129));
  m.attr("ACTION_VIS_PRESET_LOCK") = py::cast(static_cast<int>(130));
  m.attr("ACTION_VIS_PRESET_RANDOM") = py::cast(static_cast<int>(131));
  m.attr("ACTION_VIS_RATE_PRESET_PLUS") = py::cast(static_cast<int>(132));
  m.attr("ACTION_VIS_RATE_PRESET_MINUS") = py::cast(static_cast<int>(133));
  m.attr("ACTION_SHOW_VIDEOMENU") = py::cast(static_cast<int>(134));
  m.attr("ACTION_ENTER") = py::cast(static_cast<int>(135));
  m.attr("ACTION_INCREASE_RATING") = py::cast(static_cast<int>(136));
  m.attr("ACTION_DECREASE_RATING") = py::cast(static_cast<int>(137));
  m.attr("ACTION_NEXT_SCENE") = py::cast(static_cast<int>(138));
  m.attr("ACTION_PREV_SCENE") = py::cast(static_cast<int>(139));
  m.attr("ACTION_NEXT_LETTER") = py::cast(static_cast<int>(140));
  m.attr("ACTION_PREV_LETTER") = py::cast(static_cast<int>(141));
  m.attr("ACTION_JUMP_SMS2") = py::cast(static_cast<int>(142));
  m.attr("ACTION_JUMP_SMS3") = py::cast(static_cast<int>(143));
  m.attr("ACTION_JUMP_SMS4") = py::cast(static_cast<int>(144));
  m.attr("ACTION_JUMP_SMS5") = py::cast(static_cast<int>(145));
  m.attr("ACTION_JUMP_SMS6") = py::cast(static_cast<int>(146));
  m.attr("ACTION_JUMP_SMS7") = py::cast(static_cast<int>(147));
  m.attr("ACTION_JUMP_SMS8") = py::cast(static_cast<int>(148));
  m.attr("ACTION_JUMP_SMS9") = py::cast(static_cast<int>(149));
  m.attr("ACTION_FILTER_CLEAR") = py::cast(static_cast<int>(150));
  m.attr("ACTION_FILTER_SMS2") = py::cast(static_cast<int>(151));
  m.attr("ACTION_FILTER_SMS3") = py::cast(static_cast<int>(152));
  m.attr("ACTION_FILTER_SMS4") = py::cast(static_cast<int>(153));
  m.attr("ACTION_FILTER_SMS5") = py::cast(static_cast<int>(154));
  m.attr("ACTION_FILTER_SMS6") = py::cast(static_cast<int>(155));
  m.attr("ACTION_FILTER_SMS7") = py::cast(static_cast<int>(156));
  m.attr("ACTION_FILTER_SMS8") = py::cast(static_cast<int>(157));
  m.attr("ACTION_FILTER_SMS9") = py::cast(static_cast<int>(158));
  m.attr("ACTION_FIRST_PAGE") = py::cast(static_cast<int>(159));
  m.attr("ACTION_LAST_PAGE") = py::cast(static_cast<int>(160));
  m.attr("ACTION_AUDIO_DELAY") = py::cast(static_cast<int>(161));
  m.attr("ACTION_SUBTITLE_DELAY") = py::cast(static_cast<int>(162));
  m.attr("ACTION_MENU") = py::cast(static_cast<int>(163));
  m.attr("ACTION_SET_RATING") = py::cast(static_cast<int>(164));
  m.attr("ACTION_PREV_SUBTITLE") = py::cast(static_cast<int>(165));
  m.attr("ACTION_RECORD") = py::cast(static_cast<int>(170));
  m.attr("ACTION_PASTE") = py::cast(static_cast<int>(180));
  m.attr("ACTION_NEXT_CONTROL") = py::cast(static_cast<int>(181));
  m.attr("ACTION_PREV_CONTROL") = py::cast(static_cast<int>(182));
  m.attr("ACTION_CHANNEL_SWITCH") = py::cast(static_cast<int>(183));
  m.attr("ACTION_CHANNEL_UP") = py::cast(static_cast<int>(184));
  m.attr("ACTION_CHANNEL_DOWN") = py::cast(static_cast<int>(185));
  m.attr("ACTION_NEXT_CHANNELGROUP") = py::cast(static_cast<int>(186));
  m.attr("ACTION_PREVIOUS_CHANNELGROUP") = py::cast(static_cast<int>(187));
  m.attr("ACTION_PVR_PLAY") = py::cast(static_cast<int>(188));
  m.attr("ACTION_PVR_PLAY_TV") = py::cast(static_cast<int>(189));
  m.attr("ACTION_PVR_PLAY_RADIO") = py::cast(static_cast<int>(190));
  m.attr("ACTION_PVR_SHOW_TIMER_RULE") = py::cast(static_cast<int>(191));
  m.attr("ACTION_CHANNEL_NUMBER_SEP") = py::cast(static_cast<int>(192));
  m.attr("ACTION_PVR_ANNOUNCE_REMINDERS") = py::cast(static_cast<int>(193));
  m.attr("ACTION_TOGGLE_FULLSCREEN") = py::cast(static_cast<int>(199));
  m.attr("ACTION_TOGGLE_WATCHED") = py::cast(static_cast<int>(200));
  m.attr("ACTION_SCAN_ITEM") = py::cast(static_cast<int>(201));
  m.attr("ACTION_TOGGLE_DIGITAL_ANALOG") = py::cast(static_cast<int>(202));
  m.attr("ACTION_RELOAD_KEYMAPS") = py::cast(static_cast<int>(203));
  m.attr("ACTION_GUIPROFILE_BEGIN") = py::cast(static_cast<int>(204));
  m.attr("ACTION_TELETEXT_RED") = py::cast(static_cast<int>(215));
  m.attr("ACTION_TELETEXT_GREEN") = py::cast(static_cast<int>(216));
  m.attr("ACTION_TELETEXT_YELLOW") = py::cast(static_cast<int>(217));
  m.attr("ACTION_TELETEXT_BLUE") = py::cast(static_cast<int>(218));
  m.attr("ACTION_INCREASE_PAR") = py::cast(static_cast<int>(219));
  m.attr("ACTION_DECREASE_PAR") = py::cast(static_cast<int>(220));
  m.attr("ACTION_VSHIFT_UP") = py::cast(static_cast<int>(227));
  m.attr("ACTION_VSHIFT_DOWN") = py::cast(static_cast<int>(228));
  m.attr("ACTION_PLAYER_PLAYPAUSE") = py::cast(static_cast<int>(229));
  m.attr("ACTION_SUBTITLE_VSHIFT_UP") = py::cast(static_cast<int>(230));
  m.attr("ACTION_SUBTITLE_VSHIFT_DOWN") = py::cast(static_cast<int>(231));
  m.attr("ACTION_SUBTITLE_ALIGN") = py::cast(static_cast<int>(232));
  m.attr("ACTION_FILTER") = py::cast(static_cast<int>(233));
  m.attr("ACTION_SWITCH_PLAYER") = py::cast(static_cast<int>(234));
  m.attr("ACTION_STEREOMODE_NEXT") = py::cast(static_cast<int>(235));
  m.attr("ACTION_STEREOMODE_PREVIOUS") = py::cast(static_cast<int>(236));
  m.attr("ACTION_STEREOMODE_TOGGLE") = py::cast(static_cast<int>(237));
  m.attr("ACTION_STEREOMODE_SELECT") = py::cast(static_cast<int>(238));
  m.attr("ACTION_STEREOMODE_TOMONO") = py::cast(static_cast<int>(239));
  m.attr("ACTION_STEREOMODE_SET") = py::cast(static_cast<int>(240));
  m.attr("ACTION_SETTINGS_RESET") = py::cast(static_cast<int>(241));
  m.attr("ACTION_SETTINGS_LEVEL_CHANGE") = py::cast(static_cast<int>(242));
  m.attr("ACTION_TRIGGER_OSD") = py::cast(static_cast<int>(243));
  m.attr("ACTION_INPUT_TEXT") = py::cast(static_cast<int>(244));
  m.attr("ACTION_VOLUME_SET") = py::cast(static_cast<int>(245));
  m.attr("ACTION_TOGGLE_COMMSKIP") = py::cast(static_cast<int>(246));
  m.attr("ACTION_BROWSE_SUBTITLE") = py::cast(static_cast<int>(247));
  m.attr("ACTION_PLAYER_RESET") = py::cast(static_cast<int>(248));
  m.attr("ACTION_TOGGLE_FONT") = py::cast(static_cast<int>(249));
  m.attr("ACTION_VIDEO_NEXT_STREAM") = py::cast(static_cast<int>(250));
  m.attr("ACTION_QUEUE_ITEM_NEXT") = py::cast(static_cast<int>(251));
  m.attr("ACTION_HDR_TOGGLE") = py::cast(static_cast<int>(260));
  m.attr("ACTION_CYCLE_TONEMAP_METHOD") = py::cast(static_cast<int>(261));
  m.attr("ACTION_PLAYER_DEBUG_VIDEO") = py::cast(static_cast<int>(262));
  m.attr("ACTION_KEYBOARD_COMPOSING_KEY") = py::cast(static_cast<int>(263));
  m.attr("ACTION_KEYBOARD_COMPOSING_KEY_CANCELLED") = py::cast(static_cast<int>(264));
  m.attr("ACTION_KEYBOARD_COMPOSING_KEY_FINISHED") = py::cast(static_cast<int>(265));
  m.attr("ACTION_PLAYER_INCREASE_TEMPO") = py::cast(static_cast<int>(266));
  m.attr("ACTION_PLAYER_DECREASE_TEMPO") = py::cast(static_cast<int>(267));
  m.attr("ACTION_CHAPTER_OR_SCENE_OR_BIG_STEP_FORWARD") = py::cast(static_cast<int>(268));
  m.attr("ACTION_CHAPTER_OR_SCENE_OR_BIG_STEP_BACK") = py::cast(static_cast<int>(269));
  m.attr("ACTION_DIALOG_SELECT_VIDEO") = py::cast(static_cast<int>(270));
  m.attr("ACTION_DIALOG_SELECT_AUDIO") = py::cast(static_cast<int>(271));
  m.attr("ACTION_DIALOG_SELECT_SUBTITLE") = py::cast(static_cast<int>(272));
  m.attr("ACTION_VOICE_RECOGNIZE") = py::cast(static_cast<int>(300));
  m.attr("ACTION_TOUCH_TAP") = py::cast(static_cast<int>(401));
  m.attr("ACTION_TOUCH_TAP_TEN") = py::cast(static_cast<int>(410));
  m.attr("ACTION_TOUCH_LONGPRESS") = py::cast(static_cast<int>(411));
  m.attr("ACTION_TOUCH_LONGPRESS_TEN") = py::cast(static_cast<int>(420));
  m.attr("ACTION_GESTURE_NOTIFY") = py::cast(static_cast<int>(500));
  m.attr("ACTION_GESTURE_BEGIN") = py::cast(static_cast<int>(501));
  m.attr("ACTION_GESTURE_ZOOM") = py::cast(static_cast<int>(502));
  m.attr("ACTION_GESTURE_ROTATE") = py::cast(static_cast<int>(503));
  m.attr("ACTION_GESTURE_PAN") = py::cast(static_cast<int>(504));
  m.attr("ACTION_GESTURE_ABORT") = py::cast(static_cast<int>(505));
  m.attr("ACTION_GESTURE_SWIPE_LEFT") = py::cast(static_cast<int>(511));
  m.attr("ACTION_GESTURE_SWIPE_LEFT_TEN") = py::cast(static_cast<int>(520));
  m.attr("ACTION_GESTURE_SWIPE_RIGHT") = py::cast(static_cast<int>(521));
  m.attr("ACTION_GESTURE_SWIPE_RIGHT_TEN") = py::cast(static_cast<int>(530));
  m.attr("ACTION_GESTURE_SWIPE_UP") = py::cast(static_cast<int>(531));
  m.attr("ACTION_GESTURE_SWIPE_UP_TEN") = py::cast(static_cast<int>(540));
  m.attr("ACTION_GESTURE_SWIPE_DOWN") = py::cast(static_cast<int>(541));
  m.attr("ACTION_GESTURE_SWIPE_DOWN_TEN") = py::cast(static_cast<int>(550));
  m.attr("ACTION_GESTURE_END") = py::cast(static_cast<int>(599));
  m.attr("ACTION_ANALOG_MOVE_X_LEFT") = py::cast(static_cast<int>(601));
  m.attr("ACTION_ANALOG_MOVE_X_RIGHT") = py::cast(static_cast<int>(602));
  m.attr("ACTION_ANALOG_MOVE_Y_UP") = py::cast(static_cast<int>(603));
  m.attr("ACTION_ANALOG_MOVE_Y_DOWN") = py::cast(static_cast<int>(604));
  m.attr("ACTION_ERROR") = py::cast(static_cast<int>(998));
  m.attr("ACTION_NOOP") = py::cast(static_cast<int>(999));
  m.attr("KEY_BUTTON_A") = py::cast(static_cast<int>(256));
  m.attr("KEY_BUTTON_B") = py::cast(static_cast<int>(257));
  m.attr("KEY_BUTTON_X") = py::cast(static_cast<int>(258));
  m.attr("KEY_BUTTON_Y") = py::cast(static_cast<int>(259));
  m.attr("KEY_BUTTON_BLACK") = py::cast(static_cast<int>(260));
  m.attr("KEY_BUTTON_WHITE") = py::cast(static_cast<int>(261));
  m.attr("KEY_BUTTON_LEFT_TRIGGER") = py::cast(static_cast<int>(262));
  m.attr("KEY_BUTTON_RIGHT_TRIGGER") = py::cast(static_cast<int>(263));
  m.attr("KEY_BUTTON_LEFT_THUMB_STICK") = py::cast(static_cast<int>(264));
  m.attr("KEY_BUTTON_RIGHT_THUMB_STICK") = py::cast(static_cast<int>(265));
  m.attr("KEY_BUTTON_RIGHT_THUMB_STICK_UP") = py::cast(static_cast<int>(266));
  m.attr("KEY_BUTTON_RIGHT_THUMB_STICK_DOWN") = py::cast(static_cast<int>(267));
  m.attr("KEY_BUTTON_RIGHT_THUMB_STICK_LEFT") = py::cast(static_cast<int>(268));
  m.attr("KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT") = py::cast(static_cast<int>(269));
  m.attr("KEY_BUTTON_DPAD_UP") = py::cast(static_cast<int>(270));
  m.attr("KEY_BUTTON_DPAD_DOWN") = py::cast(static_cast<int>(271));
  m.attr("KEY_BUTTON_DPAD_LEFT") = py::cast(static_cast<int>(272));
  m.attr("KEY_BUTTON_DPAD_RIGHT") = py::cast(static_cast<int>(273));
  m.attr("KEY_BUTTON_START") = py::cast(static_cast<int>(274));
  m.attr("KEY_BUTTON_BACK") = py::cast(static_cast<int>(275));
  m.attr("KEY_BUTTON_LEFT_THUMB_BUTTON") = py::cast(static_cast<int>(276));
  m.attr("KEY_BUTTON_RIGHT_THUMB_BUTTON") = py::cast(static_cast<int>(277));
  m.attr("KEY_BUTTON_LEFT_ANALOG_TRIGGER") = py::cast(static_cast<int>(278));
  m.attr("KEY_BUTTON_RIGHT_ANALOG_TRIGGER") = py::cast(static_cast<int>(279));
  m.attr("KEY_BUTTON_LEFT_THUMB_STICK_UP") = py::cast(static_cast<int>(280));
  m.attr("KEY_BUTTON_LEFT_THUMB_STICK_DOWN") = py::cast(static_cast<int>(281));
  m.attr("KEY_BUTTON_LEFT_THUMB_STICK_LEFT") = py::cast(static_cast<int>(282));
  m.attr("KEY_BUTTON_LEFT_THUMB_STICK_RIGHT") = py::cast(static_cast<int>(283));
  m.attr("KEY_VKEY") = py::cast(static_cast<int>(0xF000));
  m.attr("KEY_VKEY_MAX") = py::cast(static_cast<int>(0xF3FF));
  m.attr("KEY_VKEY_MASK") = py::cast(static_cast<int>(0x03FF));
  m.attr("KEY_UNICODE") = py::cast(static_cast<int>(0xFFFE));
  m.attr("KEY_VMOUSE") = py::cast(static_cast<int>(0xEFFF));
  m.attr("KEY_MOUSE_START") = py::cast(static_cast<int>(0xE000));
  m.attr("KEY_MOUSE_CLICK") = py::cast(static_cast<int>(0xE000));
  m.attr("KEY_MOUSE_RIGHTCLICK") = py::cast(static_cast<int>(0xE001));
  m.attr("KEY_MOUSE_MIDDLECLICK") = py::cast(static_cast<int>(0xE002));
  m.attr("KEY_MOUSE_DOUBLE_CLICK") = py::cast(static_cast<int>(0xE010));
  m.attr("KEY_MOUSE_LONG_CLICK") = py::cast(static_cast<int>(0xE020));
  m.attr("KEY_MOUSE_WHEEL_UP") = py::cast(static_cast<int>(0xE101));
  m.attr("KEY_MOUSE_WHEEL_DOWN") = py::cast(static_cast<int>(0xE102));
  m.attr("KEY_MOUSE_MOVE") = py::cast(static_cast<int>(0xE103));
  m.attr("KEY_MOUSE_DRAG") = py::cast(static_cast<int>(0xE104));
  m.attr("KEY_MOUSE_DRAG_START") = py::cast(static_cast<int>(0xE105));
  m.attr("KEY_MOUSE_DRAG_END") = py::cast(static_cast<int>(0xE106));
  m.attr("KEY_MOUSE_RDRAG") = py::cast(static_cast<int>(0xE107));
  m.attr("KEY_MOUSE_RDRAG_START") = py::cast(static_cast<int>(0xE108));
  m.attr("KEY_MOUSE_RDRAG_END") = py::cast(static_cast<int>(0xE109));
  m.attr("KEY_MOUSE_NOOP") = py::cast(static_cast<int>(0xEFFF));
  m.attr("KEY_MOUSE_END") = py::cast(static_cast<int>(0xEFFF));
  m.attr("KEY_APPCOMMAND") = py::cast(static_cast<int>(0xD000));
  m.attr("KEY_INVALID") = py::cast(static_cast<int>(0xFFFF));

  auto listItem = Class<ListItem>(m, "ListItem");
  listItem.def(py::init<const String&, const String&, const String&, bool>(),
               py::arg("label") = XBMCAddon::emptyString,
               py::arg("label2") = XBMCAddon::emptyString, py::arg("path") = XBMCAddon::emptyString,
               py::arg("offscreen") = false, WITH_CONTEXT);
  ConstructInNew(listItem);
  listItem.def("getLabel", &ListItem::getLabel, WITH_CONTEXT);
  listItem.def("getLabel2", &ListItem::getLabel2, WITH_CONTEXT);
  listItem.def("setLabel", &ListItem::setLabel, py::arg("label"), WITH_CONTEXT);
  listItem.def("setLabel2", &ListItem::setLabel2, py::arg("label"), WITH_CONTEXT);
  listItem.def("getDateTime", &ListItem::getDateTime, WITH_CONTEXT);
  listItem.def("setDateTime", &ListItem::setDateTime, py::arg("dateTime"), WITH_CONTEXT);
  listItem.def("setArt", &ListItem::setArt, py::arg("dictionary"), WITH_CONTEXT);
  listItem.def("setIsFolder", &ListItem::setIsFolder, py::arg("isFolder"), WITH_CONTEXT);
  listItem.def("setUniqueIDs", &ListItem::setUniqueIDs, py::arg("dictionary"),
               py::arg("defaultrating") = "", WITH_CONTEXT);
  listItem.def("setRating", &ListItem::setRating, py::arg("type"), py::arg("rating"),
               py::arg("votes") = 0, py::arg("defaultt") = false, WITH_CONTEXT);
  listItem.def("addSeason", &ListItem::addSeason, py::arg("number"), py::arg("name") = "",
               WITH_CONTEXT);
  listItem.def("getArt", &ListItem::getArt, py::arg("key"), WITH_CONTEXT);
  listItem.def("isFolder", &ListItem::isFolder, WITH_CONTEXT);
  listItem.def("getUniqueID", &ListItem::getUniqueID, py::arg("key"), WITH_CONTEXT);
  listItem.def("getRating", &ListItem::getRating, py::arg("key"), WITH_CONTEXT);
  listItem.def("getVotes", &ListItem::getVotes, py::arg("key"), WITH_CONTEXT);
  listItem.def("select", &ListItem::select, py::arg("selected"), WITH_CONTEXT);
  listItem.def("isSelected", &ListItem::isSelected, WITH_CONTEXT);
  listItem.def("setInfo", &ListItem::setInfo, py::arg("type"), py::arg("infoLabels"), WITH_CONTEXT);
  listItem.def("setCast", &ListItem::setCast, py::arg("actors"), WITH_CONTEXT);
  listItem.def("setAvailableFanart", &ListItem::setAvailableFanart, py::arg("images"),
               WITH_CONTEXT);
  listItem.def("addAvailableArtwork", &ListItem::addAvailableArtwork, py::arg("url"),
               py::arg("art_type") = "", py::arg("preview") = "", py::arg("referrer") = "",
               py::arg("season") = -1, WITH_CONTEXT);
  listItem.def("addStreamInfo", &ListItem::addStreamInfo, py::arg("cType"), py::arg("dictionary"),
               WITH_CONTEXT);
  listItem.def("addContextMenuItems", &ListItem::addContextMenuItems, py::arg("items"),
               py::arg("replaceItems") = false, WITH_CONTEXT);
  listItem.def("setProperty", &ListItem::setProperty, py::arg("key"), py::arg("value"),
               WITH_CONTEXT);
  listItem.def("setProperties", &ListItem::setProperties, py::arg("dictionary"), WITH_CONTEXT);
  listItem.def("getProperty", &ListItem::getProperty, py::arg("key"), WITH_CONTEXT);
  listItem.def("setPath", &ListItem::setPath, py::arg("path"), WITH_CONTEXT);
  listItem.def("setMimeType", &ListItem::setMimeType, py::arg("mimetype"), WITH_CONTEXT);
  listItem.def("setContentLookup", &ListItem::setContentLookup, py::arg("enable"), WITH_CONTEXT);
  listItem.def("setFileTitle", &ListItem::setFileTitle, py::arg("title"), WITH_CONTEXT);
  listItem.def("setCount", &ListItem::setCount, py::arg("count"), WITH_CONTEXT);
  listItem.def("setSize", &ListItem::setSize, py::arg("size"), WITH_CONTEXT);
  listItem.def("setOverlay", &ListItem::setOverlay, py::arg("overlay"), WITH_CONTEXT);
  listItem.def("setSubtitles", &ListItem::setSubtitles, py::arg("subtitleFiles"), WITH_CONTEXT);
  listItem.def("getPath", &ListItem::getPath, WITH_CONTEXT);
  listItem.def("getVideoInfoTag", &ListItem::getVideoInfoTag,
               py::return_value_policy::take_ownership, py::keep_alive<0, 1>(), WITH_CONTEXT);
  listItem.def("getMusicInfoTag", &ListItem::getMusicInfoTag,
               py::return_value_policy::take_ownership, py::keep_alive<0, 1>(), WITH_CONTEXT);
  listItem.def("getPictureInfoTag", &ListItem::getPictureInfoTag,
               py::return_value_policy::take_ownership, py::keep_alive<0, 1>(), WITH_CONTEXT);
  listItem.def("getGameInfoTag", &ListItem::getGameInfoTag, py::return_value_policy::take_ownership,
               py::keep_alive<0, 1>(), WITH_CONTEXT);

  auto control = Class<Control>(m, "Control");
  control.def("canAcceptMessages", &Control::canAcceptMessages, py::arg("actionId"), WITH_CONTEXT);
  control.def("getId", &Control::getId, WITH_CONTEXT);
  control.def("__eq__", &Control::operator==, py::arg("other"), py::is_operator(), WITH_CONTEXT);
  control.def("__gt__", &Control::operator>, py::arg("other"), py::is_operator(), WITH_CONTEXT);
  control.def("__lt__", &Control::operator<, py::arg("other"), py::is_operator(), WITH_CONTEXT);
  control.attr("__hash__") = py::module_::import("builtins").attr("object").attr("__hash__");
  control.def("getPosition", &Control::getPosition, WITH_CONTEXT);
  control.def("getX", &Control::getX, WITH_CONTEXT);
  control.def("getY", &Control::getY, WITH_CONTEXT);
  control.def("getHeight", &Control::getHeight, WITH_CONTEXT);
  control.def("getWidth", &Control::getWidth, WITH_CONTEXT);
  control.def("setEnabled", &Control::setEnabled, py::arg("enabled"), WITH_CONTEXT);
  control.def("setVisible", &Control::setVisible, py::arg("visible"), WITH_CONTEXT);
  control.def("isVisible", &Control::isVisible, WITH_CONTEXT);
  control.def("setVisibleCondition", &Control::setVisibleCondition, py::arg("visible"),
              py::arg("allowHiddenFocus") = false, WITH_CONTEXT);
  control.def("setEnableCondition", &Control::setEnableCondition, py::arg("enable"), WITH_CONTEXT);
  control.def("setAnimations", &Control::setAnimations, py::arg("eventAttr"), WITH_CONTEXT);
  control.def("setPosition", &Control::setPosition, py::arg("x"), py::arg("y"), WITH_CONTEXT);
  control.def("setWidth", &Control::setWidth, py::arg("width"), WITH_CONTEXT);
  control.def("setHeight", &Control::setHeight, py::arg("height"), WITH_CONTEXT);
  control.def("setNavigation", &Control::setNavigation, py::arg("up"), py::arg("down"),
              py::arg("left"), py::arg("right"), WITH_CONTEXT);
  control.def("controlUp", &Control::controlUp, py::arg("up"), WITH_CONTEXT);
  control.def("controlDown", &Control::controlDown, py::arg("control"), WITH_CONTEXT);
  control.def("controlLeft", &Control::controlLeft, py::arg("control"), WITH_CONTEXT);
  control.def("controlRight", &Control::controlRight, py::arg("control"), WITH_CONTEXT);

  auto controlSpin = Class<ControlSpin, Control>(m, "ControlSpin");
  controlSpin.def("setTextures", &ControlSpin::setTextures, py::arg("up"), py::arg("down"),
                  py::arg("upFocus"), py::arg("downFocus"), py::arg("upDisabled"),
                  py::arg("downDisabled"), WITH_CONTEXT);

  auto controlLabel = Class<ControlLabel, Control>(m, "ControlLabel");
  controlLabel.def(py::init<long, long, long, long, const String&, const char*, const char*,
                            const char*, long, bool, long>(),
                   py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"),
                   py::arg("label"), py::arg("font") = py::none(),
                   py::arg("textColor") = py::none(), py::arg("disabledColor") = py::none(),
                   py::arg("alignment") = XBFONT_LEFT, py::arg("hasPath") = false,
                   py::arg("angle") = 0, WITH_CONTEXT);
  ConstructInNew(controlLabel);
  controlLabel.def("getLabel", &ControlLabel::getLabel, WITH_CONTEXT);
  controlLabel.def("setLabel", &ControlLabel::setLabel, py::arg("label") = XBMCAddon::emptyString,
                   py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                   py::arg("disabledColor") = py::none(), py::arg("shadowColor") = py::none(),
                   py::arg("focusedColor") = py::none(), py::arg("label2") = XBMCAddon::emptyString,
                   WITH_CONTEXT);

  auto controlEdit = Class<ControlEdit, Control>(m, "ControlEdit");
  controlEdit.def(py::init<long, long, long, long, const String&, const char*, const char*,
                           const char*, long, const char*, const char*>(),
                  py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"), py::arg("label"),
                  py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                  py::arg("disabledColor") = py::none(), py::arg("_alignment") = XBFONT_LEFT,
                  py::arg("focusTexture") = py::none(), py::arg("noFocusTexture") = py::none(),
                  WITH_CONTEXT);
  ConstructInNew(controlEdit);
  controlEdit.def("setLabel", &ControlEdit::setLabel, py::arg("label") = XBMCAddon::emptyString,
                  py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                  py::arg("disabledColor") = py::none(), py::arg("shadowColor") = py::none(),
                  py::arg("focusedColor") = py::none(), py::arg("label2") = XBMCAddon::emptyString,
                  WITH_CONTEXT);
  controlEdit.def("getLabel", &ControlEdit::getLabel, WITH_CONTEXT);
  controlEdit.def("setText", &ControlEdit::setText, py::arg("text"), WITH_CONTEXT);
  controlEdit.def("getText", &ControlEdit::getText, WITH_CONTEXT);
  controlEdit.def("setType", &ControlEdit::setType, py::arg("type"), py::arg("heading"),
                  WITH_CONTEXT);

  auto controlList = Class<ControlList, Control>(m, "ControlList");
  controlList.def(py::init<long, long, long, long, const char*, const char*, const char*,
                           const char*, const char*, long, long, long, long, long, long, long>(),
                  py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"),
                  py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                  py::arg("buttonTexture") = py::none(), py::arg("buttonFocusTexture") = py::none(),
                  py::arg("selectedColor") = py::none(), py::arg("_imageWidth") = 10,
                  py::arg("_imageHeight") = 10, py::arg("_itemTextXOffset") = 10,
                  py::arg("_itemTextYOffset") = 2, py::arg("_itemHeight") = 27,
                  py::arg("_space") = 2, py::arg("_alignmentY") = XBFONT_CENTER_Y, WITH_CONTEXT);
  ConstructInNew(controlList);
  controlList.def("addItem", &ControlList::addItem, py::arg("item"), py::arg("sendMessage") = true,
                  WITH_CONTEXT);
  controlList.def("addItems", &ControlList::addItems, py::arg("items"), WITH_CONTEXT);
  controlList.def("selectItem", &ControlList::selectItem, py::arg("item"), WITH_CONTEXT);
  controlList.def("removeItem", &ControlList::removeItem, py::arg("index"), WITH_CONTEXT);
  controlList.def("reset", &ControlList::reset, WITH_CONTEXT);
  controlList.def("getSpinControl", &ControlList::getSpinControl,
                  py::return_value_policy::take_ownership, WITH_CONTEXT);
  controlList.def("getSelectedPosition", &ControlList::getSelectedPosition, WITH_CONTEXT);
  controlList.def("getSelectedItem", &ControlList::getSelectedItem,
                  py::return_value_policy::take_ownership, WITH_CONTEXT);
  controlList.def("setImageDimensions", &ControlList::setImageDimensions, py::arg("imageWidth"),
                  py::arg("imageHeight"), WITH_CONTEXT);
  controlList.def("setItemHeight", &ControlList::setItemHeight, py::arg("height"), WITH_CONTEXT);
  controlList.def("setSpace", &ControlList::setSpace, py::arg("space"), WITH_CONTEXT);
  controlList.def("setPageControlVisible", &ControlList::setPageControlVisible, py::arg("visible"),
                  WITH_CONTEXT);
  controlList.def("size", &ControlList::size, WITH_CONTEXT);
  controlList.def("getItemHeight", &ControlList::getItemHeight, WITH_CONTEXT);
  controlList.def("getSpace", &ControlList::getSpace, WITH_CONTEXT);
  controlList.def("getListItem", &ControlList::getListItem,
                  py::return_value_policy::take_ownership, py::arg("index"), WITH_CONTEXT);
  controlList.def("setStaticContent", &ControlList::setStaticContent, py::arg("items"),
                  WITH_CONTEXT);

  auto controlFadeLabel = Class<ControlFadeLabel, Control>(m, "ControlFadeLabel");
  controlFadeLabel.def(py::init<long, long, long, long, const char*, const char*, long>(),
                       py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"),
                       py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                       py::arg("_alignment") = XBFONT_LEFT, WITH_CONTEXT);
  ConstructInNew(controlFadeLabel);
  controlFadeLabel.def("addLabel", &ControlFadeLabel::addLabel, py::arg("label"), WITH_CONTEXT);
  controlFadeLabel.def("setScrolling", &ControlFadeLabel::setScrolling, py::arg("scroll"),
                       WITH_CONTEXT);
  controlFadeLabel.def("reset", &ControlFadeLabel::reset, WITH_CONTEXT);

  auto controlTextBox = Class<ControlTextBox, Control>(m, "ControlTextBox");
  controlTextBox.def(py::init<long, long, long, long, const char*, const char*>(), py::arg("x"),
                     py::arg("y"), py::arg("width"), py::arg("height"),
                     py::arg("font") = py::none(), py::arg("textColor") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlTextBox);
  controlTextBox.def("setText", &ControlTextBox::setText, py::arg("text"), WITH_CONTEXT);
  controlTextBox.def("getText", &ControlTextBox::getText, WITH_CONTEXT);
  controlTextBox.def("reset", &ControlTextBox::reset, WITH_CONTEXT);
  controlTextBox.def("scroll", &ControlTextBox::scroll, py::arg("id"), WITH_CONTEXT);
  controlTextBox.def("autoScroll", &ControlTextBox::autoScroll, py::arg("delay"), py::arg("time"),
                     py::arg("repeat"), WITH_CONTEXT);

  auto controlImage = Class<ControlImage, Control>(m, "ControlImage");
  controlImage.def(py::init<long, long, long, long, const char*, long, const char*>(), py::arg("x"),
                   py::arg("y"), py::arg("width"), py::arg("height"), py::arg("filename"),
                   py::arg("aspectRatio") = 0, py::arg("colorDiffuse") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlImage);
  controlImage.def("setImage", &ControlImage::setImage, py::arg("imageFilename"),
                   py::arg("useCache") = true, WITH_CONTEXT);
  controlImage.def("setColorDiffuse", &ControlImage::setColorDiffuse, py::arg("hexString"),
                   WITH_CONTEXT);

  auto controlProgress = Class<ControlProgress, Control>(m, "ControlProgress");
  controlProgress.def(py::init<long, long, long, long, const char*, const char*, const char*,
                               const char*, const char*>(),
                      py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"),
                      py::arg("texturebg") = py::none(), py::arg("textureleft") = py::none(),
                      py::arg("texturemid") = py::none(), py::arg("textureright") = py::none(),
                      py::arg("textureoverlay") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlProgress);
  controlProgress.def("setPercent", &ControlProgress::setPercent, py::arg("pct"), WITH_CONTEXT);
  controlProgress.def("getPercent", &ControlProgress::getPercent, WITH_CONTEXT);

  auto controlButton = Class<ControlButton, Control>(m, "ControlButton");
  controlButton.def(
      py::init<long, long, long, long, const String&, const char*, const char*, long, long, long,
               const char*, const char*, const char*, long, const char*, const char*>(),
      py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"), py::arg("label"),
      py::arg("focusTexture") = py::none(), py::arg("noFocusTexture") = py::none(),
      py::arg("textOffsetX") = 10, py::arg("textOffsetY") = 2,
      py::arg("alignment") = (XBFONT_LEFT | XBFONT_CENTER_Y), py::arg("font") = py::none(),
      py::arg("textColor") = py::none(), py::arg("disabledColor") = py::none(),
      py::arg("angle") = 0, py::arg("shadowColor") = py::none(),
      py::arg("focusedColor") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlButton);
  controlButton.def("setLabel", &ControlButton::setLabel, py::arg("label") = XBMCAddon::emptyString,
                    py::arg("font") = py::none(), py::arg("textColor") = py::none(),
                    py::arg("disabledColor") = py::none(), py::arg("shadowColor") = py::none(),
                    py::arg("focusedColor") = py::none(),
                    py::arg("label2") = XBMCAddon::emptyString, WITH_CONTEXT);
  controlButton.def("setDisabledColor", &ControlButton::setDisabledColor, py::arg("color"),
                    WITH_CONTEXT);
  controlButton.def("getLabel", &ControlButton::getLabel, WITH_CONTEXT);
  controlButton.def("getLabel2", &ControlButton::getLabel2, WITH_CONTEXT);

  auto controlGroup = Class<ControlGroup, Control>(m, "ControlGroup");
  controlGroup.def(py::init<long, long, long, long>(), py::arg("x"), py::arg("y"), py::arg("width"),
                   py::arg("height"), WITH_CONTEXT);
  ConstructInNew(controlGroup);

  auto controlVideoWindow = Class<ControlVideoWindow, Control>(m, "ControlVideoWindow");
  controlVideoWindow.def(py::init<long, long, long, long>(), py::arg("x"), py::arg("y"),
                         py::arg("width"), py::arg("height"), WITH_CONTEXT);
  ConstructInNew(controlVideoWindow);

  auto controlRadioButton = Class<ControlRadioButton, Control>(m, "ControlRadioButton");
  controlRadioButton.def(
      py::init<long, long, long, long, const String&, const char*, const char*, const char*,
               const char*, const char*, const char*, long, long, long, const char*, const char*,
               const char*, long, const char*, const char*, const char*, const char*>(),
      py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"), py::arg("label"),
      py::arg("focusOnTexture") = py::none(), py::arg("noFocusOnTexture") = py::none(),
      py::arg("focusOffTexture") = py::none(), py::arg("noFocusOffTexture") = py::none(),
      py::arg("focusTexture") = py::none(), py::arg("noFocusTexture") = py::none(),
      py::arg("textOffsetX") = 10, py::arg("textOffsetY") = 2,
      py::arg("_alignment") = (XBFONT_LEFT | XBFONT_CENTER_Y), py::arg("font") = py::none(),
      py::arg("textColor") = py::none(), py::arg("disabledColor") = py::none(),
      py::arg("angle") = 0, py::arg("shadowColor") = py::none(),
      py::arg("focusedColor") = py::none(), py::arg("disabledOnTexture") = py::none(),
      py::arg("disabledOffTexture") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlRadioButton);
  controlRadioButton.def("setSelected", &ControlRadioButton::setSelected, py::arg("selected"),
                         WITH_CONTEXT);
  controlRadioButton.def("isSelected", &ControlRadioButton::isSelected, WITH_CONTEXT);
  controlRadioButton.def("setLabel", &ControlRadioButton::setLabel,
                         py::arg("label") = XBMCAddon::emptyString, py::arg("font") = py::none(),
                         py::arg("textColor") = py::none(), py::arg("disabledColor") = py::none(),
                         py::arg("shadowColor") = py::none(), py::arg("focusedColor") = py::none(),
                         py::arg("label2") = XBMCAddon::emptyString, WITH_CONTEXT);
  controlRadioButton.def("setRadioDimension", &ControlRadioButton::setRadioDimension, py::arg("x"),
                         py::arg("y"), py::arg("width"), py::arg("height"), WITH_CONTEXT);

  auto controlSlider = Class<ControlSlider, Control>(m, "ControlSlider");
  controlSlider.def(py::init<long, long, long, long, const char*, const char*, const char*, int,
                             const char*, const char*>(),
                    py::arg("x"), py::arg("y"), py::arg("width"), py::arg("height"),
                    py::arg("textureback") = py::none(), py::arg("texture") = py::none(),
                    py::arg("texturefocus") = py::none(), py::arg("orientation") = 1,
                    py::arg("texturebackdisabled") = py::none(),
                    py::arg("texturedisabled") = py::none(), WITH_CONTEXT);
  ConstructInNew(controlSlider);
  controlSlider.def("getPercent", &ControlSlider::getPercent, WITH_CONTEXT);
  controlSlider.def("setPercent", &ControlSlider::setPercent, py::arg("pct"), WITH_CONTEXT);
  controlSlider.def("getInt", &ControlSlider::getInt, WITH_CONTEXT);
  controlSlider.def("setInt", &ControlSlider::setInt, py::arg("value"), py::arg("min"),
                    py::arg("delta"), py::arg("max"), WITH_CONTEXT);
  controlSlider.def("getFloat", &ControlSlider::getFloat, WITH_CONTEXT);
  controlSlider.def("setFloat", &ControlSlider::setFloat, py::arg("value"), py::arg("min"),
                    py::arg("delta"), py::arg("max"), WITH_CONTEXT);

  auto dialog = Class<Dialog>(m, "Dialog");
  dialog.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(dialog);
  dialog.def("yesno", &Dialog::yesno, py::arg("heading"), py::arg("message"),
             py::arg("nolabel") = XBMCAddon::emptyString,
             py::arg("yeslabel") = XBMCAddon::emptyString, py::arg("autoclose") = 0,
             py::arg("defaultbutton") = CONTROL_NO_BUTTON, WITH_CONTEXT);
  dialog.def("yesnocustom", &Dialog::yesnocustom, py::arg("heading"), py::arg("message"),
             py::arg("customlabel"), py::arg("nolabel") = XBMCAddon::emptyString,
             py::arg("yeslabel") = XBMCAddon::emptyString, py::arg("autoclose") = 0,
             py::arg("defaultbutton") = CONTROL_NO_BUTTON, WITH_CONTEXT);
  dialog.def("info", &Dialog::info, py::arg("item"), WITH_CONTEXT);
  dialog.def("select", &Dialog::select, py::arg("heading"), py::arg("list"),
             py::arg("autoclose") = 0, py::arg("preselect") = -1, py::arg("useDetails") = false,
             WITH_CONTEXT);
  dialog.def("contextmenu", &Dialog::contextmenu, py::arg("list"), WITH_CONTEXT);
  dialog.def(
      "multiselect",
      [](Dialog& self, const String& heading,
         const std::vector<Alternative<String, const ListItem*>>& options, int autoclose,
         const std::vector<int>& preselect, bool useDetails)
      {
        auto result = self.multiselect(heading, options, autoclose, preselect, useDetails);
        return result ? py::cast(*result) : py::none();
      },
      py::arg("heading"), py::arg("options"), py::arg("autoclose") = 0,
      py::arg("preselect") = std::vector<int>(), py::arg("useDetails") = false, WITH_CONTEXT);
  dialog.def("ok", &Dialog::ok, py::arg("heading"), py::arg("message"), WITH_CONTEXT);
  dialog.def("textviewer", &Dialog::textviewer, py::arg("heading"), py::arg("text"),
             py::arg("usemono") = false, WITH_CONTEXT);
  dialog.def("browse", &Dialog::browse, py::arg("type"), py::arg("heading"), py::arg("shares"),
             py::arg("mask") = XBMCAddon::emptyString, py::arg("useThumbs") = false,
             py::arg("treatAsFolder") = false, py::arg("defaultt") = XBMCAddon::emptyString,
             py::arg("enableMultiple") = false, WITH_CONTEXT);
  dialog.def("browseSingle", &Dialog::browseSingle, py::arg("type"), py::arg("heading"),
             py::arg("shares"), py::arg("mask") = XBMCAddon::emptyString,
             py::arg("useThumbs") = false, py::arg("treatAsFolder") = false,
             py::arg("defaultt") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialog.def("browseMultiple", &Dialog::browseMultiple, py::arg("type"), py::arg("heading"),
             py::arg("shares"), py::arg("mask") = XBMCAddon::emptyString,
             py::arg("useThumbs") = false, py::arg("treatAsFolder") = false,
             py::arg("defaultt") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialog.def("numeric", &Dialog::numeric, py::arg("type"), py::arg("heading"),
             py::arg("defaultt") = XBMCAddon::emptyString, py::arg("bHiddenInput") = false,
             WITH_CONTEXT);
  dialog.def("notification", &Dialog::notification, py::arg("heading"), py::arg("message"),
             py::arg("icon") = XBMCAddon::emptyString, py::arg("time") = 0, py::arg("sound") = true,
             WITH_CONTEXT);
  dialog.def("input", &Dialog::input, py::arg("heading"),
             py::arg("defaultt") = XBMCAddon::emptyString,
             py::arg("type") = XBMCAddon::xbmcgui::INPUT_ALPHANUM, py::arg("option") = 0,
             py::arg("autoclose") = 0, WITH_CONTEXT);
  dialog.def("colorpicker", &Dialog::colorpicker, py::arg("heading"),
             py::arg("selectedcolor") = XBMCAddon::emptyString,
             py::arg("colorfile") = XBMCAddon::emptyString,
             py::arg("colorlist") = std::vector<XBMCAddon::xbmcgui::ListItem const*>(),
             WITH_CONTEXT);

  auto dialogProgress = Class<DialogProgress>(m, "DialogProgress");
  dialogProgress.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(dialogProgress);
  dialogProgress.def("create", &DialogProgress::create, py::arg("heading"),
                     py::arg("message") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialogProgress.def("update", &DialogProgress::update, py::arg("percent"),
                     py::arg("message") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialogProgress.def("close", &DialogProgress::close, WITH_CONTEXT);
  dialogProgress.def("iscanceled", &DialogProgress::iscanceled, WITH_CONTEXT);

  auto dialogProgressBG = Class<DialogProgressBG>(m, "DialogProgressBG");
  dialogProgressBG.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(dialogProgressBG);
  dialogProgressBG.def("create", &DialogProgressBG::create, py::arg("heading"),
                       py::arg("message") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialogProgressBG.def("update", &DialogProgressBG::update, py::arg("percent") = 0,
                       py::arg("heading") = XBMCAddon::emptyString,
                       py::arg("message") = XBMCAddon::emptyString, WITH_CONTEXT);
  dialogProgressBG.def("close", &DialogProgressBG::close, WITH_CONTEXT);
  dialogProgressBG.def("isFinished", &DialogProgressBG::isFinished, WITH_CONTEXT);

  auto action = Class<Action>(m, "Action");
  action.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(action);
  action.def(
      "__eq__", [](const Action& self, py::handle other)
      { return CompareActions(self, other, Py_EQ); }, py::is_operator(), WITH_CONTEXT);
  action.def(
      "__ne__", [](const Action& self, py::handle other)
      { return CompareActions(self, other, Py_NE); }, py::is_operator(), WITH_CONTEXT);
  action.def(
      "__hash__", [](const Action& self) { return py::hash(py::int_(self.id)); }, WITH_CONTEXT);
  action.def("getId", &Action::getId, WITH_CONTEXT);
  action.def("getButtonCode", &Action::getButtonCode, WITH_CONTEXT);
  action.def("getAmount1", &Action::getAmount1, WITH_CONTEXT);
  action.def("getAmount2", &Action::getAmount2, WITH_CONTEXT);

  auto window = Class<Window, PyWindow<Window>>(m, "Window");
  window.def(py::init<int>(), py::arg("existingWindowId") = -1, WITH_CONTEXT);
  ConstructInNew(window);
  window.def(
      "onAction", [](Window& self, Action* action) { self.Window::onAction(action); },
      py::arg("action"), WITH_CONTEXT);
  window.def(
      "onControl", [](Window& self, Control* control) { self.Window::onControl(control); },
      py::arg("control"), WITH_CONTEXT);
  window.def(
      "onClick", [](Window& self, int controlId) { self.Window::onClick(controlId); },
      py::arg("controlId"), WITH_CONTEXT);
  window.def(
      "onDoubleClick", [](Window& self, int controlId) { self.Window::onDoubleClick(controlId); },
      py::arg("controlId"), WITH_CONTEXT);
  window.def(
      "onFocus", [](Window& self, int controlId) { self.Window::onFocus(controlId); },
      py::arg("controlId"), WITH_CONTEXT);
  window.def("onInit", [](Window& self) { self.Window::onInit(); }, WITH_CONTEXT);
  window.def("show", &Window::show, WITH_CONTEXT);
  window.def("setFocus", &Window::setFocus, py::arg("pControl"), WITH_CONTEXT);
  window.def("setFocusId", &Window::setFocusId, py::arg("iControlId"), WITH_CONTEXT);
  window.def("getFocus", &Window::getFocus, WITH_CONTEXT);
  window.def("getFocusId", &Window::getFocusId, WITH_CONTEXT);
  window.def("removeControl", &Window::removeControl, py::arg("pControl"), WITH_CONTEXT);
  window.def("removeControls", &Window::removeControls, py::arg("pControls"), WITH_CONTEXT);
  window.def("getHeight", &Window::getHeight, WITH_CONTEXT);
  window.def("getWidth", &Window::getWidth, WITH_CONTEXT);
  window.def("setProperty", &Window::setProperty, py::arg("key"), py::arg("value"), WITH_CONTEXT);
  window.def("getProperty", &Window::getProperty, py::arg("key"), WITH_CONTEXT);
  window.def("clearProperty", &Window::clearProperty, py::arg("key"), WITH_CONTEXT);
  window.def("clearProperties", &Window::clearProperties, WITH_CONTEXT);
  window.def("close", &Window::close, WITH_CONTEXT);
  window.def("doModal", &Window::doModal, WITH_CONTEXT);
  window.def("addControl", &Window::addControl, py::arg("pControl"), WITH_CONTEXT);
  window.def("addControls", &Window::addControls, py::arg("pControls"), WITH_CONTEXT);
  window.def("getControl", &Window::getControl, py::return_value_policy::take_ownership,
             py::arg("iControlId"), WITH_CONTEXT);

  auto windowDialog = Class<WindowDialog, Window, PyWindow<WindowDialog>>(m, "WindowDialog");
  windowDialog.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(windowDialog);

  auto windowXML = Class<WindowXML, Window, PyWindow<WindowXML>>(m, "WindowXML");
  windowXML.def(py::init<const String&, const String&, const String&, const String&, bool>(),
                py::arg("xmlFilename"), py::arg("scriptPath"), py::arg("defaultSkin") = "Default",
                py::arg("defaultRes") = "720p", py::arg("isMedia") = false, WITH_CONTEXT);
  ConstructInNew(windowXML);
  windowXML.def("addItem", &WindowXML::addItem, py::arg("item"), py::arg("position") = INT_MAX,
                WITH_CONTEXT);
  windowXML.def("addItems", &WindowXML::addItems, py::arg("items"), WITH_CONTEXT);
  windowXML.def("removeItem", &WindowXML::removeItem, py::arg("position"), WITH_CONTEXT);
  windowXML.def("getCurrentListPosition", &WindowXML::getCurrentListPosition, WITH_CONTEXT);
  windowXML.def("setCurrentListPosition", &WindowXML::setCurrentListPosition, py::arg("position"),
                WITH_CONTEXT);
  windowXML.def("getListItem", &WindowXML::getListItem, py::return_value_policy::take_ownership,
                py::arg("position"), WITH_CONTEXT);
  windowXML.def("getListSize", &WindowXML::getListSize, WITH_CONTEXT);
  windowXML.def("clearList", &WindowXML::clearList, WITH_CONTEXT);
  windowXML.def("setContainerProperty", &WindowXML::setContainerProperty, py::arg("strProperty"),
                py::arg("strValue"), WITH_CONTEXT);
  windowXML.def("setContent", &WindowXML::setContent, py::arg("strValue"), WITH_CONTEXT);
  windowXML.def("getCurrentContainerId", &WindowXML::getCurrentContainerId, WITH_CONTEXT);

  auto windowXMLDialog =
      Class<WindowXMLDialog, WindowXML, PyWindow<WindowXMLDialog>>(m, "WindowXMLDialog");
  windowXMLDialog.def(py::init<const String&, const String&, const String&, const String&>(),
                      py::arg("xmlFilename"), py::arg("scriptPath"),
                      py::arg("defaultSkin") = "Default", py::arg("defaultRes") = "720p",
                      WITH_CONTEXT);
  ConstructInNew(windowXMLDialog);
  FinishModule(m);
}

namespace KODI::PYTHON
{
PyObject* WrapListItem(ListItem* value)
{
  py::module_::import("xbmcgui");
  return py::cast(value, py::return_value_policy::take_ownership).release().ptr();
}

} // namespace KODI::PYTHON
