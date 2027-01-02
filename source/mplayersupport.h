/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * mplayersupport.h
 *
 * What WiiMC and MPlayer call on each other
 ***************************************************************************/

#ifndef _MPLAYERSUPPORT_H_
#define _MPLAYERSUPPORT_H_

void AllocMPlayerBuffer();
void StartMPlayerCacheThread();
bool InitMPlayer();
void LoadMPlayerFile();
void ResumeMPlayerFile();
void StopMPlayerFile();

extern "C" {

bool FindNextFile(bool load);
void SetMPlayerSettings();
void SetMPlayerLanguages();
const char *wiiDVDLanguage();
void LoadSubtitleFont(int mono);
void SuspendCacheThread();
void ResumeCacheThread();
bool CacheThreadSuspended();
bool wiiIsWiiU();

extern int controlledbygui;
int mplayer_main(); // in mplayer.c

void wiiLoadFile(char *filename, char *partitionlabel);
void wiiGotoGui();
void wiiPause();
bool wiiIsPaused();
bool wiiCanSeek();
float wiiGetSpeed();
void wiiSetStartPos(double sec);
void wiiExpectSubtitles(int expect);
int wiiAudioTracks(int *aid, char (*name)[48], int max);
int wiiAudioTrack();
void wiiSetAudioTrack(int aid);
int wiiSubtitles(char (*name)[48], int max);
int wiiSubtitleTrack();
void wiiSetSubtitleTrack(int pos);
int wiiLoadSubtitleFile(const char *file);
void wiiShowSubtitleFile(int n);
bool wiiIsPlaying();
void wiiMute();
void wiiSetSeekBackward(int sec);
void wiiSetSeekForward(int sec);
void wiiSeekPos(int sec);
void wiiFastForward();
void wiiRewind();
void wiiSync();
bool wiiIsLive();
double wiiGetTimeLength();
double wiiGetTimePos();
void wiiGetTimeDisplay(char *buf);
void wiiGetDroppedFrames(char *buf);
void wiiGetMemory(char *buf);
void wiiGetFPS(char *buf);
void wiiSetDVDDevice(char *dev);
bool wiiAudioOnly();
bool wiiAudioFileLoaded();
void wiiWantPicture(bool wanted);
char * wiiGetMetaTitle();
char * wiiGetMetaArtist();
char * wiiGetMetaAlbum();
char * wiiGetMetaYear();
void wiiDVDNav(int cmd);
//! x and y are a position on a screen of width x height
void wiiUpdatePointer(int x, int y, int width, int height);
bool wiiInDVDMenu();
void wiiSetCacheFill(int fill);
void wiiSetVolNorm();
void wiiSetVolNorm0();
void wiiSetVolNorm1();
void wiiSetVolNorm2();
void wiiSetVidFull();
void wiiSetScreenNorm();
void wiiSetFullScreen();
void wiiSetDf();
void SetDf();
void SetDfOff();
void wiiSet576p();
void Set576p();
void Set576pOff();
void wiiSetVIscale();
void SetVIscale();
void SetVIscaleback();
void wiiSetDoubleStrike();
void SetDoubleStrike();
void SetDoubleStrikeOff();
void wiiSetAssOff();
void wiiAssOff();
void wiiBStyleOverride();
void wiiForceStyle(int borderstyle);
void wiiShadowOverride();
void wiiForceShadow(float shadow);
void wiiOutlineOverride();
void wiiForceOutline(float outline);
void wiiBoldFont();
void wiiForceBold();
void wiiUseAltFont();
void wiiMainFont();
void wiiTHP();
void wiiSFD();
void wiiSetLoopOn();
void wiiSpecialLoops(int val);
void nightfade_cb();
void nofade_cb();
void wiiSetTiledVar();
void wiiSetTiledAuto();
void wiiSetTiledOFF();
void wiiSetOnlineCacheFill(int fill);
void wiiSetAutoResume(int enable);
void wiiSetVolume(int vol);
void wiiSetProperty(int cmd, float val);
void wiiSetCodepage(char *cp);
void wiiSetAudioLanguage(char *lang);
void wiiSetSubtitleLanguage(char *lang);
void wiiSetSubtitleColor(char *color);
void wiiSetSubtitleSize(float size);
bool wiiFindRestorePoint(char *filename, char *partitionlabel);
void wiiLoadRestorePoints(char *buffer, int size);
char * wiiSaveRestorePoints(char *path);

}

#endif
