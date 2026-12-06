/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Bindings.h"
#include "interfaces/legacy/InfoTagGame.h"
#include "interfaces/legacy/InfoTagMusic.h"
#include "interfaces/legacy/InfoTagPicture.h"
#include "interfaces/legacy/InfoTagRadioRDS.h"
#include "interfaces/legacy/InfoTagVideo.h"
#include "interfaces/legacy/Keyboard.h"
#include "interfaces/legacy/ListItem.h"
#include "interfaces/legacy/ModuleXbmc.h"
#include "interfaces/legacy/Monitor.h"
#include "interfaces/legacy/PlayList.h"
#include "interfaces/legacy/Player.h"
#include "interfaces/legacy/RenderCapture.h"
#include "language/LanguageTag.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmc;
using namespace KODI::PYTHON;

namespace
{
class PyPlayer : public Player
{
public:
  using Player::Player;
  void onPlayBackStarted() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackStarted"))
      Player::onPlayBackStarted();
  }

  void onAVStarted() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onAVStarted"))
      Player::onAVStarted();
  }

  void onAVChange() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onAVChange"))
      Player::onAVChange();
  }

  void onPlayBackEnded() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackEnded"))
      Player::onPlayBackEnded();
  }

  void onPlayBackStopped() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackStopped"))
      Player::onPlayBackStopped();
  }

  void onPlayBackError() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackError"))
      Player::onPlayBackError();
  }

  void onPlayBackPaused() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackPaused"))
      Player::onPlayBackPaused();
  }

  void onPlayBackResumed() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackResumed"))
      Player::onPlayBackResumed();
  }

  void onQueueNextItem() override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onQueueNextItem"))
      Player::onQueueNextItem();
  }

  void onPlayBackSpeedChanged(int speed) override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackSpeedChanged", speed))
      Player::onPlayBackSpeedChanged(speed);
  }

  void onPlayBackSeek(int time, int seekOffset) override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackSeek", time, seekOffset))
      Player::onPlayBackSeek(time, seekOffset);
  }

  void onPlayBackSeekChapter(int chapter) override
  {
    if (!CallOverride(static_cast<const Player*>(this), "onPlayBackSeekChapter", chapter))
      Player::onPlayBackSeekChapter(chapter);
  }
};

class PyMonitor : public Monitor
{
public:
  using Monitor::Monitor;
  void onSettingsChanged() override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onSettingsChanged"))
      Monitor::onSettingsChanged();
  }

  void onScreensaverActivated() override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onScreensaverActivated"))
      Monitor::onScreensaverActivated();
  }

  void onScreensaverDeactivated() override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onScreensaverDeactivated"))
      Monitor::onScreensaverDeactivated();
  }

  void onDPMSActivated() override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onDPMSActivated"))
      Monitor::onDPMSActivated();
  }

  void onDPMSDeactivated() override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onDPMSDeactivated"))
      Monitor::onDPMSDeactivated();
  }

  void onScanStarted(const String library) override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onScanStarted", library))
      Monitor::onScanStarted(library);
  }

  void onScanFinished(const String library) override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onScanFinished", library))
      Monitor::onScanFinished(library);
  }

  void onCleanStarted(const String library) override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onCleanStarted", library))
      Monitor::onCleanStarted(library);
  }

  void onCleanFinished(const String library) override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onCleanFinished", library))
      Monitor::onCleanFinished(library);
  }

  void onNotification(const String sender, const String method, const String data) override
  {
    if (!CallOverride(static_cast<const Monitor*>(this), "onNotification", sender, method, data))
      Monitor::onNotification(sender, method, data);
  }
};

} // namespace

PYBIND11_MODULE(xbmc, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);

  m.def("log", &xbmc::log, py::arg("msg"), py::arg("level") = lLOGDEBUG, WITH_CONTEXT);
  m.def("shutdown", &xbmc::shutdown, WITH_CONTEXT);
  m.def("restart", &restart, WITH_CONTEXT);
  m.def("executescript", &executescript, py::arg("script"), WITH_CONTEXT);
  m.def("executebuiltin", &executebuiltin, py::arg("function"), py::arg("wait") = false,
        WITH_CONTEXT);
  m.def("executeJSONRPC", &executeJSONRPC, py::arg("jsonrpccommand"), WITH_CONTEXT);
  m.def("sleep", &xbmc::sleep, py::arg("timemillis"), WITH_CONTEXT);
  m.def("getLocalizedString", &getLocalizedString, py::arg("id"), WITH_CONTEXT);
  m.def("getSkinDir", &getSkinDir, WITH_CONTEXT);
  m.def("getLanguage", &getLanguage,
        py::arg("format") = static_cast<int>(KODI::LANGUAGE::CLanguageTag::ENGLISH_NAME),
        py::arg("region") = false, WITH_CONTEXT);
  m.def("getIPAddress", &getIPAddress, WITH_CONTEXT);
  m.def("getDVDState", &getDVDState, WITH_CONTEXT);
  m.def("getFreeMem", &getFreeMem, WITH_CONTEXT);
  m.def("getInfoLabel", &getInfoLabel, py::arg("cLine"), WITH_CONTEXT);
  m.def("getInfoImage", &getInfoImage, py::arg("infotag"), WITH_CONTEXT);
  m.def("getDatabaseName", &getDatabaseName, py::arg("dbType"), WITH_CONTEXT);
  m.def("playSFX", &playSFX, py::arg("filename"), py::arg("useCached") = true, WITH_CONTEXT);
  m.def("stopSFX", &stopSFX, WITH_CONTEXT);
  m.def("enableNavSounds", &enableNavSounds, py::arg("yesNo"), WITH_CONTEXT);
  m.def("getCondVisibility", &getCondVisibility, py::arg("condition"), WITH_CONTEXT);
  m.def("getGlobalIdleTime", &getGlobalIdleTime, WITH_CONTEXT);
  m.def("getDevicePowerStatus", &getDevicePowerStatus,
        py::arg("adapterName") = XBMCAddon::emptyString, WITH_CONTEXT);
  m.def("getCecAdapterNames", &getCecAdapterNames, WITH_CONTEXT);
  m.def("getCacheThumbName", &getCacheThumbName, py::arg("path"), WITH_CONTEXT);
  m.def("getCleanMovieTitle", &getCleanMovieTitle, py::arg("path"),
        py::arg("usefoldername") = false, WITH_CONTEXT);
  m.def("getRegion", &getRegion, py::arg("id"), WITH_CONTEXT);
  m.def("getSupportedMedia", &getSupportedMedia, py::arg("mediaType"), WITH_CONTEXT);
  m.def("skinHasImage", &skinHasImage, py::arg("image"), WITH_CONTEXT);
  m.def("startServer", &startServer, py::arg("iTyp"), py::arg("bStart"), WITH_CONTEXT);
  m.def("audioSuspend", &audioSuspend, WITH_CONTEXT);
  m.def("audioResume", &audioResume, WITH_CONTEXT);
  m.def("getUserAgent", &getUserAgent, WITH_CONTEXT);
  m.def("convertLanguage", &convertLanguage, py::arg("language"), py::arg("format"), WITH_CONTEXT);
  m.attr("SERVER_WEBSERVER") = py::cast(static_cast<int>(getSERVER_WEBSERVER()));
  m.attr("SERVER_AIRPLAYSERVER") = py::cast(static_cast<int>(getSERVER_AIRPLAYSERVER()));
  m.attr("SERVER_UPNPSERVER") = py::cast(static_cast<int>(getSERVER_UPNPSERVER()));
  m.attr("SERVER_UPNPRENDERER") = py::cast(static_cast<int>(getSERVER_UPNPRENDERER()));
  m.attr("SERVER_EVENTSERVER") = py::cast(static_cast<int>(getSERVER_EVENTSERVER()));
  m.attr("SERVER_JSONRPCSERVER") = py::cast(static_cast<int>(getSERVER_JSONRPCSERVER()));
  m.attr("SERVER_ZEROCONF") = py::cast(static_cast<int>(getSERVER_ZEROCONF()));
  m.attr("PLAYLIST_MUSIC") = py::cast(static_cast<int>(getPLAYLIST_MUSIC()));
  m.attr("PLAYLIST_VIDEO") = py::cast(static_cast<int>(getPLAYLIST_VIDEO()));
  m.attr("TRAY_OPEN") = py::cast(static_cast<int>(getTRAY_OPEN()));
  m.attr("DRIVE_NOT_READY") = py::cast(static_cast<int>(getDRIVE_NOT_READY()));
  m.attr("TRAY_CLOSED_NO_MEDIA") = py::cast(static_cast<int>(getTRAY_CLOSED_NO_MEDIA()));
  m.attr("TRAY_CLOSED_MEDIA_PRESENT") = py::cast(static_cast<int>(getTRAY_CLOSED_MEDIA_PRESENT()));
  m.attr("LOGDEBUG") = py::cast(static_cast<int>(getLOGDEBUG()));
  m.attr("LOGINFO") = py::cast(static_cast<int>(getLOGINFO()));
  m.attr("LOGWARNING") = py::cast(static_cast<int>(getLOGWARNING()));
  m.attr("LOGERROR") = py::cast(static_cast<int>(getLOGERROR()));
  m.attr("LOGFATAL") = py::cast(static_cast<int>(getLOGFATAL()));
  m.attr("LOGNONE") = py::cast(static_cast<int>(getLOGNONE()));
  m.attr("ISO_639_1") = py::cast(static_cast<int>(getISO_639_1()));
  m.attr("ISO_639_2") = py::cast(static_cast<int>(getISO_639_2()));
  m.attr("ENGLISH_NAME") = py::cast(static_cast<int>(getENGLISH_NAME()));
  m.attr("ISO_NAME") = py::cast(static_cast<int>(getISO_NAME()));
  m.attr("DEVICE_POWER_NO_ADAPTER") = py::cast(static_cast<int>(getDEVICE_POWER_NO_ADAPTER()));
  m.attr("DEVICE_POWER_ON") = py::cast(static_cast<int>(getDEVICE_POWER_ON()));
  m.attr("DEVICE_POWER_STANDBY") = py::cast(static_cast<int>(getDEVICE_POWER_STANDBY()));
  m.attr("DEVICE_POWER_TRANSITION_TO_ON") =
      py::cast(static_cast<int>(getDEVICE_POWER_TRANSITION_TO_ON()));
  m.attr("DEVICE_POWER_TRANSITION_TO_STANDBY") =
      py::cast(static_cast<int>(getDEVICE_POWER_TRANSITION_TO_STANDBY()));
  m.attr("DEVICE_POWER_UNKNOWN") = py::cast(static_cast<int>(getDEVICE_POWER_UNKNOWN()));

  auto player = Class<Player, PyPlayer>(m, "Player");
  player.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(player);
  player.def(
      "play",
      [](Player& self, const std::optional<PlayParameter>& item, const xbmcgui::ListItem* listitem,
         bool windowed, int startpos)
      { self.play(item ? *item : Player::defaultPlayParameter, listitem, windowed, startpos); },
      py::arg("item") = py::none(), py::arg("listitem") = py::none(), py::arg("windowed") = false,
      py::arg("startpos") = -1, WITH_CONTEXT);
  player.def("stop", &Player::stop, WITH_CONTEXT);
  player.def("pause", &Player::pause, WITH_CONTEXT);
  player.def("playnext", &Player::playnext, WITH_CONTEXT);
  player.def("playprevious", &Player::playprevious, WITH_CONTEXT);
  player.def("playselected", &Player::playselected, py::arg("selected"), WITH_CONTEXT);
  player.def(
      "onPlayBackStarted", [](Player& self) { self.Player::onPlayBackStarted(); }, WITH_CONTEXT);
  player.def("onAVStarted", [](Player& self) { self.Player::onAVStarted(); }, WITH_CONTEXT);
  player.def("onAVChange", [](Player& self) { self.Player::onAVChange(); }, WITH_CONTEXT);
  player.def("onPlayBackEnded", [](Player& self) { self.Player::onPlayBackEnded(); }, WITH_CONTEXT);
  player.def(
      "onPlayBackStopped", [](Player& self) { self.Player::onPlayBackStopped(); }, WITH_CONTEXT);
  player.def("onPlayBackError", [](Player& self) { self.Player::onPlayBackError(); }, WITH_CONTEXT);
  player.def(
      "onPlayBackPaused", [](Player& self) { self.Player::onPlayBackPaused(); }, WITH_CONTEXT);
  player.def(
      "onPlayBackResumed", [](Player& self) { self.Player::onPlayBackResumed(); }, WITH_CONTEXT);
  player.def("onQueueNextItem", [](Player& self) { self.Player::onQueueNextItem(); }, WITH_CONTEXT);
  player.def(
      "onPlayBackSpeedChanged", [](Player& self, int speed)
      { self.Player::onPlayBackSpeedChanged(speed); }, py::arg("speed"), WITH_CONTEXT);
  player.def(
      "onPlayBackSeek",
      [](Player& self, int time, int seekOffset) { self.Player::onPlayBackSeek(time, seekOffset); },
      py::arg("time"), py::arg("seekOffset"), WITH_CONTEXT);
  player.def(
      "onPlayBackSeekChapter", [](Player& self, int chapter)
      { self.Player::onPlayBackSeekChapter(chapter); }, py::arg("chapter"), WITH_CONTEXT);
  player.def("isPlaying", &Player::isPlaying, WITH_CONTEXT);
  player.def("isPlayingAudio", &Player::isPlayingAudio, WITH_CONTEXT);
  player.def("isPlayingVideo", &Player::isPlayingVideo, WITH_CONTEXT);
  player.def("isPlayingRDS", &Player::isPlayingRDS, WITH_CONTEXT);
  player.def("isPlayingGame", &Player::isPlayingGame, WITH_CONTEXT);
  player.def("isExternalPlayer", &Player::isExternalPlayer, WITH_CONTEXT);
  player.def("getPlayingFile", &Player::getPlayingFile, WITH_CONTEXT);
  player.def("getPlayingItem", &Player::getPlayingItem, py::return_value_policy::take_ownership,
             WITH_CONTEXT);
  player.def("getTime", &Player::getTime, WITH_CONTEXT);
  player.def("seekTime", &Player::seekTime, py::arg("seekTime"), WITH_CONTEXT);
  player.def("setSubtitles", &Player::setSubtitles, py::arg("subtitleFile"), WITH_CONTEXT);
  player.def("showSubtitles", &Player::showSubtitles, py::arg("bVisible"), WITH_CONTEXT);
  player.def("getSubtitles", &Player::getSubtitles, WITH_CONTEXT);
  player.def("getAvailableSubtitleStreams", &Player::getAvailableSubtitleStreams, WITH_CONTEXT);
  player.def("setSubtitleStream", &Player::setSubtitleStream, py::arg("iStream"), WITH_CONTEXT);
  player.def("updateInfoTag", &Player::updateInfoTag, py::arg("item"), WITH_CONTEXT);
  player.def("getGameInfoTag", &Player::getGameInfoTag, py::return_value_policy::take_ownership,
             WITH_CONTEXT);
  player.def("getVideoInfoTag", &Player::getVideoInfoTag, py::return_value_policy::take_ownership,
             WITH_CONTEXT);
  player.def("getContentGeometry", &Player::getContentGeometry,
             py::return_value_policy::take_ownership, WITH_CONTEXT);
  player.def("getMusicInfoTag", &Player::getMusicInfoTag, py::return_value_policy::take_ownership,
             WITH_CONTEXT);
  player.def("getRadioRDSInfoTag", &Player::getRadioRDSInfoTag,
             py::return_value_policy::take_ownership, WITH_CONTEXT);
  player.def("getTotalTime", &Player::getTotalTime, WITH_CONTEXT);
  player.def("getAvailableAudioStreams", &Player::getAvailableAudioStreams, WITH_CONTEXT);
  player.def("setAudioStream", &Player::setAudioStream, py::arg("iStream"), WITH_CONTEXT);
  player.def("getAvailableVideoStreams", &Player::getAvailableVideoStreams, WITH_CONTEXT);
  player.def("setVideoStream", &Player::setVideoStream, py::arg("iStream"), WITH_CONTEXT);

  auto renderCapture = Class<RenderCapture>(m, "RenderCapture");
  renderCapture.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(renderCapture);
  renderCapture.def("getWidth", &RenderCapture::getWidth, WITH_CONTEXT);
  renderCapture.def("getHeight", &RenderCapture::getHeight, WITH_CONTEXT);
  renderCapture.def("getAspectRatio", &RenderCapture::getAspectRatio, WITH_CONTEXT);
  renderCapture.def("getImageFormat", &RenderCapture::getImageFormat, WITH_CONTEXT);
  renderCapture.def("getImage", &RenderCapture::getImage, py::arg("msecs") = 0, WITH_CONTEXT);
  renderCapture.def("capture", &RenderCapture::capture, py::arg("width"), py::arg("height"),
                    WITH_CONTEXT);

  auto infoTagGame = Class<InfoTagGame>(m, "InfoTagGame");
  infoTagGame.def(py::init<bool>(), py::arg("offscreen") = false, WITH_CONTEXT);
  ConstructInNew(infoTagGame);
  infoTagGame.def("getTitle", &InfoTagGame::getTitle, WITH_CONTEXT);
  infoTagGame.def("getPlatform", &InfoTagGame::getPlatform, WITH_CONTEXT);
  infoTagGame.def("getGenres", &InfoTagGame::getGenres, WITH_CONTEXT);
  infoTagGame.def("getPublisher", &InfoTagGame::getPublisher, WITH_CONTEXT);
  infoTagGame.def("getDeveloper", &InfoTagGame::getDeveloper, WITH_CONTEXT);
  infoTagGame.def("getOverview", &InfoTagGame::getOverview, WITH_CONTEXT);
  infoTagGame.def("getYear", &InfoTagGame::getYear, WITH_CONTEXT);
  infoTagGame.def("getGameClient", &InfoTagGame::getGameClient, WITH_CONTEXT);
  infoTagGame.def("getOriginalTitle", &InfoTagGame::getOriginalTitle, WITH_CONTEXT);
  infoTagGame.def("getRating", &InfoTagGame::getRating, WITH_CONTEXT);
  infoTagGame.def("getPlayers", &InfoTagGame::getPlayers, WITH_CONTEXT);
  infoTagGame.def("getAgeRating", &InfoTagGame::getAgeRating, WITH_CONTEXT);
  infoTagGame.def("getTrailer", &InfoTagGame::getTrailer, WITH_CONTEXT);
  infoTagGame.def("getTags", &InfoTagGame::getTags, WITH_CONTEXT);
  infoTagGame.def("setTitle", &InfoTagGame::setTitle, py::arg("title"), WITH_CONTEXT);
  infoTagGame.def("setPlatform", &InfoTagGame::setPlatform, py::arg("platform"), WITH_CONTEXT);
  infoTagGame.def("setGenres", &InfoTagGame::setGenres, py::arg("genres"), WITH_CONTEXT);
  infoTagGame.def("setPublisher", &InfoTagGame::setPublisher, py::arg("publisher"), WITH_CONTEXT);
  infoTagGame.def("setDeveloper", &InfoTagGame::setDeveloper, py::arg("developer"), WITH_CONTEXT);
  infoTagGame.def("setOverview", &InfoTagGame::setOverview, py::arg("overview"), WITH_CONTEXT);
  infoTagGame.def("setYear", &InfoTagGame::setYear, py::arg("year"), WITH_CONTEXT);
  infoTagGame.def("setGameClient", &InfoTagGame::setGameClient, py::arg("gameClient"),
                  WITH_CONTEXT);
  infoTagGame.def("setOriginalTitle", &InfoTagGame::setOriginalTitle, py::arg("originalTitle"),
                  WITH_CONTEXT);
  infoTagGame.def("setRating", &InfoTagGame::setRating, py::arg("rating"), WITH_CONTEXT);
  infoTagGame.def("setPlayers", &InfoTagGame::setPlayers, py::arg("players"), WITH_CONTEXT);
  infoTagGame.def("setAgeRating", &InfoTagGame::setAgeRating, py::arg("ageRating"), WITH_CONTEXT);
  infoTagGame.def("setTrailer", &InfoTagGame::setTrailer, py::arg("trailer"), WITH_CONTEXT);
  infoTagGame.def("setTags", &InfoTagGame::setTags, py::arg("tags"), WITH_CONTEXT);

  auto infoTagMusic = Class<InfoTagMusic>(m, "InfoTagMusic");
  infoTagMusic.def(py::init<bool>(), py::arg("offscreen") = false, WITH_CONTEXT);
  ConstructInNew(infoTagMusic);
  infoTagMusic.def("getDbId", &InfoTagMusic::getDbId, WITH_CONTEXT);
  infoTagMusic.def("getURL", &InfoTagMusic::getURL, WITH_CONTEXT);
  infoTagMusic.def("getTitle", &InfoTagMusic::getTitle, WITH_CONTEXT);
  infoTagMusic.def("getMediaType", &InfoTagMusic::getMediaType, WITH_CONTEXT);
  infoTagMusic.def("getArtist", &InfoTagMusic::getArtist, WITH_CONTEXT);
  infoTagMusic.def("getAlbum", &InfoTagMusic::getAlbum, WITH_CONTEXT);
  infoTagMusic.def("getAlbumArtist", &InfoTagMusic::getAlbumArtist, WITH_CONTEXT);
  infoTagMusic.def("getGenre", &InfoTagMusic::getGenre, WITH_CONTEXT);
  infoTagMusic.def("getGenres", &InfoTagMusic::getGenres, WITH_CONTEXT);
  infoTagMusic.def("getDuration", &InfoTagMusic::getDuration, WITH_CONTEXT);
  infoTagMusic.def("getYear", &InfoTagMusic::getYear, WITH_CONTEXT);
  infoTagMusic.def("getRating", &InfoTagMusic::getRating, WITH_CONTEXT);
  infoTagMusic.def("getUserRating", &InfoTagMusic::getUserRating, WITH_CONTEXT);
  infoTagMusic.def("getTrack", &InfoTagMusic::getTrack, WITH_CONTEXT);
  infoTagMusic.def("getDisc", &InfoTagMusic::getDisc, WITH_CONTEXT);
  infoTagMusic.def("getReleaseDate", &InfoTagMusic::getReleaseDate, WITH_CONTEXT);
  infoTagMusic.def("getListeners", &InfoTagMusic::getListeners, WITH_CONTEXT);
  infoTagMusic.def("getPlayCount", &InfoTagMusic::getPlayCount, WITH_CONTEXT);
  infoTagMusic.def("getLastPlayed", &InfoTagMusic::getLastPlayed, WITH_CONTEXT);
  infoTagMusic.def("getLastPlayedAsW3C", &InfoTagMusic::getLastPlayedAsW3C, WITH_CONTEXT);
  infoTagMusic.def("getComment", &InfoTagMusic::getComment, WITH_CONTEXT);
  infoTagMusic.def("getLyrics", &InfoTagMusic::getLyrics, WITH_CONTEXT);
  infoTagMusic.def("getMusicBrainzTrackID", &InfoTagMusic::getMusicBrainzTrackID, WITH_CONTEXT);
  infoTagMusic.def("getMusicBrainzArtistID", &InfoTagMusic::getMusicBrainzArtistID, WITH_CONTEXT);
  infoTagMusic.def("getMusicBrainzAlbumID", &InfoTagMusic::getMusicBrainzAlbumID, WITH_CONTEXT);
  infoTagMusic.def("getMusicBrainzReleaseGroupID", &InfoTagMusic::getMusicBrainzReleaseGroupID,
                   WITH_CONTEXT);
  infoTagMusic.def("getMusicBrainzAlbumArtistID", &InfoTagMusic::getMusicBrainzAlbumArtistID,
                   WITH_CONTEXT);
  infoTagMusic.def("getSongVideoURL", &InfoTagMusic::getSongVideoURL, WITH_CONTEXT);
  infoTagMusic.def("setDbId", &InfoTagMusic::setDbId, py::arg("dbId"), py::arg("type"),
                   WITH_CONTEXT);
  infoTagMusic.def("setURL", &InfoTagMusic::setURL, py::arg("url"), WITH_CONTEXT);
  infoTagMusic.def("setMediaType", &InfoTagMusic::setMediaType, py::arg("mediaType"), WITH_CONTEXT);
  infoTagMusic.def("setTrack", &InfoTagMusic::setTrack, py::arg("track"), WITH_CONTEXT);
  infoTagMusic.def("setDisc", &InfoTagMusic::setDisc, py::arg("disc"), WITH_CONTEXT);
  infoTagMusic.def("setDuration", &InfoTagMusic::setDuration, py::arg("duration"), WITH_CONTEXT);
  infoTagMusic.def("setYear", &InfoTagMusic::setYear, py::arg("year"), WITH_CONTEXT);
  infoTagMusic.def("setReleaseDate", &InfoTagMusic::setReleaseDate, py::arg("releaseDate"),
                   WITH_CONTEXT);
  infoTagMusic.def("setListeners", &InfoTagMusic::setListeners, py::arg("listeners"), WITH_CONTEXT);
  infoTagMusic.def("setPlayCount", &InfoTagMusic::setPlayCount, py::arg("playcount"), WITH_CONTEXT);
  infoTagMusic.def("setGenres", &InfoTagMusic::setGenres, py::arg("genres"), WITH_CONTEXT);
  infoTagMusic.def("setAlbum", &InfoTagMusic::setAlbum, py::arg("album"), WITH_CONTEXT);
  infoTagMusic.def("setArtist", &InfoTagMusic::setArtist, py::arg("artist"), WITH_CONTEXT);
  infoTagMusic.def("setAlbumArtist", &InfoTagMusic::setAlbumArtist, py::arg("albumArtist"),
                   WITH_CONTEXT);
  infoTagMusic.def("setTitle", &InfoTagMusic::setTitle, py::arg("title"), WITH_CONTEXT);
  infoTagMusic.def("setRating", &InfoTagMusic::setRating, py::arg("rating"), WITH_CONTEXT);
  infoTagMusic.def("setUserRating", &InfoTagMusic::setUserRating, py::arg("userrating"),
                   WITH_CONTEXT);
  infoTagMusic.def("setLyrics", &InfoTagMusic::setLyrics, py::arg("lyrics"), WITH_CONTEXT);
  infoTagMusic.def("setLastPlayed", &InfoTagMusic::setLastPlayed, py::arg("lastPlayed"),
                   WITH_CONTEXT);
  infoTagMusic.def("setMusicBrainzTrackID", &InfoTagMusic::setMusicBrainzTrackID,
                   py::arg("musicBrainzTrackID"), WITH_CONTEXT);
  infoTagMusic.def("setMusicBrainzArtistID", &InfoTagMusic::setMusicBrainzArtistID,
                   py::arg("musicBrainzArtistID"), WITH_CONTEXT);
  infoTagMusic.def("setMusicBrainzAlbumID", &InfoTagMusic::setMusicBrainzAlbumID,
                   py::arg("musicBrainzAlbumID"), WITH_CONTEXT);
  infoTagMusic.def("setMusicBrainzReleaseGroupID", &InfoTagMusic::setMusicBrainzReleaseGroupID,
                   py::arg("musicBrainzReleaseGroupID"), WITH_CONTEXT);
  infoTagMusic.def("setMusicBrainzAlbumArtistID", &InfoTagMusic::setMusicBrainzAlbumArtistID,
                   py::arg("musicBrainzAlbumArtistID"), WITH_CONTEXT);
  infoTagMusic.def("setComment", &InfoTagMusic::setComment, py::arg("comment"), WITH_CONTEXT);
  infoTagMusic.def("setSongVideoURL", &InfoTagMusic::setSongVideoURL, py::arg("songVideoURL"),
                   WITH_CONTEXT);

  auto infoTagPicture = Class<InfoTagPicture>(m, "InfoTagPicture");
  infoTagPicture.def(py::init<bool>(), py::arg("offscreen") = false, WITH_CONTEXT);
  ConstructInNew(infoTagPicture);
  infoTagPicture.def("getResolution", &InfoTagPicture::getResolution, WITH_CONTEXT);
  infoTagPicture.def("getDateTimeTaken", &InfoTagPicture::getDateTimeTaken, WITH_CONTEXT);
  infoTagPicture.def("setResolution", &InfoTagPicture::setResolution, py::arg("width"),
                     py::arg("height"), WITH_CONTEXT);
  infoTagPicture.def("setDateTimeTaken", &InfoTagPicture::setDateTimeTaken,
                     py::arg("datetimetaken"), WITH_CONTEXT);

  auto infoTagRadioRDS = Class<InfoTagRadioRDS>(m, "InfoTagRadioRDS");
  infoTagRadioRDS.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(infoTagRadioRDS);
  infoTagRadioRDS.def("getTitle", &InfoTagRadioRDS::getTitle, WITH_CONTEXT);
  infoTagRadioRDS.def("getBand", &InfoTagRadioRDS::getBand, WITH_CONTEXT);
  infoTagRadioRDS.def("getArtist", &InfoTagRadioRDS::getArtist, WITH_CONTEXT);
  infoTagRadioRDS.def("getComposer", &InfoTagRadioRDS::getComposer, WITH_CONTEXT);
  infoTagRadioRDS.def("getConductor", &InfoTagRadioRDS::getConductor, WITH_CONTEXT);
  infoTagRadioRDS.def("getAlbum", &InfoTagRadioRDS::getAlbum, WITH_CONTEXT);
  infoTagRadioRDS.def("getComment", &InfoTagRadioRDS::getComment, WITH_CONTEXT);
  infoTagRadioRDS.def("getAlbumTrackNumber", &InfoTagRadioRDS::getAlbumTrackNumber, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoNews", &InfoTagRadioRDS::getInfoNews, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoNewsLocal", &InfoTagRadioRDS::getInfoNewsLocal, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoSport", &InfoTagRadioRDS::getInfoSport, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoStock", &InfoTagRadioRDS::getInfoStock, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoWeather", &InfoTagRadioRDS::getInfoWeather, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoHoroscope", &InfoTagRadioRDS::getInfoHoroscope, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoCinema", &InfoTagRadioRDS::getInfoCinema, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoLottery", &InfoTagRadioRDS::getInfoLottery, WITH_CONTEXT);
  infoTagRadioRDS.def("getInfoOther", &InfoTagRadioRDS::getInfoOther, WITH_CONTEXT);
  infoTagRadioRDS.def("getEditorialStaff", &InfoTagRadioRDS::getEditorialStaff, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgStation", &InfoTagRadioRDS::getProgStation, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgStyle", &InfoTagRadioRDS::getProgStyle, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgHost", &InfoTagRadioRDS::getProgHost, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgWebsite", &InfoTagRadioRDS::getProgWebsite, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgNow", &InfoTagRadioRDS::getProgNow, WITH_CONTEXT);
  infoTagRadioRDS.def("getProgNext", &InfoTagRadioRDS::getProgNext, WITH_CONTEXT);
  infoTagRadioRDS.def("getPhoneHotline", &InfoTagRadioRDS::getPhoneHotline, WITH_CONTEXT);
  infoTagRadioRDS.def("getEMailHotline", &InfoTagRadioRDS::getEMailHotline, WITH_CONTEXT);
  infoTagRadioRDS.def("getPhoneStudio", &InfoTagRadioRDS::getPhoneStudio, WITH_CONTEXT);
  infoTagRadioRDS.def("getEMailStudio", &InfoTagRadioRDS::getEMailStudio, WITH_CONTEXT);
  infoTagRadioRDS.def("getSMSStudio", &InfoTagRadioRDS::getSMSStudio, WITH_CONTEXT);

  auto actor = Class<Actor>(m, "Actor");
  actor.def(py::init<const String&, const String&, int, const String&>(),
            py::arg("name") = XBMCAddon::emptyString, py::arg("role") = XBMCAddon::emptyString,
            py::arg("order") = -1, py::arg("thumbnail") = XBMCAddon::emptyString, WITH_CONTEXT);
  ConstructInNew(actor);
  actor.def("getName", &Actor::getName, WITH_CONTEXT);
  actor.def("getRole", &Actor::getRole, WITH_CONTEXT);
  actor.def("getOrder", &Actor::getOrder, WITH_CONTEXT);
  actor.def("getThumbnail", &Actor::getThumbnail, WITH_CONTEXT);
  actor.def("setName", &Actor::setName, py::arg("name"), WITH_CONTEXT);
  actor.def("setRole", &Actor::setRole, py::arg("role"), WITH_CONTEXT);
  actor.def("setOrder", &Actor::setOrder, py::arg("order"), WITH_CONTEXT);
  actor.def("setThumbnail", &Actor::setThumbnail, py::arg("thumbnail"), WITH_CONTEXT);

  auto videoStreamDetail = Class<VideoStreamDetail>(m, "VideoStreamDetail");
  videoStreamDetail.def(py::init<int, int, float, int, const String&, const String&, const String&,
                                 const String&, const String&>(),
                        py::arg("width") = 0, py::arg("height") = 0, py::arg("aspect") = 0.0f,
                        py::arg("duration") = 0, py::arg("codec") = XBMCAddon::emptyString,
                        py::arg("stereomode") = XBMCAddon::emptyString,
                        py::arg("language") = XBMCAddon::emptyString,
                        py::arg("hdrtype") = XBMCAddon::emptyString,
                        py::arg("hdrdetail") = XBMCAddon::emptyString, WITH_CONTEXT);
  ConstructInNew(videoStreamDetail);
  videoStreamDetail.def("getWidth", &VideoStreamDetail::getWidth, WITH_CONTEXT);
  videoStreamDetail.def("getHeight", &VideoStreamDetail::getHeight, WITH_CONTEXT);
  videoStreamDetail.def("getAspect", &VideoStreamDetail::getAspect, WITH_CONTEXT);
  videoStreamDetail.def("getDuration", &VideoStreamDetail::getDuration, WITH_CONTEXT);
  videoStreamDetail.def("getCodec", &VideoStreamDetail::getCodec, WITH_CONTEXT);
  videoStreamDetail.def("getStereoMode", &VideoStreamDetail::getStereoMode, WITH_CONTEXT);
  videoStreamDetail.def("getLanguage", &VideoStreamDetail::getLanguage, WITH_CONTEXT);
  videoStreamDetail.def("getHDRType", &VideoStreamDetail::getHDRType, WITH_CONTEXT);
  videoStreamDetail.def("getHDRDetail", &VideoStreamDetail::getHDRDetail, WITH_CONTEXT);
  videoStreamDetail.def("setWidth", &VideoStreamDetail::setWidth, py::arg("width"), WITH_CONTEXT);
  videoStreamDetail.def("setHeight", &VideoStreamDetail::setHeight, py::arg("height"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setAspect", &VideoStreamDetail::setAspect, py::arg("aspect"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setDuration", &VideoStreamDetail::setDuration, py::arg("duration"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setCodec", &VideoStreamDetail::setCodec, py::arg("codec"), WITH_CONTEXT);
  videoStreamDetail.def("setStereoMode", &VideoStreamDetail::setStereoMode, py::arg("stereomode"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setLanguage", &VideoStreamDetail::setLanguage, py::arg("language"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setHDRType", &VideoStreamDetail::setHDRType, py::arg("hdrtype"),
                        WITH_CONTEXT);
  videoStreamDetail.def("setHDRDetail", &VideoStreamDetail::setHDRDetail, py::arg("hdrdetail"),
                        WITH_CONTEXT);

  auto audioStreamDetail = Class<AudioStreamDetail>(m, "AudioStreamDetail");
  audioStreamDetail.def(py::init<int, const String&, const String&>(), py::arg("channels") = -1,
                        py::arg("codec") = XBMCAddon::emptyString,
                        py::arg("language") = XBMCAddon::emptyString, WITH_CONTEXT);
  ConstructInNew(audioStreamDetail);
  audioStreamDetail.def("getChannels", &AudioStreamDetail::getChannels, WITH_CONTEXT);
  audioStreamDetail.def("getCodec", &AudioStreamDetail::getCodec, WITH_CONTEXT);
  audioStreamDetail.def("getLanguage", &AudioStreamDetail::getLanguage, WITH_CONTEXT);
  audioStreamDetail.def("setChannels", &AudioStreamDetail::setChannels, py::arg("channels"),
                        WITH_CONTEXT);
  audioStreamDetail.def("setCodec", &AudioStreamDetail::setCodec, py::arg("codec"), WITH_CONTEXT);
  audioStreamDetail.def("setLanguage", &AudioStreamDetail::setLanguage, py::arg("language"),
                        WITH_CONTEXT);

  auto subtitleStreamDetail = Class<SubtitleStreamDetail>(m, "SubtitleStreamDetail");
  subtitleStreamDetail.def(py::init<const String&>(), py::arg("language") = XBMCAddon::emptyString,
                           WITH_CONTEXT);
  ConstructInNew(subtitleStreamDetail);
  subtitleStreamDetail.def("getLanguage", &SubtitleStreamDetail::getLanguage, WITH_CONTEXT);
  subtitleStreamDetail.def("setLanguage", &SubtitleStreamDetail::setLanguage, py::arg("language"),
                           WITH_CONTEXT);

  auto contentGeometrySection = Class<ContentGeometrySection>(m, "ContentGeometrySection");
  contentGeometrySection.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(contentGeometrySection);
  contentGeometrySection.def("getX", &ContentGeometrySection::getX, WITH_CONTEXT);
  contentGeometrySection.def("getY", &ContentGeometrySection::getY, WITH_CONTEXT);
  contentGeometrySection.def("getWidth", &ContentGeometrySection::getWidth, WITH_CONTEXT);
  contentGeometrySection.def("getHeight", &ContentGeometrySection::getHeight, WITH_CONTEXT);
  contentGeometrySection.def("getAspect", &ContentGeometrySection::getAspect, WITH_CONTEXT);
  contentGeometrySection.def("getLabel", &ContentGeometrySection::getLabel, WITH_CONTEXT);
  contentGeometrySection.def("getName", &ContentGeometrySection::getName, WITH_CONTEXT);

  auto contentGeometry = Class<ContentGeometry>(m, "ContentGeometry");
  contentGeometry.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(contentGeometry);
  contentGeometry.def("getX", &ContentGeometry::getX, WITH_CONTEXT);
  contentGeometry.def("getY", &ContentGeometry::getY, WITH_CONTEXT);
  contentGeometry.def("getWidth", &ContentGeometry::getWidth, WITH_CONTEXT);
  contentGeometry.def("getHeight", &ContentGeometry::getHeight, WITH_CONTEXT);
  contentGeometry.def("getFrameWidth", &ContentGeometry::getFrameWidth, WITH_CONTEXT);
  contentGeometry.def("getFrameHeight", &ContentGeometry::getFrameHeight, WITH_CONTEXT);
  contentGeometry.def("getCodedWidth", &ContentGeometry::getCodedWidth, WITH_CONTEXT);
  contentGeometry.def("getCodedHeight", &ContentGeometry::getCodedHeight, WITH_CONTEXT);
  contentGeometry.def("getPixelAspect", &ContentGeometry::getPixelAspect, WITH_CONTEXT);
  contentGeometry.def("getOrientation", &ContentGeometry::getOrientation, WITH_CONTEXT);
  contentGeometry.def("getAspect", &ContentGeometry::getAspect, WITH_CONTEXT);
  contentGeometry.def("getLabel", &ContentGeometry::getLabel, WITH_CONTEXT);
  contentGeometry.def("getName", &ContentGeometry::getName, WITH_CONTEXT);
  contentGeometry.def("getSource", &ContentGeometry::getSource, WITH_CONTEXT);
  contentGeometry.def("getVaries", &ContentGeometry::getVaries, WITH_CONTEXT);
  contentGeometry.def("getStale", &ContentGeometry::getStale, WITH_CONTEXT);
  contentGeometry.def("getRejected", &ContentGeometry::getRejected, WITH_CONTEXT);
  contentGeometry.def("getSections", &ContentGeometry::getSections,
                      py::return_value_policy::take_ownership, WITH_CONTEXT);

  auto infoTagVideo = Class<InfoTagVideo>(m, "InfoTagVideo");
  infoTagVideo.def(py::init<bool>(), py::arg("offscreen") = false, WITH_CONTEXT);
  ConstructInNew(infoTagVideo);
  infoTagVideo.def("getDbId", &InfoTagVideo::getDbId, WITH_CONTEXT);
  infoTagVideo.def("getDirector", &InfoTagVideo::getDirector, WITH_CONTEXT);
  infoTagVideo.def("getDirectors", &InfoTagVideo::getDirectors, WITH_CONTEXT);
  infoTagVideo.def("getWritingCredits", &InfoTagVideo::getWritingCredits, WITH_CONTEXT);
  infoTagVideo.def("getWriters", &InfoTagVideo::getWriters, WITH_CONTEXT);
  infoTagVideo.def("getGenre", &InfoTagVideo::getGenre, WITH_CONTEXT);
  infoTagVideo.def("getGenres", &InfoTagVideo::getGenres, WITH_CONTEXT);
  infoTagVideo.def("getTagLine", &InfoTagVideo::getTagLine, WITH_CONTEXT);
  infoTagVideo.def("getPlotOutline", &InfoTagVideo::getPlotOutline, WITH_CONTEXT);
  infoTagVideo.def("getPlot", &InfoTagVideo::getPlot, WITH_CONTEXT);
  infoTagVideo.def("getPictureURL", &InfoTagVideo::getPictureURL, WITH_CONTEXT);
  infoTagVideo.def("getTitle", &InfoTagVideo::getTitle, WITH_CONTEXT);
  infoTagVideo.def("getTVShowTitle", &InfoTagVideo::getTVShowTitle, WITH_CONTEXT);
  infoTagVideo.def("getMediaType", &InfoTagVideo::getMediaType, WITH_CONTEXT);
  infoTagVideo.def("getVotes", &InfoTagVideo::getVotes, WITH_CONTEXT);
  infoTagVideo.def("getVotesAsInt", &InfoTagVideo::getVotesAsInt, py::arg("type") = "",
                   WITH_CONTEXT);
  infoTagVideo.def("getCast", &InfoTagVideo::getCast, WITH_CONTEXT);
  infoTagVideo.def("getActors", &InfoTagVideo::getActors, py::return_value_policy::take_ownership,
                   WITH_CONTEXT);
  infoTagVideo.def("getContentGeometry", &InfoTagVideo::getContentGeometry,
                   py::return_value_policy::take_ownership, WITH_CONTEXT);
  infoTagVideo.def("getFile", &InfoTagVideo::getFile, WITH_CONTEXT);
  infoTagVideo.def("getPath", &InfoTagVideo::getPath, WITH_CONTEXT);
  infoTagVideo.def("getFilenameAndPath", &InfoTagVideo::getFilenameAndPath, WITH_CONTEXT);
  infoTagVideo.def("getIMDBNumber", &InfoTagVideo::getIMDBNumber, WITH_CONTEXT);
  infoTagVideo.def("getSeason", &InfoTagVideo::getSeason, WITH_CONTEXT);
  infoTagVideo.def("getEpisode", &InfoTagVideo::getEpisode, WITH_CONTEXT);
  infoTagVideo.def("getYear", &InfoTagVideo::getYear, WITH_CONTEXT);
  infoTagVideo.def("getRating", &InfoTagVideo::getRating, py::arg("type") = "", WITH_CONTEXT);
  infoTagVideo.def("getUserRating", &InfoTagVideo::getUserRating, WITH_CONTEXT);
  infoTagVideo.def("getPlayCount", &InfoTagVideo::getPlayCount, WITH_CONTEXT);
  infoTagVideo.def("getLastPlayed", &InfoTagVideo::getLastPlayed, WITH_CONTEXT);
  infoTagVideo.def("getLastPlayedAsW3C", &InfoTagVideo::getLastPlayedAsW3C, WITH_CONTEXT);
  infoTagVideo.def("getOriginalTitle", &InfoTagVideo::getOriginalTitle, WITH_CONTEXT);
  infoTagVideo.def("getOriginalLanguage", &InfoTagVideo::getOriginalLanguage, WITH_CONTEXT);
  infoTagVideo.def("getPremiered", &InfoTagVideo::getPremiered, WITH_CONTEXT);
  infoTagVideo.def("getPremieredAsW3C", &InfoTagVideo::getPremieredAsW3C, WITH_CONTEXT);
  infoTagVideo.def("getFirstAired", &InfoTagVideo::getFirstAired, WITH_CONTEXT);
  infoTagVideo.def("getFirstAiredAsW3C", &InfoTagVideo::getFirstAiredAsW3C, WITH_CONTEXT);
  infoTagVideo.def("getTrailer", &InfoTagVideo::getTrailer, WITH_CONTEXT);
  infoTagVideo.def("getArtist", &InfoTagVideo::getArtist, WITH_CONTEXT);
  infoTagVideo.def("getAlbum", &InfoTagVideo::getAlbum, WITH_CONTEXT);
  infoTagVideo.def("getTrack", &InfoTagVideo::getTrack, WITH_CONTEXT);
  infoTagVideo.def("getDuration", &InfoTagVideo::getDuration, WITH_CONTEXT);
  infoTagVideo.def("getResumeTime", &InfoTagVideo::getResumeTime, WITH_CONTEXT);
  infoTagVideo.def("getResumeTimeTotal", &InfoTagVideo::getResumeTimeTotal, WITH_CONTEXT);
  infoTagVideo.def("getUniqueID", &InfoTagVideo::getUniqueID, py::arg("key"), WITH_CONTEXT);
  infoTagVideo.def("setUniqueID", &InfoTagVideo::setUniqueID, py::arg("uniqueid"),
                   py::arg("type") = "", py::arg("isdefault") = false, WITH_CONTEXT);
  infoTagVideo.def("setUniqueIDs", &InfoTagVideo::setUniqueIDs, py::arg("uniqueIDs"),
                   py::arg("defaultuniqueid") = "", WITH_CONTEXT);
  infoTagVideo.def("setDbId", &InfoTagVideo::setDbId, py::arg("dbid"), WITH_CONTEXT);
  infoTagVideo.def("setYear", &InfoTagVideo::setYear, py::arg("year"), WITH_CONTEXT);
  infoTagVideo.def("setEpisode", &InfoTagVideo::setEpisode, py::arg("episode"), WITH_CONTEXT);
  infoTagVideo.def("setSeason", &InfoTagVideo::setSeason, py::arg("season"), WITH_CONTEXT);
  infoTagVideo.def("setSortEpisode", &InfoTagVideo::setSortEpisode, py::arg("sortepisode"),
                   WITH_CONTEXT);
  infoTagVideo.def("setSortSeason", &InfoTagVideo::setSortSeason, py::arg("sortseason"),
                   WITH_CONTEXT);
  infoTagVideo.def("setEpisodeGuide", &InfoTagVideo::setEpisodeGuide, py::arg("episodeguide"),
                   WITH_CONTEXT);
  infoTagVideo.def("setTop250", &InfoTagVideo::setTop250, py::arg("top250"), WITH_CONTEXT);
  infoTagVideo.def("setSetId", &InfoTagVideo::setSetId, py::arg("setid"), WITH_CONTEXT);
  infoTagVideo.def("setTrackNumber", &InfoTagVideo::setTrackNumber, py::arg("tracknumber"),
                   WITH_CONTEXT);
  infoTagVideo.def("setRating", &InfoTagVideo::setRating, py::arg("rating"), py::arg("votes") = 0,
                   py::arg("type") = "", py::arg("isdefault") = false, WITH_CONTEXT);
  infoTagVideo.def("setRatings", &InfoTagVideo::setRatings, py::arg("ratings"),
                   py::arg("defaultrating") = "", WITH_CONTEXT);
  infoTagVideo.def("setUserRating", &InfoTagVideo::setUserRating, py::arg("userrating"),
                   WITH_CONTEXT);
  infoTagVideo.def("setPlaycount", &InfoTagVideo::setPlaycount, py::arg("playcount"), WITH_CONTEXT);
  infoTagVideo.def("setMpaa", &InfoTagVideo::setMpaa, py::arg("mpaa"), WITH_CONTEXT);
  infoTagVideo.def("setPlot", &InfoTagVideo::setPlot, py::arg("plot"), WITH_CONTEXT);
  infoTagVideo.def("setPlotOutline", &InfoTagVideo::setPlotOutline, py::arg("plotoutline"),
                   WITH_CONTEXT);
  infoTagVideo.def("setTitle", &InfoTagVideo::setTitle, py::arg("title"), WITH_CONTEXT);
  infoTagVideo.def("setOriginalTitle", &InfoTagVideo::setOriginalTitle, py::arg("originaltitle"),
                   WITH_CONTEXT);
  infoTagVideo.def("setOriginalLanguage", &InfoTagVideo::setOriginalLanguage, py::arg("language"),
                   WITH_CONTEXT);
  infoTagVideo.def("setSortTitle", &InfoTagVideo::setSortTitle, py::arg("sorttitle"), WITH_CONTEXT);
  infoTagVideo.def("setTagLine", &InfoTagVideo::setTagLine, py::arg("tagline"), WITH_CONTEXT);
  infoTagVideo.def("setTvShowTitle", &InfoTagVideo::setTvShowTitle, py::arg("tvshowtitle"),
                   WITH_CONTEXT);
  infoTagVideo.def("setTvShowStatus", &InfoTagVideo::setTvShowStatus, py::arg("status"),
                   WITH_CONTEXT);
  infoTagVideo.def("setGenres", &InfoTagVideo::setGenres, py::arg("genre"), WITH_CONTEXT);
  infoTagVideo.def("setCountries", &InfoTagVideo::setCountries, py::arg("countries"), WITH_CONTEXT);
  infoTagVideo.def("setDirectors", &InfoTagVideo::setDirectors, py::arg("directors"), WITH_CONTEXT);
  infoTagVideo.def("setStudios", &InfoTagVideo::setStudios, py::arg("studios"), WITH_CONTEXT);
  infoTagVideo.def("setWriters", &InfoTagVideo::setWriters, py::arg("writers"), WITH_CONTEXT);
  infoTagVideo.def("setDuration", &InfoTagVideo::setDuration, py::arg("duration"), WITH_CONTEXT);
  infoTagVideo.def("setPremiered", &InfoTagVideo::setPremiered, py::arg("premiered"), WITH_CONTEXT);
  infoTagVideo.def("setSet", &InfoTagVideo::setSet, py::arg("set"), WITH_CONTEXT);
  infoTagVideo.def("setSetOverview", &InfoTagVideo::setSetOverview, py::arg("setoverview"),
                   WITH_CONTEXT);
  infoTagVideo.def("setTags", &InfoTagVideo::setTags, py::arg("tags"), WITH_CONTEXT);
  infoTagVideo.def("setVideoAssetTitle", &InfoTagVideo::setVideoAssetTitle,
                   py::arg("videoAssetTitle"), WITH_CONTEXT);
  infoTagVideo.def("setProductionCode", &InfoTagVideo::setProductionCode, py::arg("productioncode"),
                   WITH_CONTEXT);
  infoTagVideo.def("setFirstAired", &InfoTagVideo::setFirstAired, py::arg("firstaired"),
                   WITH_CONTEXT);
  infoTagVideo.def("setLastPlayed", &InfoTagVideo::setLastPlayed, py::arg("lastplayed"),
                   WITH_CONTEXT);
  infoTagVideo.def("setAlbum", &InfoTagVideo::setAlbum, py::arg("album"), WITH_CONTEXT);
  infoTagVideo.def("setVotes", &InfoTagVideo::setVotes, py::arg("votes"), WITH_CONTEXT);
  infoTagVideo.def("setTrailer", &InfoTagVideo::setTrailer, py::arg("trailer"), WITH_CONTEXT);
  infoTagVideo.def("setPath", &InfoTagVideo::setPath, py::arg("path"), WITH_CONTEXT);
  infoTagVideo.def("setFilenameAndPath", &InfoTagVideo::setFilenameAndPath,
                   py::arg("filenameandpath"), WITH_CONTEXT);
  infoTagVideo.def("setIMDBNumber", &InfoTagVideo::setIMDBNumber, py::arg("imdbnumber"),
                   WITH_CONTEXT);
  infoTagVideo.def("setDateAdded", &InfoTagVideo::setDateAdded, py::arg("dateadded"), WITH_CONTEXT);
  infoTagVideo.def("setMediaType", &InfoTagVideo::setMediaType, py::arg("mediatype"), WITH_CONTEXT);
  infoTagVideo.def("setShowLinks", &InfoTagVideo::setShowLinks, py::arg("showlinks"), WITH_CONTEXT);
  infoTagVideo.def("setArtists", &InfoTagVideo::setArtists, py::arg("artists"), WITH_CONTEXT);
  infoTagVideo.def("setCast", &InfoTagVideo::setCast, py::arg("actors"), WITH_CONTEXT);
  infoTagVideo.def("setResumePoint", &InfoTagVideo::setResumePoint, py::arg("time"),
                   py::arg("totaltime") = 0.0, WITH_CONTEXT);
  infoTagVideo.def("addSeason", &InfoTagVideo::addSeason, py::arg("number"), py::arg("name") = "",
                   py::arg("plot") = "", WITH_CONTEXT);
  infoTagVideo.def("addSeasons", &InfoTagVideo::addSeasons, py::arg("seasons"), WITH_CONTEXT);
  infoTagVideo.def("addVideoStream", &InfoTagVideo::addVideoStream, py::arg("stream"),
                   WITH_CONTEXT);
  infoTagVideo.def("addAudioStream", &InfoTagVideo::addAudioStream, py::arg("stream"),
                   WITH_CONTEXT);
  infoTagVideo.def("addSubtitleStream", &InfoTagVideo::addSubtitleStream, py::arg("stream"),
                   WITH_CONTEXT);
  infoTagVideo.def("addAvailableArtwork", &InfoTagVideo::addAvailableArtwork, py::arg("url"),
                   py::arg("arttype") = "", py::arg("preview") = "", py::arg("referrer") = "",
                   py::arg("season") = -1, WITH_CONTEXT);
  infoTagVideo.def("setAvailableFanart", &InfoTagVideo::setAvailableFanart, py::arg("images"),
                   WITH_CONTEXT);

  auto keyboard = Class<Keyboard>(m, "Keyboard");
  keyboard.def(
      py::init<const String&, const String&, bool>(), py::arg("line") = XBMCAddon::emptyString,
      py::arg("heading") = XBMCAddon::emptyString, py::arg("hidden") = false, WITH_CONTEXT);
  ConstructInNew(keyboard);
  keyboard.def("doModal", &Keyboard::doModal, py::arg("autoclose") = 0, WITH_CONTEXT);
  keyboard.def("setDefault", &Keyboard::setDefault, py::arg("line") = XBMCAddon::emptyString,
               WITH_CONTEXT);
  keyboard.def("setHiddenInput", &Keyboard::setHiddenInput, py::arg("hidden") = false,
               WITH_CONTEXT);
  keyboard.def("setHeading", &Keyboard::setHeading, py::arg("heading"), WITH_CONTEXT);
  keyboard.def("getText", &Keyboard::getText, WITH_CONTEXT);
  keyboard.def("isConfirmed", &Keyboard::isConfirmed, WITH_CONTEXT);

  auto playList = Class<PlayList>(m, "PlayList");
  playList.def(py::init<int>(), py::arg("playList"), WITH_CONTEXT);
  ConstructInNew(playList);
  playList.def(
      "__getitem__", [](PlayList& self, long index) { return self[index]; },
      py::return_value_policy::take_ownership, WITH_CONTEXT);
  playList.def("__len__", &PlayList::size, WITH_CONTEXT);
  playList.def("getPlayListId", &PlayList::getPlayListId, WITH_CONTEXT);
  playList.def("add", &PlayList::add, py::arg("url"), py::arg("listitem") = py::none(),
               py::arg("index") = -1, WITH_CONTEXT);
  playList.def("load", &PlayList::load, py::arg("filename"), WITH_CONTEXT);
  playList.def("remove", &PlayList::remove, py::arg("filename"), WITH_CONTEXT);
  playList.def("clear", &PlayList::clear, WITH_CONTEXT);
  playList.def("size", &PlayList::size, WITH_CONTEXT);
  playList.def("shuffle", &PlayList::shuffle, WITH_CONTEXT);
  playList.def("unshuffle", &PlayList::unshuffle, WITH_CONTEXT);
  playList.def("getposition", &PlayList::getposition, WITH_CONTEXT);

  auto monitor = Class<Monitor, PyMonitor>(m, "Monitor");
  monitor.def(py::init<>(), WITH_CONTEXT);
  ConstructInNew(monitor);
  monitor.def(
      "onSettingsChanged", [](Monitor& self) { self.Monitor::onSettingsChanged(); }, WITH_CONTEXT);
  monitor.def(
      "onScreensaverActivated", [](Monitor& self) { self.Monitor::onScreensaverActivated(); },
      WITH_CONTEXT);
  monitor.def(
      "onScreensaverDeactivated", [](Monitor& self) { self.Monitor::onScreensaverDeactivated(); },
      WITH_CONTEXT);
  monitor.def(
      "onDPMSActivated", [](Monitor& self) { self.Monitor::onDPMSActivated(); }, WITH_CONTEXT);
  monitor.def(
      "onDPMSDeactivated", [](Monitor& self) { self.Monitor::onDPMSDeactivated(); }, WITH_CONTEXT);
  monitor.def(
      "onScanStarted", [](Monitor& self, const String& library)
      { self.Monitor::onScanStarted(library); }, py::arg("library"), WITH_CONTEXT);
  monitor.def(
      "onScanFinished", [](Monitor& self, const String& library)
      { self.Monitor::onScanFinished(library); }, py::arg("library"), WITH_CONTEXT);
  monitor.def(
      "onCleanStarted", [](Monitor& self, const String& library)
      { self.Monitor::onCleanStarted(library); }, py::arg("library"), WITH_CONTEXT);
  monitor.def(
      "onCleanFinished", [](Monitor& self, const String& library)
      { self.Monitor::onCleanFinished(library); }, py::arg("library"), WITH_CONTEXT);
  monitor.def(
      "onNotification",
      [](Monitor& self, const String& sender, const String& method, const String& data)
      { self.Monitor::onNotification(sender, method, data); }, py::arg("sender"), py::arg("method"),
      py::arg("data"), WITH_CONTEXT);
  monitor.def("waitForAbort", &Monitor::waitForAbort, py::arg("timeout") = -1, WITH_CONTEXT);
  monitor.def("abortRequested", &Monitor::abortRequested, WITH_CONTEXT);
  py::module_::import("xbmcgui");
  FinishModule(m);
}
