# SPDX-License-Identifier: GPL-2.0-or-later

import typing


def log(*args, **kwargs) -> "None":
    r"""log(msg, level=lLOGDEBUG)"""
    ...

def shutdown() -> "None":
    r"""shutdown()"""
    ...

def restart() -> "None":
    r"""restart()"""
    ...

def executescript(script: "typing.Optional[str]") -> "None":
    r"""executescript(script)"""
    ...

def executebuiltin(function: "typing.Optional[str]", wait: "bool"=False) -> "None":
    r"""executebuiltin(function, wait=False)"""
    ...

def executeJSONRPC(jsonrpccommand: "typing.Optional[str]") -> "str":
    r"""executeJSONRPC(jsonrpccommand) -> XBMCAddon::String"""
    ...

def sleep(timemillis: "int") -> "None":
    r"""sleep(timemillis)"""
    ...

def getLocalizedString(id: "int") -> "str":
    r"""getLocalizedString(id) -> XBMCAddon::String"""
    ...

def getSkinDir() -> "str":
    r"""getSkinDir() -> XBMCAddon::String"""
    ...

def getLanguage(*args, **kwargs) -> "str":
    r"""getLanguage(format=KODI::LANGUAGE::CLanguageTag::ENGLISH_NAME, region=False) -> XBMCAddon::String"""
    ...

def getIPAddress() -> "str":
    r"""getIPAddress() -> XBMCAddon::String"""
    ...

def getDVDState() -> "int":
    r"""getDVDState() -> long"""
    ...

def getFreeMem() -> "int":
    r"""getFreeMem() -> long"""
    ...

def getInfoLabel(cLine: "typing.Optional[str]") -> "str":
    r"""getInfoLabel(cLine) -> XBMCAddon::String"""
    ...

def getInfoImage(infotag: "typing.Optional[str]") -> "str":
    r"""getInfoImage(infotag) -> XBMCAddon::String"""
    ...

def getDatabaseName(dbType: "typing.Optional[str]") -> "str":
    r"""getDatabaseName(dbType) -> XBMCAddon::String"""
    ...

def playSFX(filename: "typing.Optional[str]", useCached: "bool"=True) -> "None":
    r"""playSFX(filename, useCached=True)"""
    ...

def stopSFX() -> "None":
    r"""stopSFX()"""
    ...

def enableNavSounds(yesNo: "bool") -> "None":
    r"""enableNavSounds(yesNo)"""
    ...

def getCondVisibility(condition: "typing.Optional[str]") -> "bool":
    r"""getCondVisibility(condition) -> bool"""
    ...

def getGlobalIdleTime() -> "int":
    r"""getGlobalIdleTime() -> int"""
    ...

def getDevicePowerStatus(*args, **kwargs) -> "int":
    r"""getDevicePowerStatus(adapterName=) -> int"""
    ...

def getCecAdapterNames() -> "typing.List[str]":
    r"""getCecAdapterNames() -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
    ...

def getCacheThumbName(path: "str") -> "str":
    r"""getCacheThumbName(path) -> XBMCAddon::String"""
    ...

def getCleanMovieTitle(path: "str", usefoldername: "bool"=False) -> "typing.Tuple[str, str]":
    r"""getCleanMovieTitle(path, usefoldername=False) -> XBMCAddon::Tuple< XBMCAddon::String,XBMCAddon::String >"""
    ...

def getRegion(id: "typing.Optional[str]") -> "str":
    r"""getRegion(id) -> XBMCAddon::String"""
    ...

def getSupportedMedia(mediaType: "typing.Optional[str]") -> "str":
    r"""getSupportedMedia(mediaType) -> XBMCAddon::String"""
    ...

def skinHasImage(image: "typing.Optional[str]") -> "bool":
    r"""skinHasImage(image) -> bool"""
    ...

def startServer(iTyp: "int", bStart: "bool") -> "bool":
    r"""startServer(iTyp, bStart) -> bool"""
    ...

def audioSuspend() -> "None":
    r"""audioSuspend()"""
    ...

def audioResume() -> "None":
    r"""audioResume()"""
    ...

def getUserAgent() -> "str":
    r"""getUserAgent() -> XBMCAddon::String"""
    ...

def convertLanguage(language: "typing.Optional[str]", format: "int") -> "str":
    r"""convertLanguage(language, format) -> XBMCAddon::String"""
    ...
SERVER_WEBSERVER: "int"

SERVER_AIRPLAYSERVER: "int"

SERVER_UPNPSERVER: "int"

SERVER_UPNPRENDERER: "int"

SERVER_EVENTSERVER: "int"

SERVER_JSONRPCSERVER: "int"

SERVER_ZEROCONF: "int"

PLAYLIST_MUSIC: "int"

PLAYLIST_VIDEO: "int"

TRAY_OPEN: "int"

DRIVE_NOT_READY: "int"

TRAY_CLOSED_NO_MEDIA: "int"

TRAY_CLOSED_MEDIA_PRESENT: "int"

LOGDEBUG: "int"

LOGINFO: "int"

LOGWARNING: "int"

LOGERROR: "int"

LOGFATAL: "int"

LOGNONE: "int"

ISO_639_1: "int"

ISO_639_2: "int"

ENGLISH_NAME: "int"

ISO_NAME: "int"

DEVICE_POWER_NO_ADAPTER: "int"

DEVICE_POWER_ON: "int"

DEVICE_POWER_STANDBY: "int"

DEVICE_POWER_TRANSITION_TO_ON: "int"

DEVICE_POWER_TRANSITION_TO_STANDBY: "int"

DEVICE_POWER_UNKNOWN: "int"

class Player(object):


    def __init__(self):
        ...

    def play(self, *args, **kwargs) -> "None":
        r"""play(self, item=Player::defaultPlayParameter, listitem=None, windowed=False, startpos=-1)"""
        ...

    def stop(self) -> "None":
        r"""stop(self)"""
        ...

    def pause(self) -> "None":
        r"""pause(self)"""
        ...

    def playnext(self) -> "None":
        r"""playnext(self)"""
        ...

    def playprevious(self) -> "None":
        r"""playprevious(self)"""
        ...

    def playselected(self, selected: "int") -> "None":
        r"""playselected(self, selected)"""
        ...

    def onPlayBackStarted(self) -> "None":
        r"""onPlayBackStarted(self)"""
        ...

    def onAVStarted(self) -> "None":
        r"""onAVStarted(self)"""
        ...

    def onAVChange(self) -> "None":
        r"""onAVChange(self)"""
        ...

    def onPlayBackEnded(self) -> "None":
        r"""onPlayBackEnded(self)"""
        ...

    def onPlayBackStopped(self) -> "None":
        r"""onPlayBackStopped(self)"""
        ...

    def onPlayBackError(self) -> "None":
        r"""onPlayBackError(self)"""
        ...

    def onPlayBackPaused(self) -> "None":
        r"""onPlayBackPaused(self)"""
        ...

    def onPlayBackResumed(self) -> "None":
        r"""onPlayBackResumed(self)"""
        ...

    def onQueueNextItem(self) -> "None":
        r"""onQueueNextItem(self)"""
        ...

    def onPlayBackSpeedChanged(self, speed: "int") -> "None":
        r"""onPlayBackSpeedChanged(self, speed)"""
        ...

    def onPlayBackSeek(self, time: "int", seekOffset: "int") -> "None":
        r"""onPlayBackSeek(self, time, seekOffset)"""
        ...

    def onPlayBackSeekChapter(self, chapter: "int") -> "None":
        r"""onPlayBackSeekChapter(self, chapter)"""
        ...

    def isPlaying(self) -> "bool":
        r"""isPlaying(self) -> bool"""
        ...

    def isPlayingAudio(self) -> "bool":
        r"""isPlayingAudio(self) -> bool"""
        ...

    def isPlayingVideo(self) -> "bool":
        r"""isPlayingVideo(self) -> bool"""
        ...

    def isPlayingRDS(self) -> "bool":
        r"""isPlayingRDS(self) -> bool"""
        ...

    def isPlayingGame(self) -> "bool":
        r"""isPlayingGame(self) -> bool"""
        ...

    def isExternalPlayer(self) -> "bool":
        r"""isExternalPlayer(self) -> bool"""
        ...

    def getPlayingFile(self) -> "str":
        r"""getPlayingFile(self) -> XBMCAddon::String"""
        ...

    def getPlayingItem(self) -> "ListItem":
        r"""getPlayingItem(self) -> XBMCAddon::xbmcgui::ListItem *"""
        ...

    def getTime(self) -> "float":
        r"""getTime(self) -> double"""
        ...

    def seekTime(self, seekTime: "float") -> "None":
        r"""seekTime(self, seekTime)"""
        ...

    def setSubtitles(self, subtitleFile: "typing.Optional[str]") -> "None":
        r"""setSubtitles(self, subtitleFile)"""
        ...

    def showSubtitles(self, bVisible: "bool") -> "None":
        r"""showSubtitles(self, bVisible)"""
        ...

    def getSubtitles(self) -> "str":
        r"""getSubtitles(self) -> XBMCAddon::String"""
        ...

    def getAvailableSubtitleStreams(self) -> "typing.List[str]":
        r"""getAvailableSubtitleStreams(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def setSubtitleStream(self, iStream: "int") -> "None":
        r"""setSubtitleStream(self, iStream)"""
        ...

    def updateInfoTag(self, item: "ListItem") -> "None":
        r"""updateInfoTag(self, item)"""
        ...

    def getGameInfoTag(self) -> "InfoTagGame":
        r"""getGameInfoTag(self) -> InfoTagGame"""
        ...

    def getVideoInfoTag(self) -> "InfoTagVideo":
        r"""getVideoInfoTag(self) -> InfoTagVideo"""
        ...

    def getContentGeometry(self) -> "ContentGeometry":
        r"""getContentGeometry(self) -> ContentGeometry"""
        ...

    def getMusicInfoTag(self) -> "InfoTagMusic":
        r"""getMusicInfoTag(self) -> InfoTagMusic"""
        ...

    def getRadioRDSInfoTag(self) -> "InfoTagRadioRDS":
        r"""getRadioRDSInfoTag(self) -> InfoTagRadioRDS"""
        ...

    def getTotalTime(self) -> "float":
        r"""getTotalTime(self) -> double"""
        ...

    def getAvailableAudioStreams(self) -> "typing.List[str]":
        r"""getAvailableAudioStreams(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def setAudioStream(self, iStream: "int") -> "None":
        r"""setAudioStream(self, iStream)"""
        ...

    def getAvailableVideoStreams(self) -> "typing.List[str]":
        r"""getAvailableVideoStreams(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def setVideoStream(self, iStream: "int") -> "None":
        r"""setVideoStream(self, iStream)"""
        ...
class RenderCapture(object):


    def __init__(self):
        ...

    def getWidth(self) -> "int":
        r"""getWidth(self) -> int"""
        ...

    def getHeight(self) -> "int":
        r"""getHeight(self) -> int"""
        ...

    def getAspectRatio(self) -> "float":
        r"""getAspectRatio(self) -> float"""
        ...

    def getImageFormat(self) -> "typing.Optional[str]":
        r"""getImageFormat(self) -> char const *"""
        ...

    def getImage(self, msecs: "int"=0) -> "bytearray":
        r"""getImage(self, msecs=0) -> XbmcCommons::Buffer"""
        ...

    def capture(self, width: "int", height: "int") -> "None":
        r"""capture(self, width, height)"""
        ...
class InfoTagGame(object):


    def __init__(self, offscreen: "bool"=False):
        ...

    def getTitle(self) -> "str":
        r"""getTitle(self) -> XBMCAddon::String"""
        ...

    def getPlatform(self) -> "str":
        r"""getPlatform(self) -> XBMCAddon::String"""
        ...

    def getGenres(self) -> "typing.List[str]":
        r"""getGenres(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getPublisher(self) -> "str":
        r"""getPublisher(self) -> XBMCAddon::String"""
        ...

    def getDeveloper(self) -> "str":
        r"""getDeveloper(self) -> XBMCAddon::String"""
        ...

    def getOverview(self) -> "str":
        r"""getOverview(self) -> XBMCAddon::String"""
        ...

    def getYear(self) -> "int":
        r"""getYear(self) -> unsigned int"""
        ...

    def getGameClient(self) -> "str":
        r"""getGameClient(self) -> XBMCAddon::String"""
        ...

    def getOriginalTitle(self) -> "str":
        r"""getOriginalTitle(self) -> XBMCAddon::String"""
        ...

    def getRating(self) -> "float":
        r"""getRating(self) -> float"""
        ...

    def getPlayers(self) -> "int":
        r"""getPlayers(self) -> unsigned int"""
        ...

    def getAgeRating(self) -> "str":
        r"""getAgeRating(self) -> XBMCAddon::String"""
        ...

    def getTrailer(self) -> "str":
        r"""getTrailer(self) -> XBMCAddon::String"""
        ...

    def getTags(self) -> "typing.List[str]":
        r"""getTags(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def setTitle(self, title: "str") -> "None":
        r"""setTitle(self, title)"""
        ...

    def setPlatform(self, platform: "str") -> "None":
        r"""setPlatform(self, platform)"""
        ...

    def setGenres(self, genres: "typing.List[str]") -> "None":
        r"""setGenres(self, genres)"""
        ...

    def setPublisher(self, publisher: "str") -> "None":
        r"""setPublisher(self, publisher)"""
        ...

    def setDeveloper(self, developer: "str") -> "None":
        r"""setDeveloper(self, developer)"""
        ...

    def setOverview(self, overview: "str") -> "None":
        r"""setOverview(self, overview)"""
        ...

    def setYear(self, year: "int") -> "None":
        r"""setYear(self, year)"""
        ...

    def setGameClient(self, gameClient: "str") -> "None":
        r"""setGameClient(self, gameClient)"""
        ...

    def setOriginalTitle(self, originalTitle: "str") -> "None":
        r"""setOriginalTitle(self, originalTitle)"""
        ...

    def setRating(self, rating: "float") -> "None":
        r"""setRating(self, rating)"""
        ...

    def setPlayers(self, players: "int") -> "None":
        r"""setPlayers(self, players)"""
        ...

    def setAgeRating(self, ageRating: "str") -> "None":
        r"""setAgeRating(self, ageRating)"""
        ...

    def setTrailer(self, trailer: "str") -> "None":
        r"""setTrailer(self, trailer)"""
        ...

    def setTags(self, tags: "typing.List[str]") -> "None":
        r"""setTags(self, tags)"""
        ...
class InfoTagMusic(object):


    def __init__(self, offscreen: "bool"=False):
        ...

    def getDbId(self) -> "int":
        r"""getDbId(self) -> int"""
        ...

    def getURL(self) -> "str":
        r"""getURL(self) -> XBMCAddon::String"""
        ...

    def getTitle(self) -> "str":
        r"""getTitle(self) -> XBMCAddon::String"""
        ...

    def getMediaType(self) -> "str":
        r"""getMediaType(self) -> XBMCAddon::String"""
        ...

    def getArtist(self) -> "str":
        r"""getArtist(self) -> XBMCAddon::String"""
        ...

    def getAlbum(self) -> "str":
        r"""getAlbum(self) -> XBMCAddon::String"""
        ...

    def getAlbumArtist(self) -> "str":
        r"""getAlbumArtist(self) -> XBMCAddon::String"""
        ...

    def getGenre(self) -> "str":
        r"""getGenre(self) -> XBMCAddon::String"""
        ...

    def getGenres(self) -> "typing.List[str]":
        r"""getGenres(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getDuration(self) -> "int":
        r"""getDuration(self) -> int"""
        ...

    def getYear(self) -> "int":
        r"""getYear(self) -> int"""
        ...

    def getRating(self) -> "int":
        r"""getRating(self) -> int"""
        ...

    def getUserRating(self) -> "int":
        r"""getUserRating(self) -> int"""
        ...

    def getTrack(self) -> "int":
        r"""getTrack(self) -> int"""
        ...

    def getDisc(self) -> "int":
        r"""getDisc(self) -> int"""
        ...

    def getReleaseDate(self) -> "str":
        r"""getReleaseDate(self) -> XBMCAddon::String"""
        ...

    def getListeners(self) -> "int":
        r"""getListeners(self) -> int"""
        ...

    def getPlayCount(self) -> "int":
        r"""getPlayCount(self) -> int"""
        ...

    def getLastPlayed(self) -> "str":
        r"""getLastPlayed(self) -> XBMCAddon::String"""
        ...

    def getLastPlayedAsW3C(self) -> "str":
        r"""getLastPlayedAsW3C(self) -> XBMCAddon::String"""
        ...

    def getComment(self) -> "str":
        r"""getComment(self) -> XBMCAddon::String"""
        ...

    def getLyrics(self) -> "str":
        r"""getLyrics(self) -> XBMCAddon::String"""
        ...

    def getMusicBrainzTrackID(self) -> "str":
        r"""getMusicBrainzTrackID(self) -> XBMCAddon::String"""
        ...

    def getMusicBrainzArtistID(self) -> "typing.List[str]":
        r"""getMusicBrainzArtistID(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getMusicBrainzAlbumID(self) -> "str":
        r"""getMusicBrainzAlbumID(self) -> XBMCAddon::String"""
        ...

    def getMusicBrainzReleaseGroupID(self) -> "str":
        r"""getMusicBrainzReleaseGroupID(self) -> XBMCAddon::String"""
        ...

    def getMusicBrainzAlbumArtistID(self) -> "typing.List[str]":
        r"""getMusicBrainzAlbumArtistID(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getSongVideoURL(self) -> "str":
        r"""getSongVideoURL(self) -> XBMCAddon::String"""
        ...

    def setDbId(self, dbId: "int", type: "str") -> "None":
        r"""setDbId(self, dbId, type)"""
        ...

    def setURL(self, url: "str") -> "None":
        r"""setURL(self, url)"""
        ...

    def setMediaType(self, mediaType: "str") -> "None":
        r"""setMediaType(self, mediaType)"""
        ...

    def setTrack(self, track: "int") -> "None":
        r"""setTrack(self, track)"""
        ...

    def setDisc(self, disc: "int") -> "None":
        r"""setDisc(self, disc)"""
        ...

    def setDuration(self, duration: "int") -> "None":
        r"""setDuration(self, duration)"""
        ...

    def setYear(self, year: "int") -> "None":
        r"""setYear(self, year)"""
        ...

    def setReleaseDate(self, releaseDate: "str") -> "None":
        r"""setReleaseDate(self, releaseDate)"""
        ...

    def setListeners(self, listeners: "int") -> "None":
        r"""setListeners(self, listeners)"""
        ...

    def setPlayCount(self, playcount: "int") -> "None":
        r"""setPlayCount(self, playcount)"""
        ...

    def setGenres(self, genres: "typing.List[str]") -> "None":
        r"""setGenres(self, genres)"""
        ...

    def setAlbum(self, album: "str") -> "None":
        r"""setAlbum(self, album)"""
        ...

    def setArtist(self, artist: "str") -> "None":
        r"""setArtist(self, artist)"""
        ...

    def setAlbumArtist(self, albumArtist: "str") -> "None":
        r"""setAlbumArtist(self, albumArtist)"""
        ...

    def setTitle(self, title: "str") -> "None":
        r"""setTitle(self, title)"""
        ...

    def setRating(self, rating: "float") -> "None":
        r"""setRating(self, rating)"""
        ...

    def setUserRating(self, userrating: "int") -> "None":
        r"""setUserRating(self, userrating)"""
        ...

    def setLyrics(self, lyrics: "str") -> "None":
        r"""setLyrics(self, lyrics)"""
        ...

    def setLastPlayed(self, lastPlayed: "str") -> "None":
        r"""setLastPlayed(self, lastPlayed)"""
        ...

    def setMusicBrainzTrackID(self, musicBrainzTrackID: "str") -> "None":
        r"""setMusicBrainzTrackID(self, musicBrainzTrackID)"""
        ...

    def setMusicBrainzArtistID(self, musicBrainzArtistID: "typing.List[str]") -> "None":
        r"""setMusicBrainzArtistID(self, musicBrainzArtistID)"""
        ...

    def setMusicBrainzAlbumID(self, musicBrainzAlbumID: "str") -> "None":
        r"""setMusicBrainzAlbumID(self, musicBrainzAlbumID)"""
        ...

    def setMusicBrainzReleaseGroupID(self, musicBrainzReleaseGroupID: "str") -> "None":
        r"""setMusicBrainzReleaseGroupID(self, musicBrainzReleaseGroupID)"""
        ...

    def setMusicBrainzAlbumArtistID(self, musicBrainzAlbumArtistID: "typing.List[str]") -> "None":
        r"""setMusicBrainzAlbumArtistID(self, musicBrainzAlbumArtistID)"""
        ...

    def setComment(self, comment: "str") -> "None":
        r"""setComment(self, comment)"""
        ...

    def setSongVideoURL(self, songVideoURL: "str") -> "None":
        r"""setSongVideoURL(self, songVideoURL)"""
        ...
class InfoTagPicture(object):


    def __init__(self, offscreen: "bool"=False):
        ...

    def getResolution(self) -> "str":
        r"""getResolution(self) -> XBMCAddon::String"""
        ...

    def getDateTimeTaken(self) -> "str":
        r"""getDateTimeTaken(self) -> XBMCAddon::String"""
        ...

    def setResolution(self, width: "int", height: "int") -> "None":
        r"""setResolution(self, width, height)"""
        ...

    def setDateTimeTaken(self, datetimetaken: "str") -> "None":
        r"""setDateTimeTaken(self, datetimetaken)"""
        ...
class InfoTagRadioRDS(object):


    def __init__(self):
        ...

    def getTitle(self) -> "str":
        r"""getTitle(self) -> XBMCAddon::String"""
        ...

    def getBand(self) -> "str":
        r"""getBand(self) -> XBMCAddon::String"""
        ...

    def getArtist(self) -> "str":
        r"""getArtist(self) -> XBMCAddon::String"""
        ...

    def getComposer(self) -> "str":
        r"""getComposer(self) -> XBMCAddon::String"""
        ...

    def getConductor(self) -> "str":
        r"""getConductor(self) -> XBMCAddon::String"""
        ...

    def getAlbum(self) -> "str":
        r"""getAlbum(self) -> XBMCAddon::String"""
        ...

    def getComment(self) -> "str":
        r"""getComment(self) -> XBMCAddon::String"""
        ...

    def getAlbumTrackNumber(self) -> "int":
        r"""getAlbumTrackNumber(self) -> int"""
        ...

    def getInfoNews(self) -> "str":
        r"""getInfoNews(self) -> XBMCAddon::String"""
        ...

    def getInfoNewsLocal(self) -> "str":
        r"""getInfoNewsLocal(self) -> XBMCAddon::String"""
        ...

    def getInfoSport(self) -> "str":
        r"""getInfoSport(self) -> XBMCAddon::String"""
        ...

    def getInfoStock(self) -> "str":
        r"""getInfoStock(self) -> XBMCAddon::String"""
        ...

    def getInfoWeather(self) -> "str":
        r"""getInfoWeather(self) -> XBMCAddon::String"""
        ...

    def getInfoHoroscope(self) -> "str":
        r"""getInfoHoroscope(self) -> XBMCAddon::String"""
        ...

    def getInfoCinema(self) -> "str":
        r"""getInfoCinema(self) -> XBMCAddon::String"""
        ...

    def getInfoLottery(self) -> "str":
        r"""getInfoLottery(self) -> XBMCAddon::String"""
        ...

    def getInfoOther(self) -> "str":
        r"""getInfoOther(self) -> XBMCAddon::String"""
        ...

    def getEditorialStaff(self) -> "str":
        r"""getEditorialStaff(self) -> XBMCAddon::String"""
        ...

    def getProgStation(self) -> "str":
        r"""getProgStation(self) -> XBMCAddon::String"""
        ...

    def getProgStyle(self) -> "str":
        r"""getProgStyle(self) -> XBMCAddon::String"""
        ...

    def getProgHost(self) -> "str":
        r"""getProgHost(self) -> XBMCAddon::String"""
        ...

    def getProgWebsite(self) -> "str":
        r"""getProgWebsite(self) -> XBMCAddon::String"""
        ...

    def getProgNow(self) -> "str":
        r"""getProgNow(self) -> XBMCAddon::String"""
        ...

    def getProgNext(self) -> "str":
        r"""getProgNext(self) -> XBMCAddon::String"""
        ...

    def getPhoneHotline(self) -> "str":
        r"""getPhoneHotline(self) -> XBMCAddon::String"""
        ...

    def getEMailHotline(self) -> "str":
        r"""getEMailHotline(self) -> XBMCAddon::String"""
        ...

    def getPhoneStudio(self) -> "str":
        r"""getPhoneStudio(self) -> XBMCAddon::String"""
        ...

    def getEMailStudio(self) -> "str":
        r"""getEMailStudio(self) -> XBMCAddon::String"""
        ...

    def getSMSStudio(self) -> "str":
        r"""getSMSStudio(self) -> XBMCAddon::String"""
        ...
class Actor(object):


    def __init__(self, *args, **kwargs):
        ...

    def getName(self) -> "str":
        r"""getName(self) -> XBMCAddon::String"""
        ...

    def getRole(self) -> "str":
        r"""getRole(self) -> XBMCAddon::String"""
        ...

    def getOrder(self) -> "int":
        r"""getOrder(self) -> int"""
        ...

    def getThumbnail(self) -> "str":
        r"""getThumbnail(self) -> XBMCAddon::String"""
        ...

    def setName(self, name: "str") -> "None":
        r"""setName(self, name)"""
        ...

    def setRole(self, role: "str") -> "None":
        r"""setRole(self, role)"""
        ...

    def setOrder(self, order: "int") -> "None":
        r"""setOrder(self, order)"""
        ...

    def setThumbnail(self, thumbnail: "str") -> "None":
        r"""setThumbnail(self, thumbnail)"""
        ...
class VideoStreamDetail(object):


    def __init__(self, *args, **kwargs):
        ...

    def getWidth(self) -> "int":
        r"""getWidth(self) -> int"""
        ...

    def getHeight(self) -> "int":
        r"""getHeight(self) -> int"""
        ...

    def getAspect(self) -> "float":
        r"""getAspect(self) -> float"""
        ...

    def getDuration(self) -> "int":
        r"""getDuration(self) -> int"""
        ...

    def getCodec(self) -> "str":
        r"""getCodec(self) -> XBMCAddon::String"""
        ...

    def getStereoMode(self) -> "str":
        r"""getStereoMode(self) -> XBMCAddon::String"""
        ...

    def getLanguage(self) -> "str":
        r"""getLanguage(self) -> XBMCAddon::String"""
        ...

    def getHDRType(self) -> "str":
        r"""getHDRType(self) -> XBMCAddon::String"""
        ...

    def getHDRDetail(self) -> "str":
        r"""getHDRDetail(self) -> XBMCAddon::String"""
        ...

    def setWidth(self, width: "int") -> "None":
        r"""setWidth(self, width)"""
        ...

    def setHeight(self, height: "int") -> "None":
        r"""setHeight(self, height)"""
        ...

    def setAspect(self, aspect: "float") -> "None":
        r"""setAspect(self, aspect)"""
        ...

    def setDuration(self, duration: "int") -> "None":
        r"""setDuration(self, duration)"""
        ...

    def setCodec(self, codec: "str") -> "None":
        r"""setCodec(self, codec)"""
        ...

    def setStereoMode(self, stereomode: "str") -> "None":
        r"""setStereoMode(self, stereomode)"""
        ...

    def setLanguage(self, language: "str") -> "None":
        r"""setLanguage(self, language)"""
        ...

    def setHDRType(self, hdrtype: "str") -> "None":
        r"""setHDRType(self, hdrtype)"""
        ...

    def setHDRDetail(self, hdrdetail: "str") -> "None":
        r"""setHDRDetail(self, hdrdetail)"""
        ...
class AudioStreamDetail(object):


    def __init__(self, *args, **kwargs):
        ...

    def getChannels(self) -> "int":
        r"""getChannels(self) -> int"""
        ...

    def getCodec(self) -> "str":
        r"""getCodec(self) -> XBMCAddon::String"""
        ...

    def getLanguage(self) -> "str":
        r"""getLanguage(self) -> XBMCAddon::String"""
        ...

    def setChannels(self, channels: "int") -> "None":
        r"""setChannels(self, channels)"""
        ...

    def setCodec(self, codec: "str") -> "None":
        r"""setCodec(self, codec)"""
        ...

    def setLanguage(self, language: "str") -> "None":
        r"""setLanguage(self, language)"""
        ...
class SubtitleStreamDetail(object):


    def __init__(self, *args, **kwargs):
        ...

    def getLanguage(self) -> "str":
        r"""getLanguage(self) -> XBMCAddon::String"""
        ...

    def setLanguage(self, language: "str") -> "None":
        r"""setLanguage(self, language)"""
        ...
class ContentGeometrySection(object):


    def __init__(self):
        ...

    def getX(self) -> "float":
        r"""getX(self) -> float"""
        ...

    def getY(self) -> "float":
        r"""getY(self) -> float"""
        ...

    def getWidth(self) -> "float":
        r"""getWidth(self) -> float"""
        ...

    def getHeight(self) -> "float":
        r"""getHeight(self) -> float"""
        ...

    def getAspect(self) -> "float":
        r"""getAspect(self) -> float"""
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def getName(self) -> "str":
        r"""getName(self) -> XBMCAddon::String"""
        ...
class ContentGeometry(object):


    def __init__(self):
        ...

    def getX(self) -> "float":
        r"""getX(self) -> float"""
        ...

    def getY(self) -> "float":
        r"""getY(self) -> float"""
        ...

    def getWidth(self) -> "float":
        r"""getWidth(self) -> float"""
        ...

    def getHeight(self) -> "float":
        r"""getHeight(self) -> float"""
        ...

    def getFrameWidth(self) -> "float":
        r"""getFrameWidth(self) -> float"""
        ...

    def getFrameHeight(self) -> "float":
        r"""getFrameHeight(self) -> float"""
        ...

    def getCodedWidth(self) -> "int":
        r"""getCodedWidth(self) -> int"""
        ...

    def getCodedHeight(self) -> "int":
        r"""getCodedHeight(self) -> int"""
        ...

    def getPixelAspect(self) -> "float":
        r"""getPixelAspect(self) -> float"""
        ...

    def getOrientation(self) -> "int":
        r"""getOrientation(self) -> int"""
        ...

    def getAspect(self) -> "float":
        r"""getAspect(self) -> float"""
        ...

    def getLabel(self) -> "str":
        r"""getLabel(self) -> XBMCAddon::String"""
        ...

    def getName(self) -> "str":
        r"""getName(self) -> XBMCAddon::String"""
        ...

    def getSource(self) -> "str":
        r"""getSource(self) -> XBMCAddon::String"""
        ...

    def getVaries(self) -> "bool":
        r"""getVaries(self) -> bool"""
        ...

    def getStale(self) -> "bool":
        r"""getStale(self) -> bool"""
        ...

    def getRejected(self) -> "bool":
        r"""getRejected(self) -> bool"""
        ...

    def getSections(self) -> "typing.List[ContentGeometrySection]":
        r"""getSections(self) -> std::vector< XBMCAddon::xbmc::ContentGeometrySection *,std::allocator< XBMCAddon::xbmc::ContentGeometrySection * > >"""
        ...
class InfoTagVideo(object):


    def __init__(self, offscreen: "bool"=False):
        ...

    def getDbId(self) -> "int":
        r"""getDbId(self) -> int"""
        ...

    def getDirector(self) -> "str":
        r"""getDirector(self) -> XBMCAddon::String"""
        ...

    def getDirectors(self) -> "typing.List[str]":
        r"""getDirectors(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getWritingCredits(self) -> "str":
        r"""getWritingCredits(self) -> XBMCAddon::String"""
        ...

    def getWriters(self) -> "typing.List[str]":
        r"""getWriters(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getGenre(self) -> "str":
        r"""getGenre(self) -> XBMCAddon::String"""
        ...

    def getGenres(self) -> "typing.List[str]":
        r"""getGenres(self) -> std::vector< XBMCAddon::String,std::allocator< XBMCAddon::String > >"""
        ...

    def getTagLine(self) -> "str":
        r"""getTagLine(self) -> XBMCAddon::String"""
        ...

    def getPlotOutline(self) -> "str":
        r"""getPlotOutline(self) -> XBMCAddon::String"""
        ...

    def getPlot(self) -> "str":
        r"""getPlot(self) -> XBMCAddon::String"""
        ...

    def getPictureURL(self) -> "str":
        r"""getPictureURL(self) -> XBMCAddon::String"""
        ...

    def getTitle(self) -> "str":
        r"""getTitle(self) -> XBMCAddon::String"""
        ...

    def getTVShowTitle(self) -> "str":
        r"""getTVShowTitle(self) -> XBMCAddon::String"""
        ...

    def getMediaType(self) -> "str":
        r"""getMediaType(self) -> XBMCAddon::String"""
        ...

    def getVotes(self) -> "str":
        r"""getVotes(self) -> XBMCAddon::String"""
        ...

    def getVotesAsInt(self, *args, **kwargs) -> "int":
        r"""getVotesAsInt(self, type="") -> int"""
        ...

    def getCast(self) -> "str":
        r"""getCast(self) -> XBMCAddon::String"""
        ...

    def getActors(self) -> "typing.List[Actor]":
        r"""getActors(self) -> std::vector< XBMCAddon::xbmc::Actor *,std::allocator< XBMCAddon::xbmc::Actor * > >"""
        ...

    def getContentGeometry(self) -> "ContentGeometry":
        r"""getContentGeometry(self) -> ContentGeometry"""
        ...

    def getFile(self) -> "str":
        r"""getFile(self) -> XBMCAddon::String"""
        ...

    def getPath(self) -> "str":
        r"""getPath(self) -> XBMCAddon::String"""
        ...

    def getFilenameAndPath(self) -> "str":
        r"""getFilenameAndPath(self) -> XBMCAddon::String"""
        ...

    def getIMDBNumber(self) -> "str":
        r"""getIMDBNumber(self) -> XBMCAddon::String"""
        ...

    def getSeason(self) -> "int":
        r"""getSeason(self) -> int"""
        ...

    def getEpisode(self) -> "int":
        r"""getEpisode(self) -> int"""
        ...

    def getYear(self) -> "int":
        r"""getYear(self) -> int"""
        ...

    def getRating(self, *args, **kwargs) -> "float":
        r"""getRating(self, type="") -> double"""
        ...

    def getUserRating(self) -> "int":
        r"""getUserRating(self) -> int"""
        ...

    def getPlayCount(self) -> "int":
        r"""getPlayCount(self) -> int"""
        ...

    def getLastPlayed(self) -> "str":
        r"""getLastPlayed(self) -> XBMCAddon::String"""
        ...

    def getLastPlayedAsW3C(self) -> "str":
        r"""getLastPlayedAsW3C(self) -> XBMCAddon::String"""
        ...

    def getOriginalTitle(self) -> "str":
        r"""getOriginalTitle(self) -> XBMCAddon::String"""
        ...

    def getOriginalLanguage(self) -> "str":
        r"""getOriginalLanguage(self) -> XBMCAddon::String"""
        ...

    def getPremiered(self) -> "str":
        r"""getPremiered(self) -> XBMCAddon::String"""
        ...

    def getPremieredAsW3C(self) -> "str":
        r"""getPremieredAsW3C(self) -> XBMCAddon::String"""
        ...

    def getFirstAired(self) -> "str":
        r"""getFirstAired(self) -> XBMCAddon::String"""
        ...

    def getFirstAiredAsW3C(self) -> "str":
        r"""getFirstAiredAsW3C(self) -> XBMCAddon::String"""
        ...

    def getTrailer(self) -> "str":
        r"""getTrailer(self) -> XBMCAddon::String"""
        ...

    def getArtist(self) -> "typing.List[str]":
        r"""getArtist(self) -> std::vector< std::string,std::allocator< std::string > >"""
        ...

    def getAlbum(self) -> "str":
        r"""getAlbum(self) -> XBMCAddon::String"""
        ...

    def getTrack(self) -> "int":
        r"""getTrack(self) -> int"""
        ...

    def getDuration(self) -> "int":
        r"""getDuration(self) -> unsigned int"""
        ...

    def getResumeTime(self) -> "float":
        r"""getResumeTime(self) -> double"""
        ...

    def getResumeTimeTotal(self) -> "float":
        r"""getResumeTimeTotal(self) -> double"""
        ...

    def getUniqueID(self, key: "typing.Optional[str]") -> "str":
        r"""getUniqueID(self, key) -> XBMCAddon::String"""
        ...

    def setUniqueID(self, *args, **kwargs) -> "None":
        r"""setUniqueID(self, uniqueid, type="", isdefault=False)"""
        ...

    def setUniqueIDs(self, *args, **kwargs) -> "None":
        r"""setUniqueIDs(self, uniqueIDs, defaultuniqueid="")"""
        ...

    def setDbId(self, dbid: "int") -> "None":
        r"""setDbId(self, dbid)"""
        ...

    def setYear(self, year: "int") -> "None":
        r"""setYear(self, year)"""
        ...

    def setEpisode(self, episode: "int") -> "None":
        r"""setEpisode(self, episode)"""
        ...

    def setSeason(self, season: "int") -> "None":
        r"""setSeason(self, season)"""
        ...

    def setSortEpisode(self, sortepisode: "int") -> "None":
        r"""setSortEpisode(self, sortepisode)"""
        ...

    def setSortSeason(self, sortseason: "int") -> "None":
        r"""setSortSeason(self, sortseason)"""
        ...

    def setEpisodeGuide(self, episodeguide: "str") -> "None":
        r"""setEpisodeGuide(self, episodeguide)"""
        ...

    def setTop250(self, top250: "int") -> "None":
        r"""setTop250(self, top250)"""
        ...

    def setSetId(self, setid: "int") -> "None":
        r"""setSetId(self, setid)"""
        ...

    def setTrackNumber(self, tracknumber: "int") -> "None":
        r"""setTrackNumber(self, tracknumber)"""
        ...

    def setRating(self, *args, **kwargs) -> "None":
        r"""setRating(self, rating, votes=0, type="", isdefault=False)"""
        ...

    def setRatings(self, *args, **kwargs) -> "None":
        r"""setRatings(self, ratings, defaultrating="")"""
        ...

    def setUserRating(self, userrating: "int") -> "None":
        r"""setUserRating(self, userrating)"""
        ...

    def setPlaycount(self, playcount: "int") -> "None":
        r"""setPlaycount(self, playcount)"""
        ...

    def setMpaa(self, mpaa: "str") -> "None":
        r"""setMpaa(self, mpaa)"""
        ...

    def setPlot(self, plot: "str") -> "None":
        r"""setPlot(self, plot)"""
        ...

    def setPlotOutline(self, plotoutline: "str") -> "None":
        r"""setPlotOutline(self, plotoutline)"""
        ...

    def setTitle(self, title: "str") -> "None":
        r"""setTitle(self, title)"""
        ...

    def setOriginalTitle(self, originaltitle: "str") -> "None":
        r"""setOriginalTitle(self, originaltitle)"""
        ...

    def setOriginalLanguage(self, language: "str") -> "bool":
        r"""setOriginalLanguage(self, language) -> bool"""
        ...

    def setSortTitle(self, sorttitle: "str") -> "None":
        r"""setSortTitle(self, sorttitle)"""
        ...

    def setTagLine(self, tagline: "str") -> "None":
        r"""setTagLine(self, tagline)"""
        ...

    def setTvShowTitle(self, tvshowtitle: "str") -> "None":
        r"""setTvShowTitle(self, tvshowtitle)"""
        ...

    def setTvShowStatus(self, status: "str") -> "None":
        r"""setTvShowStatus(self, status)"""
        ...

    def setGenres(self, genre: "typing.List[str]") -> "None":
        r"""setGenres(self, genre)"""
        ...

    def setCountries(self, countries: "typing.List[str]") -> "None":
        r"""setCountries(self, countries)"""
        ...

    def setDirectors(self, directors: "typing.List[str]") -> "None":
        r"""setDirectors(self, directors)"""
        ...

    def setStudios(self, studios: "typing.List[str]") -> "None":
        r"""setStudios(self, studios)"""
        ...

    def setWriters(self, writers: "typing.List[str]") -> "None":
        r"""setWriters(self, writers)"""
        ...

    def setDuration(self, duration: "int") -> "None":
        r"""setDuration(self, duration)"""
        ...

    def setPremiered(self, premiered: "str") -> "None":
        r"""setPremiered(self, premiered)"""
        ...

    def setSet(self, set: "str") -> "None":
        r"""setSet(self, set)"""
        ...

    def setSetOverview(self, setoverview: "str") -> "None":
        r"""setSetOverview(self, setoverview)"""
        ...

    def setTags(self, tags: "typing.List[str]") -> "None":
        r"""setTags(self, tags)"""
        ...

    def setVideoAssetTitle(self, videoAssetTitle: "str") -> "None":
        r"""setVideoAssetTitle(self, videoAssetTitle)"""
        ...

    def setProductionCode(self, productioncode: "str") -> "None":
        r"""setProductionCode(self, productioncode)"""
        ...

    def setFirstAired(self, firstaired: "str") -> "None":
        r"""setFirstAired(self, firstaired)"""
        ...

    def setLastPlayed(self, lastplayed: "str") -> "None":
        r"""setLastPlayed(self, lastplayed)"""
        ...

    def setAlbum(self, album: "str") -> "None":
        r"""setAlbum(self, album)"""
        ...

    def setVotes(self, votes: "int") -> "None":
        r"""setVotes(self, votes)"""
        ...

    def setTrailer(self, trailer: "str") -> "None":
        r"""setTrailer(self, trailer)"""
        ...

    def setPath(self, path: "str") -> "None":
        r"""setPath(self, path)"""
        ...

    def setFilenameAndPath(self, filenameandpath: "str") -> "None":
        r"""setFilenameAndPath(self, filenameandpath)"""
        ...

    def setIMDBNumber(self, imdbnumber: "str") -> "None":
        r"""setIMDBNumber(self, imdbnumber)"""
        ...

    def setDateAdded(self, dateadded: "str") -> "None":
        r"""setDateAdded(self, dateadded)"""
        ...

    def setMediaType(self, mediatype: "str") -> "None":
        r"""setMediaType(self, mediatype)"""
        ...

    def setShowLinks(self, showlinks: "typing.List[str]") -> "None":
        r"""setShowLinks(self, showlinks)"""
        ...

    def setArtists(self, artists: "typing.List[str]") -> "None":
        r"""setArtists(self, artists)"""
        ...

    def setCast(self, actors: "typing.List[Actor]") -> "None":
        r"""setCast(self, actors)"""
        ...

    def setResumePoint(self, time: "float", totaltime: "float"=0.0) -> "None":
        r"""setResumePoint(self, time, totaltime=0.0)"""
        ...

    def addSeason(self, *args, **kwargs) -> "None":
        r"""addSeason(self, number, name="", plot="")"""
        ...

    def addSeasons(self, seasons: "typing.List[typing.Tuple[int, str, str]]") -> "None":
        r"""addSeasons(self, seasons)"""
        ...

    def addVideoStream(self, stream: "VideoStreamDetail") -> "None":
        r"""addVideoStream(self, stream)"""
        ...

    def addAudioStream(self, stream: "AudioStreamDetail") -> "None":
        r"""addAudioStream(self, stream)"""
        ...

    def addSubtitleStream(self, stream: "SubtitleStreamDetail") -> "None":
        r"""addSubtitleStream(self, stream)"""
        ...

    def addAvailableArtwork(self, *args, **kwargs) -> "None":
        r"""addAvailableArtwork(self, url, arttype="", preview="", referrer="", season=-1)"""
        ...

    def setAvailableFanart(self, images: "typing.List[typing.Dict[str, str]]") -> "None":
        r"""setAvailableFanart(self, images)"""
        ...
class Keyboard(object):


    def __init__(self, *args, **kwargs):
        ...

    def doModal(self, autoclose: "int"=0) -> "None":
        r"""doModal(self, autoclose=0)"""
        ...

    def setDefault(self, *args, **kwargs) -> "None":
        r"""setDefault(self, line=)"""
        ...

    def setHiddenInput(self, hidden: "bool"=False) -> "None":
        r"""setHiddenInput(self, hidden=False)"""
        ...

    def setHeading(self, heading: "str") -> "None":
        r"""setHeading(self, heading)"""
        ...

    def getText(self) -> "str":
        r"""getText(self) -> XBMCAddon::String"""
        ...

    def isConfirmed(self) -> "bool":
        r"""isConfirmed(self) -> bool"""
        ...
class PlayList(object):


    def __init__(self, playList: "int"):
        ...

    def getPlayListId(self) -> "int":
        r"""getPlayListId(self) -> int"""
        ...

    def add(self, url: "str", listitem: "ListItem"=None, index: "int"=-1) -> "None":
        r"""add(self, url, listitem=None, index=-1)"""
        ...

    def load(self, filename: "typing.Optional[str]") -> "bool":
        r"""load(self, filename) -> bool"""
        ...

    def remove(self, filename: "typing.Optional[str]") -> "None":
        r"""remove(self, filename)"""
        ...

    def clear(self) -> "None":
        r"""clear(self)"""
        ...

    def size(self) -> "int":
        r"""size(self) -> int"""
        ...

    def shuffle(self) -> "None":
        r"""shuffle(self)"""
        ...

    def unshuffle(self) -> "None":
        r"""unshuffle(self)"""
        ...

    def getposition(self) -> "int":
        r"""getposition(self) -> int"""
        ...

    def __getitem__(self, i: "int") -> "ListItem":
        r"""__getitem__(self, i) -> XBMCAddon::xbmcgui::ListItem *"""
        ...

    def __len__(self) -> "int":
        r"""__len__(self) -> long"""
        ...
class Monitor(object):


    def __init__(self):
        ...

    def onSettingsChanged(self) -> "None":
        r"""onSettingsChanged(self)"""
        ...

    def onScreensaverActivated(self) -> "None":
        r"""onScreensaverActivated(self)"""
        ...

    def onScreensaverDeactivated(self) -> "None":
        r"""onScreensaverDeactivated(self)"""
        ...

    def onDPMSActivated(self) -> "None":
        r"""onDPMSActivated(self)"""
        ...

    def onDPMSDeactivated(self) -> "None":
        r"""onDPMSDeactivated(self)"""
        ...

    def onScanStarted(self, library: "str") -> "None":
        r"""onScanStarted(self, library)"""
        ...

    def onScanFinished(self, library: "str") -> "None":
        r"""onScanFinished(self, library)"""
        ...

    def onCleanStarted(self, library: "str") -> "None":
        r"""onCleanStarted(self, library)"""
        ...

    def onCleanFinished(self, library: "str") -> "None":
        r"""onCleanFinished(self, library)"""
        ...

    def onNotification(self, sender: "str", method: "str", data: "str") -> "None":
        r"""onNotification(self, sender, method, data)"""
        ...

    def waitForAbort(self, timeout: "float"=-1) -> "bool":
        r"""waitForAbort(self, timeout=-1) -> bool"""
        ...

    def abortRequested(self) -> "bool":
        r"""abortRequested(self) -> bool"""
        ...
