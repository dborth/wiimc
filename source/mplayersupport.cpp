/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * mplayersupport.cpp
 *
 * Runs MPlayer: its threads and buffer, loading and stopping files, and
 * handing WiiMC's settings to it
 ***************************************************************************/

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ogcsys.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#include "drivers/Platform.h"
#include "mplayersupport.h"
#include "gui.h"
#include "utils/gettext.h"
#include "utils/mem2_manager.h"
#include "video.h"
#include "menu.h"
#include "filelist.h"
#include "fileop.h"
#include "filebrowser.h"
#include "musicplaylist.h"
#include "wiimc.h"
#include "settings.h"
#include "youtube.h"
#include "worker.h"

#include "input/input.h"
#include "osdep/gx_supp.h"

extern "C" {
extern char *network_useragent;
extern char *audio_stream; // MPlayer's -audiofile
extern void *mplayercachethread(void *arg);
}

char MPLAYER_DATADIR[512];
char MPLAYER_CONFDIR[512];
char MPLAYER_LIBDIR[512];
char MPLAYER_CSSDIR[512];

// read by MPlayer
int subtitleFontFound = 0;
int sync_interlace = 0;
int use_lavf = 0;

static bool settingsSet = false;

// MPlayer buffer
#define MPLAYER_BUFFER_SIZE (8*1024*1024)
unsigned char *global_buffer=NULL;

// MPlayer threads
#define MPLAYER_STACKSIZE (512*1024)
#define CACHE_STACKSIZE (64*1024) // a TLS reconnect takes about 45 KB
// never deleted: a Thread joins when destroyed, and these never return
static Thread *playerThread = new Thread;
static Thread *cacheThread = new Thread;

/****************************************************************************
 * Buffer and cache thread, set up once at startup
 ***************************************************************************/
void AllocMPlayerBuffer()
{
    // the area's heap keeps its own bookkeeping, so the buffer needs room to spare
    AddMem2Area (MPLAYER_BUFFER_SIZE + 1024, MEM2_MPLAYER_BUFFER);
    global_buffer = (unsigned char *)mem2_malloc(MPLAYER_BUFFER_SIZE, MEM2_MPLAYER_BUFFER);
}

void StartMPlayerCacheThread()
{
    cacheThread->start(mplayercachethread, nullptr, CACHE_STACKSIZE, ThreadPriority::MediaStream);
}

extern "C" {
// called by the cache thread on itself, between streams
void SuspendCacheThread()
{
    if(platform->getThread())
        cacheThread->suspend();
    else
        while(true) // the platform has shut down: nothing resumes it
            usleep(100000);
}

void ResumeCacheThread()
{
    cacheThread->resume();
}

bool CacheThreadSuspended()
{
    return cacheThread->isSuspended();
}

bool wiiIsWiiU()
{
    return platform->isWiiU();
}
}

/* Pick a random video on the current list */
static int *shuffleList_vid = NULL;
static int shuffleIndex_vid = -1;
//extern int find_prob;

static LISTENTRY *VideoPlaylistGetNextShuffle()
{
    if(shuffleIndex_vid == -1 || shuffleIndex_vid >= browserVideos.numEntries)
    {
        // populate new list
        int i, n, t;
        int num = browserVideos.numEntries;

        mem2_free(shuffleList_vid, MEM2_BROWSER);
        shuffleList_vid = (int *)mem2_malloc(num*sizeof(int), MEM2_BROWSER);

        for(i=0; i < num; i++)
            shuffleList_vid[i] = i;

        // shuffle the list
        for(i = 0; i < num-1; i++)
        {
            n = rand() / (RAND_MAX/(num-i) + 1);

            // swap
            t = shuffleList_vid[i];
            shuffleList_vid[i] = shuffleList_vid[i+n];
            shuffleList_vid[i+n] = t;
        }
        shuffleIndex_vid = 0;
    }

    LISTENTRY *s = browserVideos.first;
    for(int i=0; i < shuffleList_vid[shuffleIndex_vid]; i++)
        s = s->next;
    shuffleIndex_vid++;

    return s;
}
/****************************************************************************
 * MPlayer interface
 ***************************************************************************/
extern "C" bool FindNextFile(bool load)
{
    nowPlayingSet = false;

    if(menuMode == 0 && menuCurrent == MENU_BROWSE_MUSIC)
    {
        // go and highlight the file
        selectLoadedFile = true;
        // clear any play icons
        for(int n=0; n < browser.numEntries; n++)
        {
            BROWSERENTRY *i = &browserList[n];

            if(i->icon == ICON_PLAY)
            {
                if(MusicPlaylistFind(i))
                    i->icon = ICON_FILE_CHECKED;
                else
                    i->icon = ICON_FILE;
            }
        }
        findLoadedFile = 2; // trigger file browser update
    }

    if(controlledbygui == 2) // file termination requested, do not load another file
        return false;

    if(controlledbygui == 0) // playing a video
    {
        if(!load)
            return false;

        if(!WiiSettings.autoPlayNextVideo || (!browserVideos.selIndex && WiiSettings.autoPlayNextVideo <= AUTOPLAY_ON))
        {
            loadedFile[0] = 0;
            loadedFileDisplay[0] = 0;
            ResetVideos();
            // Exit after loading autobooted file
            if(AutobootExit) {
                VIDEO_SetBlack (TRUE);
                platform->triggerExit();
            }
            // IF THERE IS ONLY ONE VIDEO IT WILL END UP GOING HERE AND SHUFFLE WILL FAIL!
            // Shuffle, Loop, and Continuous are included, but only Shuffle needs this.
            return false;
        }
        else
        {
            // Continuous: If the last video is over, start from the first video
            if(WiiSettings.autoPlayNextVideo == AUTOPLAY_CONTINUOUS && browserVideos.selIndex == NULL)
                browserVideos.selIndex = browserVideos.first;

            if(WiiSettings.autoPlayNextVideo != AUTOPLAY_SHUFFLE)
                strcpy(loadedFile, browserVideos.selIndex->file);
            browserVideos.selIndex = WiiSettings.autoPlayNextVideo == AUTOPLAY_SHUFFLE ?
                        VideoPlaylistGetNextShuffle() : browserVideos.selIndex->next;

            // Lower this to get the second video shuffled, instead of the third
            if(WiiSettings.autoPlayNextVideo == AUTOPLAY_SHUFFLE)
                strcpy(loadedFile, browserVideos.selIndex->file);

            char *start = strrchr(loadedFile,'/');
            char ext[7];
            GetExt(loadedFile, ext);

            // THP doesn't support seek, yet the demuxer enables it
            if(strcasecmp(ext, "thp") == 0)
                wiiTHP();

            if(strcasecmp(ext, "sfd") == 0) {
                use_lavf = 1;
                wiiSFD();
            } else if(use_lavf == 1) {
                use_lavf = 0;
                wiiSFD();
            }

            //if(WiiSettings.nativeLoops > 0)
                wiiSpecialLoops(WiiSettings.nativeLoops);

            // use part after last / for display name, if it's not already the end of the string
            if(start != NULL && start[1] != 0)
            {
                start++;
                snprintf(loadedFileDisplay, 127, "%s", start);
            }
            else
            {
                snprintf(loadedFileDisplay, 127, "%s", loadedFile);
            }
        }
    }
    else
    {
        if(browserMusic.numEntries == 0 || (WiiSettings.playOrder == PLAY_SINGLE && browserMusic.selIndex != NULL))
        {
            browserMusic.selIndex = NULL;
            return false;
        }
        if(WiiSettings.playOrder == PLAY_THROUGH)
        {
            if(browserMusic.selIndex == NULL)
                return false;

            browserMusic.selIndex = browserMusic.selIndex->next;

            if(browserMusic.selIndex == NULL)
                return false;
        }
        else if(browserMusic.selIndex == NULL)
        {
            browserMusic.selIndex = browserMusic.first;
        }
        else if(WiiSettings.playOrder == PLAY_CONTINUOUS)
        {
            browserMusic.selIndex = browserMusic.selIndex->next;

            if(browserMusic.selIndex == NULL)
                browserMusic.selIndex = browserMusic.first;
        }
        else if(WiiSettings.playOrder == PLAY_SHUFFLE)
        {
            browserMusic.selIndex = MusicPlaylistGetNextShuffle();
        }
        sprintf(loadedFile, "%s", browserMusic.selIndex->file);
    }

    if(load)
    {
        // wait for directory parsing to finish (to find subtitles)
        // Needs testing
        while(WiiSettings.subtitleVisibility && !ParseDone())
            GuiFrame();

        char *partitionlabel = GetPartitionLabel(loadedFile);

        wiiLoadFile(loadedFile, partitionlabel);
    }

    if(controlledbygui == 1)
        FindFile(); // try to find this file

    return true;
}

static void *MPlayerThread(void *)
{
    mplayer_main();
    return NULL;
}

u8 *font_mem = NULL;
u8 *mono_mem = NULL;
unsigned font_mem_size = 0;
unsigned mono_mem_size = 0;
int have_mono = 0;
static char subFontPath[MAXPATHLEN];
static char monoFontPath[MAXPATHLEN];

/****************************************************************************
 * LoadSubtitleFont
 *
 * Reads subfont.ttf or monospace.ttf into MEM2 the first time libass needs
 * it, so a font costs nothing until a subtitle is drawn. On failure the
 * font is marked missing and libass falls back to the built-in one.
 ***************************************************************************/
extern "C" void LoadSubtitleFont(int mono)
{
    u8 **mem = mono ? &mono_mem : &font_mem;
    unsigned *memSize = mono ? &mono_mem_size : &font_mem_size;
    int *found = mono ? &have_mono : &subtitleFontFound;

    if(*mem || !*found)
        return;

    FILE *fp = fopen(mono ? monoFontPath : subFontPath, "rb");
    if(fp)
    {
        fseeko(fp, 0, SEEK_END);
        *memSize = ftello(fp);
        *mem = (u8 *)mem2_memalign(32, *memSize, MEM2_OTHER);
        fseeko(fp, 0, SEEK_SET);
        if(*mem && fread(*mem, 1, *memSize, fp) != *memSize)
        {
            mem2_free(*mem, MEM2_OTHER);
            *mem = NULL;
        }
        fclose(fp);
    }
    if(!*mem)
        *found = 0;
}

bool InitMPlayer()
{
    static bool init = false;
    if(init) return true;

    if(appPath[0] == 0)
    {
        InfoPrompt("Unable to Initialize MPlayer", "Unable to find a valid working path");
        return false;
    }

    if(chdir(appPath) != 0)
    {
        char msg[1024];
        snprintf(msg, sizeof(msg), "%s %s", gettext("Unable to change path to"), appPath);
        InfoPrompt("Unable to Initialize MPlayer", msg);
        return false;
    }

    // check if subtitle font files exist; LoadSubtitleFont reads them when needed
    struct stat st;
    snprintf(subFontPath, sizeof(subFontPath), "%s/subfont.ttf", appPath);
    snprintf(monoFontPath, sizeof(monoFontPath), "%s/monospace.ttf", appPath);

    if(stat(subFontPath, &st) == 0)
        subtitleFontFound = 1;
    if(stat(monoFontPath, &st) == 0)
        have_mono = 1;

    snprintf(MPLAYER_DATADIR, sizeof(MPLAYER_DATADIR), "%s", appPath);
    snprintf(MPLAYER_CONFDIR, sizeof(MPLAYER_CONFDIR), "%s", appPath);
    snprintf(MPLAYER_LIBDIR, sizeof(MPLAYER_LIBDIR), "%s", appPath);
    snprintf(MPLAYER_CSSDIR, sizeof(MPLAYER_CSSDIR), "%s/css", appPath);
    DIR *dir = opendir(MPLAYER_CSSDIR);

    if(!dir && mkdir(MPLAYER_CSSDIR, 0777) != 0)
        sprintf(MPLAYER_CSSDIR, "off");
    else
        closedir(dir);

    setenv("HOME", MPLAYER_DATADIR, 1);
    setenv("DVDCSS_CACHE", MPLAYER_CSSDIR, 1);
    setenv("DVDCSS_METHOD", "key", 1);
    setenv("DVDCSS_VERBOSE", "0", 1);
    setenv("DVDREAD_VERBOSE", "0", 1);
    setenv("DVDCSS_RAW_DEVICE", "/dev/di", 1);

    char agent[30];
    sprintf(agent, "%s/%s (IOS%d)", APPNAME, APPVERSION, IOS_GetVersion());
    network_useragent = mem2_strdup(agent, MEM2_OTHER);

    playerThread->start(MPlayerThread, nullptr, MPLAYER_STACKSIZE, ThreadPriority::MediaDecode);

    init = true;
    return true;
}

void LoadMPlayerFile()
{
    StopDeviceChecking();

    if(!WiiSettings.subtitleVisibility)
        HaltParseThread();

    settingsSet = false;
    nowPlayingSet = false;
    controlledbygui = 2; // signal any previous file to end
    sync_interlace = 0; // reset interlace-handling flag

    // wait for previous file to end
    while(controlledbygui == 2)
        GuiFrame();

    char *partitionlabel;
    char ext[7];
    GetExt(loadedFile, ext);

    wiiSetDVDDevice(NULL);

    if(strlen(ext) > 0 &&
        (strcasecmp(ext, "iso") == 0 || strcasecmp(ext, "ifo") == 0))
    {
        //handled in MPEG demuxer
    /*  if(WiiSettings.dvdSyncType == 1)
            sync_interlace = 1;
        else if(WiiSettings.dvdSyncType == 2)
            sync_interlace = 2; */
        if(strcasecmp(ext, "ifo") == 0)
        {
            char *end = strrchr(loadedFile, '/');
            *end = 0; // strip filename
        }
        wiiSetDVDDevice(loadedFile);
        if(WiiSettings.dvdMenu == 0)
            sprintf(loadedFile, "dvdnav://");
        else
            sprintf(loadedFile, "dvdnav://%d", WiiSettings.dvdMenu);
        partitionlabel = NULL;
    }
/*  else if(strlen(ext) > 0 && (strcasecmp(ext, "iso") == 0 || strcasecmp(ext, "ifo") == 0))
    {
        // After title selecting, this code has become useless.
        if(WiiSettings.dvdSyncType == 1)
            sync_interlace = 1;
        else if(WiiSettings.dvdSyncType == 2)
            sync_interlace = 2;
        partitionlabel = GetPartitionLabel(loadedFile);
    } */
    else
    {
        if (strncmp(loadedFile, "dvd://", 6) == 0 || strncmp(loadedFile, "dvdnav://", 9) == 0) {
            //this is now set automatically in the MPEG demuxer
        /*  if(WiiSettings.dvdSyncType == 1)
                sync_interlace = 1;
            else if(WiiSettings.dvdSyncType == 2)
                sync_interlace = 2;*/

            wiiSetDVDDevice(loadedDevice);
        }
        partitionlabel = GetPartitionLabel(loadedFile);
    }

    // THP doesn't support seek, yet the demuxer enables it
    if(strcasecmp(ext, "thp") == 0)
        wiiTHP();

    if(strcasecmp(ext, "sfd") == 0) {
        use_lavf = 1;
        wiiSFD();
    } else if(use_lavf == 1) {
        use_lavf = 0;
        wiiSFD();
    }

    //if(WiiSettings.nativeLoops > 0)
        wiiSpecialLoops(WiiSettings.nativeLoops);

    // wait for directory parsing to finish (to find subtitles)
    while(WiiSettings.subtitleVisibility && !ParseDone())
        GuiFrame();

    // A video from RiiTube's YouTube lists: ask YouTube for its link here,
    // which starts at once, and keep RiiTube's link if YouTube refuses.
    // The link only works from this Wii and is too long for loadedFile.
    char ytid[32];
    char *ytlink = NULL;

    YouTubeForget(); // what the last YouTube video had

    // unless the YouTube screen is set to use RiiTube alone; then only the
    // video's length comes from YouTube, while it plays
    if(YouTubeRiiTubeId(loadedFile, ytid, sizeof(ytid)))
    {
        if(YouTubeUseRiiTube())
            YouTubeLengthFor(ytid);
        else
        {
            ytlink = (char *)malloc(4096);
            bool resolved = false;

            if(ytlink)
                RunWithGuiUpdates([&]() { resolved = YouTubeResolve(ytid, ytlink, 4096, NULL, 0); });

            if(!resolved)
            {
                free(ytlink);
                ytlink = NULL;
            }
        }
    }

    // YouTube's sound comes as a stream of its own above 360p, or in another
    // language; any other file has its sound in it
    free(audio_stream);
    audio_stream = ytlink && YouTubeAudioUrl() ? strdup(YouTubeAudioUrl()) : NULL;

    // its captions can be picked while it plays
    wiiExpectSubtitles(ytlink && YouTubeCaptionCount() > 0);

    // set new file to load
    wiiLoadFile(ytlink ? ytlink : loadedFile, partitionlabel);
    free(ytlink);

    while(controlledbygui != 0)
        GuiFrame();
}

void ResumeMPlayerFile()
{
    DisableRumble();
    StopDeviceChecking();
    HaltParseThread();
    settingsSet = false;
    nowPlayingSet = false;
    controlledbygui = 0;
}

void StopMPlayerFile()
{
    controlledbygui = 2; // signal any previous file to end
}

void wiiSetVolNorm()
{
    if (WiiSettings.audioNorm == 1)
        wiiSetVolNorm1();
    else if (WiiSettings.audioNorm == 2)
        wiiSetVolNorm2();
}

void wiiSetVidFull()
{
    if (WiiSettings.videoFull == 1)
        wiiSetFullScreen();
    else
        wiiSetScreenNorm();

    GX_SetScreenPos(WiiSettings.videoXshift, WiiSettings.videoYshift,
        CONF_GetAspectRatio() == CONF_ASPECT_4_3 ? WiiSettings.videoFull ? WiiSettings.videoZoomHor * 1.335
            : WiiSettings.videoZoomHor : WiiSettings.videoZoomHor, WiiSettings.videoZoomVert);
}

void wiiSetDf()
{
    if (WiiSettings.videoDf == 1)
        SetDf();
}

void wiiSetVIscale()
{
    if (WiiSettings.viWidth == 1)
        SetVIscale();
}

void wiiSetDoubleStrike()
{
    if (WiiSettings.doubleStrike == 1) {
        SetDoubleStrike();
        WiiSettings.videoDf = 0;
        if(WiiSettings.viWidth == 1)
            SetVIscale();
        else
            SetVIscaleback();
    }
}

void wiiSet576p()
{
    if (WiiSettings.force576p == 1) {
        Set576p();
        //WiiSettings.videoDf = 0;
        if(WiiSettings.viWidth == 1)
            SetVIscale();
        else
            SetVIscaleback();
    }
}

void wiiSetAssOff()
{
    if (WiiSettings.libass == 0)
        wiiAssOff();
}

void wiiBStyleOverride()
{
    if (WiiSettings.borderstyle > 0)
        wiiForceStyle(WiiSettings.borderstyle);
}

void wiiOutlineOverride()
{
    if (WiiSettings.outline > -1)
        wiiForceOutline(WiiSettings.outline);
}

void wiiShadowOverride()
{
    if (WiiSettings.shadow > -1)
        wiiForceShadow(WiiSettings.shadow);
}

void wiiBoldFont()
{
    if (WiiSettings.bold == 1)
        wiiForceBold();
}

void wiiExtraFont()
{
    if (WiiSettings.monofont == 1)
        wiiUseAltFont();
}

extern "C" {
// MPlayer picks the audio and subtitle tracks when it opens a file, before
// SetMPlayerSettings() runs, so it calls this itself for each file
void SetMPlayerLanguages()
{
    char audioLang[14] = { 0 };
    char subtitleLang[14] = { 0 };

    if(WiiSettings.audioLanguage[0] != 0)
        sprintf(audioLang, "%s,%s,en,eng",
            WiiSettings.audioLanguage, languages[GetLangIndex(WiiSettings.audioLanguage)].abbrev2);
    if(WiiSettings.subtitleLanguage[0] != 0)
        sprintf(subtitleLang, "%s,%s,en,eng",
            WiiSettings.subtitleLanguage, languages[GetLangIndex(WiiSettings.subtitleLanguage)].abbrev2);

    wiiSetAudioLanguage(audioLang);
    wiiSetSubtitleLanguage(subtitleLang);
}

// the Wii's system language, as the two-letter code DVDs label tracks with
const char *wiiDVDLanguage()
{
    switch(CONF_GetLanguage())
    {
        case CONF_LANG_JAPANESE:     return "ja";
        case CONF_LANG_GERMAN:       return "de";
        case CONF_LANG_FRENCH:       return "fr";
        case CONF_LANG_SPANISH:      return "es";
        case CONF_LANG_ITALIAN:      return "it";
        case CONF_LANG_DUTCH:        return "nl";
        case CONF_LANG_SIMP_CHINESE:
        case CONF_LANG_TRAD_CHINESE: return "zh";
        case CONF_LANG_KOREAN:       return "ko";
        default:                     return "en";
    }
}

void SetMPlayerSettings()
{
    static float aspectRatio=-2;
    if(settingsSet)
        return;

    settingsSet = true;

    char ext[7];
    GetExt(loadedFile, ext);

    wiiSetVidFull();
    wiiSetAutoResume(WiiSettings.autoResume);
    wiiSetVolume(WiiSettings.volume);
    wiiSetSeekBackward(WiiSettings.skipBackward);
    wiiSetSeekForward(WiiSettings.skipForward);
    //wiiSetVideoDelay(WiiSettings.videoDelay);
    wiiSetAssOff();
    wiiBStyleOverride();
    wiiOutlineOverride();
    wiiShadowOverride();
    wiiBoldFont();
    wiiExtraFont();
    wiiSetCacheFill(WiiSettings.cacheFill);
    wiiSetVolNorm();
    wiiSetOnlineCacheFill(WiiSettings.onlineCacheFill);

    if(WiiSettings.autoPlayNextVideo == AUTOPLAY_LOOP) // Loop video setting from mplayer
        wiiSetLoopOn();

    if(strncmp(loadedFile, "dvd", 3) == 0) // always use framedropping for DVD
        wiiSetProperty(MP_CMD_FRAMEDROPPING, FRAMEDROPPING_AUTO);
    else
        wiiSetProperty(MP_CMD_FRAMEDROPPING, WiiSettings.frameDropping);

    if(aspectRatio!=WiiSettings.aspectRatio)
    {
        aspectRatio=WiiSettings.aspectRatio;
        wiiSetProperty(MP_CMD_SWITCH_RATIO, WiiSettings.aspectRatio);
    }

    wiiSetProperty(MP_CMD_AUDIO_DELAY, WiiSettings.audioDelay);

    /* Now using internal font as backup. */
    //if(!subtitleFontFound)
        //wiiSetProperty(MP_CMD_SUB_VISIBILITY, 0);
    //else
        wiiSetProperty(MP_CMD_SUB_VISIBILITY, WiiSettings.subtitleVisibility);

    wiiSetProperty(MP_CMD_SUB_DELAY, WiiSettings.subtitleDelay);

    wiiSetCodepage(WiiSettings.subtitleCodepage);

    SetMPlayerLanguages();
    wiiSetSubtitleColor(WiiSettings.subtitleColor);
    wiiSetSubtitleSize(0.6+(WiiSettings.subtitleSize-1)*0.6); // 1.0-5.0 --> 0.6-3.0
}
}
