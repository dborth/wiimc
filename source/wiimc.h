/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * wiimc.h
 ***************************************************************************/

#ifndef _WIIMC_H_
#define _WIIMC_H_

#include "utils/FreeTypeGX.h"
#include "network.h"

#define APPNAME         "WiiMC"
#define APPVERSION      "4.0.0"
#define APPFOLDER       "wiimc"

enum {
    WIIMC_DEVICE_SD,
    WIIMC_DEVICE_USB,
    WIIMC_DEVICE_DVD,
    WIIMC_DEVICE_SMB,
    WIIMC_DEVICE_FTP,
    WIIMC_DEVICE_INTERNET
};

#define NOTSILENT 0
#define SILENT 1

bool WiiMCSupportedIOS(u32 ios);
bool WiiMCSaneIOS(u32 ios);
void SetSleepTimer();
void ResetSleepTimer();
void CheckSleepTimer();
bool InitMPlayer();
void LoadMPlayerFile();
void ResumeMPlayerFile();
void StopMPlayerFile();
void ActivateExitThread();

extern bool ExitRequested;
extern bool ShutdownRequested;
extern bool AutobootExit;
extern FreeTypeGX *fontSystem[];
extern int subtitleFontFound;
extern char loadedFile[];
extern char loadedDevice[];
extern char loadedFileDisplay[];
extern char appPath[];

extern "C" {

bool FindNextFile(bool load);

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
void wiiUpdatePointer(int x, int y);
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
void fadein_copyfilter();
void fadeout_copyfilter();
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
