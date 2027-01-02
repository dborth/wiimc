/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * wiimc.cpp
 ***************************************************************************/

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ogcsys.h>
#include <unistd.h>
#include <di/di.h>
#include <time.h>

#include "drivers/ogc/wii/WiiPlatform.h"
#include "gui.h"
#include "utils/gettext.h"
#include "utils/mem2_manager.h"
#include "video.h"
#include "networkop.h"
#include "menu.h"
#include "input.h"
#include "filelist.h"
#include "fileop.h"
#include "wiimc.h"
#include "mplayersupport.h"
#include "settings.h"
#include "worker.h"
#include "drivers/FileSystemDriver.h"
#include "osdep/gx_supp.h"

Platform* platform = nullptr;

bool want3DS = false;
static u32 requestedIOS = 0; // "ios" argument

char appPath[1024] = { 0 };
char loadedFile[1024] = { 0 };
char loadedDevice[16] = { 0 };
char loadedFileDisplay[128] = { 0 };
bool AutobootExit = false;
bool isDynamic = false;

/****************************************************************************
 * Sleep timer
 ***************************************************************************/

static u64 sleepStart = 0;

void SetSleepTimer()
{
    if(WiiSettings.sleepTimer == 0)
        sleepStart = 0;
    else
        sleepStart = gettime();
}

void ResetSleepTimer()
{
    sleepStart = 0;
}

void CheckSleepTimer()
{
    if(WiiSettings.sleepTimer == 0 || sleepStart == 0)
        return;

    if(diff_sec(sleepStart, gettime()) > (u32)(WiiSettings.sleepTimer*60))
    {
        platform->requestPowerOff();
        controlledbygui = 2;
    }
}

/*
void show_mem()
{
    printf("m1(%.4f) m2(%.4f)\n",
                                ((float)((char*)SYS_GetArena1Hi()-(char*)SYS_GetArena1Lo()))/0x100000,
                                 ((float)((char*)SYS_GetArena2Hi()-(char*)SYS_GetArena2Lo()))/0x100000);
}*/

bool use32kHz = false;
bool useDumbRP = true;
bool hide240p = false;
bool hide576p = false;
char curTheme[8] = {0};
int cover_fade = 0;
int forceArtVal = 0;
char onlinePLS[256] = {0};
char onlineBNR[256] = {0};

void setOption(char* key, char* valuePointer){
    if(valuePointer[0] == '"') {
        ++valuePointer;
        char* end = strchr(valuePointer, '"');
        if(end)
            *end = 0;
    }

    if(!strcmp("path", key)) {
        snprintf(loadedFile, sizeof(loadedFile), "%s", valuePointer);
        AutobootExit = true;
    } else if(!strcmp("theme", key)) {
        snprintf(curTheme, sizeof(curTheme), "%s", valuePointer);
        if(strcmp(curTheme, "dynamic") == 0)
            isDynamic = true;
    } else if(!strcmp("ios", key)) {
        requestedIOS = atoi(valuePointer);
    } else if(!strcmp("32khz", key)) {
        if(atoi(valuePointer) == 1)
            use32kHz = true;
    } else if(!strcmp("dumbRestorePoints", key)) {
        if(atoi(valuePointer) == 0)
            useDumbRP = false;
    } else if(!strcmp("3ds", key)) {
        if(atoi(valuePointer) == 1)
            want3DS = true;
    } else if(!strcmp("fadeArtwork", key)) {
        if(atoi(valuePointer) > 1)
            cover_fade = atoi(valuePointer);
    } else if(!strcmp("artForceVal", key)) {
        if(atoi(valuePointer) > 0)
            forceArtVal = atoi(valuePointer);
    } else if(!strcmp("onlinePlaylist", key)) {
        snprintf(onlinePLS, sizeof(onlinePLS), "%s", valuePointer);
    } else if(!strcmp("onlineBanners", key)) {
        snprintf(onlineBNR, sizeof(onlineBNR), "%s", valuePointer);
    } else if(!strcmp("hide240p", key)) {
        if(atoi(valuePointer) == 1)
            hide240p = true;
    } else if(!strcmp("hide576p", key)) {
        if(atoi(valuePointer) == 1)
            hide576p = true;
    }
}

void handleConfigPair(char* kv){
    char* vs = kv;
    while(*vs && *vs != ' ' && *vs != '\t' && *vs != ':' && *vs != '=')
            ++vs;
    if(!*vs)
        return; // a key with no value
    *(vs++) = 0;
    while(*vs == ' ' || *vs == '\t' || *vs == ':' || *vs == '=')
            ++vs;

    setOption(kv, vs);
}

/****************************************************************************
 * Main
 ***************************************************************************/
int main(int argc, char *argv[])
{
    // Printing to an unbuffered stream formats into a BUFSIZ array on the
    // stack, and devkitPPC's BUFSIZ is 32 KB. stderr starts unbuffered, so
    // give both streams a small buffer of their own.
    setvbuf(stdout, NULL, _IOLBF, 1024);
    setvbuf(stderr, NULL, _IOLBF, 1024);

    // path sent by the plugin's argument
    if(argc > 1 && (argv[1][0] == 'u' || argv[1][0] == 's' || argv[1][0] == 'h'))
    {
        snprintf(loadedFile, sizeof(loadedFile), "%s", argv[1]);
        AutobootExit = true;
        //VIDEO_SetBlack(FALSE);
    } else {
        int i;
        for(i=1; i<argc; ++i){
            handleConfigPair(argv[i]);
        }
    }

    UpdateDeviceName(loadedFile);

    PlatformConfig config;
    // My usb drive fails to mount if I use 202, only on Wii boot
    config.ios = requestedIOS;

    WiiPlatform *wii = new WiiPlatform();
    platform = wii;
    platform->init(config);

    FindAppPath(); // Initialize SD and USB devices and look for apps/wiimc

    StartNetworkThread(); //to set net heap aside MEM2 area
    usleep(100); //force network thread execution

    AllocMPlayerBuffer();

    u32 size = ( (1024*MAX_HEIGHT)+((MAX_WIDTH-1024)*MAX_HEIGHT) + (1024*(MAX_HEIGHT/2)*2) ) + // textures
                (32*1024); // padding
    AddMem2Area (size, MEM2_VIDEO);
    AddMem2Area (2*1024*1024, MEM2_BROWSER);
    AddMem2Area (6*1024*1024, MEM2_GUI); // image decoding and the menu background
    AddMem2Area (5*1024*1024, MEM2_OTHER); // vars + ttf
    AddMem2Area (.125*1024*1024, MEM2_DESC); // desc test

    GX_AllocTextureMemory();

    InitBrowser();

    // once USB and the network have their memory, as its buffers come from MEM2
    wii->initVideo();
    platform->getVideo()->getMediaVideo()->setClient(playerVideo);
    if(AutobootExit) // the loading of the file shows the screen
        platform->getVideo()->blankFrames(VideoDriver::BLANK_UNTIL_SHOWN);

    SetupPads();

    DefaultSettings(); // set defaults
    srand (time (0)); // random seed

    InitImageDecoder();
    InitFont(font_ttf, font_ttf_size);

    StartMPlayerCacheThread();

    usleep(200);

    StartWorkerThread();

    while(1)
    {
        platform->getVideo()->startMenuVideo();
        WiiMenu();

        if(platform->isExiting())
            break;

        ApplyVideoSettings();
        platform->getVideo()->getMediaVideo()->resetVideo();
        MPlayerMenu();
    }

    // application exiting
    HaltParseThread();
    StopWorkerThread();
    StopDeviceChecking();
    platform->getAudio()->stopMediaAudio();
    platform->requestExit();
}
