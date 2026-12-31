/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * menu.cpp
 * Menu flow routines - handles all menu logic
 ***************************************************************************/

#include <gccore.h>
#include <ogcsys.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ctype.h>
#include <math.h>
#include <map>
#include <wiiuse/wpad.h>
#include <di/di.h>
#include <iso9660.h>
#include <ogc/lwp_watchdog.h>
#include <ogc/machine/processor.h>
#include <dirent.h>

#include "widgets/GuiWidgets.h"
#include "menu.h"
#include "drivers/ogc/wii/WiiPlatform.h"
#include "wiimc.h"
#include "settings.h"
#include "fileop.h"
#include "input.h"
#include "networkop.h"
#include "musicplaylist.h"
#include "filebrowser.h"
#include "youtube_menu.h"
#include "youtube.h"
#include "theme.h"
#include "theme_background.h"
#include "utils/gettext.h"
#include "utils/http.h"
#include "utils/playlog.h"
#include "filelist.h"

extern "C" {
#include "stream/url.h"
#include "input/input.h" // MP_CMD_SPEED_SET
}

u32 getipbyname(char *domain)
{
    //Care should be taken when using net_gethostbyname,
    //it returns a static buffer which makes it not threadsafe
    struct hostent *host = net_gethostbyname(domain);

    if(host == NULL) {
        return 0;
    }

    u32 *ip = (u32*)host->h_addr_list[0];
    return *ip;
}

#define THREAD_SLEEP    200
#define GSTACK          (32768)
#define GUITH_STACK     (32768)

static u8 guistack[GSTACK] ATTRIBUTE_ALIGN (32);
static u8 progressstack[GUITH_STACK] ATTRIBUTE_ALIGN (32);
static u8 screensaverstack[GUITH_STACK] ATTRIBUTE_ALIGN (32);
static u8 creditsstack[GUITH_STACK] ATTRIBUTE_ALIGN (32);

extern char streamtitle[128]; // ICY data (http.c)
extern char streamurl[128]; // ICY data (http.c)
extern char streamname[128]; // ICY data (http.c)
extern int streamtitle_changed;
extern int streamurl_changed;
extern int streamname_changed;
extern int wii_error; // to display a specific error when loading fails
extern char wii_error_text[]; // the reason, when wii_error is 2
extern char lavc_missing_video_feature[];

// frequently used objects

static GuiImageData *navDivider = NULL;
static GuiImageData *btnBottom = NULL;
static GuiImageData *btnBottomOver = NULL;
static GuiImageData *arrowRightSmall = NULL;
GuiImageData *btnOutline = NULL; // the button in the dialogs, plain
GuiImageData *btnOutlineOver = NULL; // and highlighted
static GuiImageData *pointer = NULL;
static GuiImageData *throbber = NULL;
static GuiImageData *progressLeft = NULL;
static GuiImageData *progressMid = NULL;
static GuiImageData *progressRight = NULL;
static GuiImageData *progressEmpty = NULL;
static GuiImageData *progressLongEmpty = NULL;
static GuiImageData *progressLine = NULL;
static GuiImageData *volumeTop = NULL;
static GuiImageData *volumeMid = NULL;
static GuiImageData *volumeBottom = NULL;
static GuiImageData *volumeEmpty = NULL;
static GuiImageData *volumeLine = NULL;
static GuiImage *disabled = NULL;
static GuiTrigger *trigA = NULL;
static GuiTrigger *trigHeldA = NULL;
static GuiTrigger *trigB = NULL;
static GuiTrigger *trigLeft = NULL;
static GuiTrigger *trigRight = NULL;
static GuiTrigger *trigUp = NULL;
static GuiTrigger *trigDown = NULL;
static GuiTrigger *trigMinus = NULL;
static GuiTrigger *trigPlus = NULL;

static GuiButton *videosBtn = NULL;
static GuiButton *musicBtn = NULL;
static GuiButton *dvdBtn = NULL;
static GuiButton *onlineBtn = NULL;
static GuiButton *settingsBtn = NULL;

static GuiImage *videosBtnImg = NULL;
static GuiImage *videosBtnOnImg = NULL;
static GuiImage *musicBtnImg = NULL;
static GuiImage *musicBtnOnImg = NULL;
static GuiImage *dvdBtnImg = NULL;
static GuiImage *dvdBtnOnImg = NULL;
static GuiImage *onlineBtnImg = NULL;
static GuiImage *onlineBtnOnImg = NULL;
static GuiImage *settingsBtnImg = NULL;
static GuiImage *settingsBtnOnImg = NULL;

static GuiButton *logoBtn = NULL;
GuiWindow *mainWindow = NULL; // the YouTube screen draws on it too
static GuiWindow *menuWindow = NULL;
static GuiWindow *mplayerWindow = NULL;
static GuiText *settingText = NULL;
static GuiText *settingText2 = NULL;

// actionbar

static GuiText *statusText = NULL;

static GuiWindow *videobar = NULL;
static GuiWindow *audiobar = NULL;
static GuiWindow *audiobar2 = NULL;

static GuiImageData *actionbarLeft = NULL;
static GuiImageData *actionbarMid = NULL;
static GuiImageData *actionbarRight = NULL;
static GuiImageData *actionbarBackward = NULL;
static GuiImageData *actionbarPause = NULL;
static GuiImageData *actionbarStop = NULL;
static GuiImageData *actionbarSettings = NULL;
static GuiImageData *actionbarPlay = NULL;
static GuiImageData *actionbarForward = NULL;
static GuiImageData *actionbarRotate = NULL;
static GuiImageData *actionbarSingle = NULL;
static GuiImageData *actionbarContinuous = NULL;
static GuiImageData *actionbarShuffle = NULL;
static GuiImageData *actionbarLoop = NULL;
static GuiImageData *actionbarPlaylist = NULL;
static GuiImageData *actionbarClose = NULL;
static GuiImageData *actionbarVolume = NULL;
static GuiImageData *actionbarThrough = NULL;

static GuiImage *videobarLeftImg = NULL;
static GuiImage *videobarMidImg = NULL;
static GuiImage *videobarRightImg = NULL;
static GuiImage *videobarProgressImg = NULL;
static GuiImage *videobarProgressLeftImg = NULL;
static GuiImage *videobarProgressMidImg = NULL;
static GuiImage *videobarProgressLineImg = NULL;
static GuiImage *videobarProgressRightImg = NULL;
static GuiImage *videobarVolumeImg = NULL;
static GuiImage *videobarVolumeLevelImg = NULL;
static GuiImage *videobarVolumeLevelTopImg = NULL;
static GuiImage *videobarVolumeLevelMidImg = NULL;
static GuiImage *videobarVolumeLevelLineImg = NULL;
static GuiImage *videobarVolumeLevelBottomImg = NULL;
static GuiImage *videobarBackwardImg = NULL;
static GuiImage *videobarPauseImg = NULL;
static GuiImage *videobarStopImg = NULL;
static GuiImage *videobarSettingsImg = NULL;
static GuiImage *videobarForwardImg = NULL;

static GuiTooltip *videobarVolumeTip = NULL;
static GuiTooltip *videobarBackwardTip = NULL;
static GuiTooltip *videobarPauseTip = NULL;
static GuiTooltip *videobarForwardTip = NULL;

static GuiButton *videobarProgressBtn = NULL;
static GuiButton *videobarVolumeBtn = NULL;
static GuiButton *videobarVolumeLevelBtn = NULL;
static GuiButton *videobarBackwardBtn = NULL;
static GuiButton *videobarPauseBtn = NULL;
static GuiButton *videobarStopBtn = NULL;
static GuiButton *videobarSettingsBtn = NULL;
static GuiButton *videobarForwardBtn = NULL;

static GuiText *videobarTime = NULL;
static GuiText *videobarDropped = NULL;
static GuiText *videobarMemory = NULL;
static GuiText *videobarFPS = NULL;

static GuiText *fileYear = NULL;
static GuiText *fileInfo = NULL;

static GuiImage *audiobarLeftImg = NULL;
static GuiImage *audiobarMidImg = NULL;
static GuiImage *audiobarRightImg = NULL;
static GuiImage *audiobarProgressImg = NULL;
static GuiImage *audiobarProgressLeftImg = NULL;
static GuiImage *audiobarProgressMidImg = NULL;
static GuiImage *audiobarProgressLineImg = NULL;
static GuiImage *audiobarProgressRightImg = NULL;
static GuiImage *audiobarPlaylistImg = NULL;
static GuiImage *audiobarBackwardImg = NULL;
static GuiImage *audiobarPauseImg = NULL;
static GuiImage *audiobarForwardImg = NULL;
static GuiImage *audiobarModeImg = NULL;
static GuiImage *audiobarVolumeImg = NULL;
static GuiImage *audiobarVolumeLevelImg = NULL;
static GuiImage *audiobarVolumeLevelTopImg = NULL;
static GuiImage *audiobarVolumeLevelMidImg = NULL;
static GuiImage *audiobarVolumeLevelLineImg = NULL;
static GuiImage *audiobarVolumeLevelBottomImg = NULL;

static GuiTooltip *audiobarPlaylistTip = NULL;
static GuiTooltip *audiobarBackwardTip = NULL;
static GuiTooltip *audiobarPauseTip = NULL;
static GuiTooltip *audiobarForwardTip = NULL;
static GuiTooltip *audiobarModeTip = NULL;
static GuiTooltip *audiobarVolumeTip = NULL;

static GuiButton *audiobarProgressBtn = NULL;
static GuiButton *audiobarPlaylistBtn = NULL;
static GuiButton *audiobarBackwardBtn = NULL;
static GuiButton *audiobarPauseBtn = NULL;
static GuiButton *audiobarForwardBtn = NULL;
static GuiButton *audiobarModeBtn = NULL;
static GuiButton *audiobarVolumeBtn = NULL;
static GuiButton *audiobarVolumeLevelBtn = NULL;

static GuiText *audiobarNowPlaying[4] = { NULL, NULL, NULL, NULL };
static GuiButton *audiobarNowPlayingBtn = NULL;
bool nowPlayingSet = false;

static GuiImage *navDividerImg = NULL;
static ThemeBackground *bgImg = NULL;
static GuiTooltip *logoBtnTip = NULL;
static GuiImageData *logo = NULL;
static GuiImage *logoBtnImg = NULL;
static GuiImage *logoBtnHighlightImg = NULL;
static GuiImageData *navHighlight = NULL;
// The icons at the top are each one image: bright for the screen that is
// open, dimmer when pointed at, and dimmest when plain
#define NAV_OVER_ALPHA 196
#define NAV_PLAIN_ALPHA 122
static GuiImageData *videosOn = NULL;
static GuiImageData *musicOn = NULL;
static GuiImageData *dvdOn = NULL;
static GuiImageData *onlineOn = NULL;
static GuiImageData *settingsOn = NULL;
static GuiTooltip *videosBtnTip = NULL;
static GuiImage *videosBtnOverImg = NULL;
static GuiImage *videosBtnHighlightImg = NULL;
static GuiTooltip *musicBtnTip = NULL;
static GuiImage *musicBtnOverImg = NULL;
static GuiImage *musicBtnHighlightImg = NULL;
static GuiTooltip *dvdBtnTip = NULL;
static GuiImage *dvdBtnOverImg = NULL;
static GuiImage *dvdBtnHighlightImg = NULL;
static GuiTooltip *onlineBtnTip = NULL;
static GuiImage *onlineBtnOverImg = NULL;
static GuiImage *onlineBtnHighlightImg = NULL;
static GuiTooltip *settingsBtnTip = NULL;
static GuiImage *settingsBtnOverImg = NULL;
static GuiImage *settingsBtnHighlightImg = NULL;

int menuCurrent = -1;
static int menuPrevious = MENU_BROWSE_VIDEOS;
static int menuUndo = MENU_BROWSE_VIDEOS;
static int netEditIndex = 0; // current index of FTP/SMB share being edited

// threads
static lwp_t guithread = LWP_THREAD_NULL;
static lwp_t progressthread = LWP_THREAD_NULL;
static lwp_t screensaverthread = LWP_THREAD_NULL;
static lwp_t creditsthread = LWP_THREAD_NULL;
static lwp_t thumbthread = LWP_THREAD_NULL;

static int progressThreadHalt = 0;
static int screensaverThreadHalt = 0;
static int creditsThreadHalt = 0;
static int thumbThreadHalt = 0;

static int guiHalt = 0;
static bool guiShutdown = true;
static int showProgress = 0;

static char progressTitle[100];
static char progressMsg[200];
static int progressDone = 0;
static int progressTotal = 0;

bool menuMode = 0; // 0 - normal GUI, 1 - GUI for MPlayer
static int slideshow = 0; // slideshow mode
static u64 ssTimer = 0;
static u64 ssTimer_2 = 0; // banner ss
u16 cnt_tes = 0;
static vu32* HW_VIDIM = (vu32*)0xCD80001C;
bool dontdim = false;

bool isUpdateArt = false; // Start looking for new art.
bool update_art = false; // Removes current art.
bool ssUpdateArt = false; // Sigh
static u64 artTimer = 0;
bool artFirst = true; // is static (well... is it?)
static bool hide_onlinemediafolder = false;
extern bool isDynamic;
int isRepeat = 0;
extern char curTheme[];
extern int cover_fade;
extern int forceArtVal;
extern bool hide240p;
extern bool hide576p;

static void UpdateMenuImages(int oldBtn, int newBtn)
{
    if(oldBtn > MENU_SETTINGS)
        oldBtn = MENU_SETTINGS;
    if(newBtn > MENU_SETTINGS)
        newBtn = MENU_SETTINGS;

    if(oldBtn == newBtn)
        return; // do nothing

    switch(oldBtn)
    {
        case MENU_BROWSE_VIDEOS:
            videosBtn->setImage(videosBtnImg); break;
        case MENU_BROWSE_MUSIC:
            musicBtn->setImage(musicBtnImg); break;
        case MENU_DVD:
            dvdBtn->setImage(dvdBtnImg); break;
        case MENU_BROWSE_ONLINEMEDIA:
            onlineBtn->setImage(onlineBtnImg); break;
        case MENU_SETTINGS:
            settingsBtn->setImage(settingsBtnImg); break;
    }

    switch(newBtn)
    {
        case MENU_BROWSE_VIDEOS:
            videosBtn->setImage(videosBtnOnImg); break;
        case MENU_BROWSE_MUSIC:
            musicBtn->setImage(musicBtnOnImg); break;
        case MENU_DVD:
            dvdBtn->setImage(dvdBtnOnImg); break;
        case MENU_BROWSE_ONLINEMEDIA:
            onlineBtn->setImage(onlineBtnOnImg); break;
        case MENU_SETTINGS:
            settingsBtn->setImage(settingsBtnOnImg); break;
    }
}

static void SaveFolder()
{
    if(WiiSettings.lockFolders)
        return;

    switch(browser.menu)
    {
        case MENU_BROWSE_VIDEOS:
            strcpy(WiiSettings.videosFolder, browser.dir);
            break;
        case MENU_BROWSE_MUSIC:
            strcpy(WiiSettings.musicFolder, browser.dir);
            break;
        case MENU_BROWSE_ONLINEMEDIA:
            strcpy(WiiSettings.onlinemediaFolder, browser.dir);
            break;
    }
}

static void ChangeMenuNoHistory(int menu)
{
    if(menu == menuCurrent)
        return;

    SaveFolder();
    UpdateMenuImages(menuCurrent, menu);
    menuCurrent = menu;
}

static void ChangeMenu(int menu)
{
    if(menu == menuCurrent)
        return;

    SaveFolder();
    menuUndo = menuPrevious;
    menuPrevious = menuCurrent;
    menuCurrent = menu;
    UpdateMenuImages(menuPrevious, menuCurrent);
}

// the tab that owns what is loaded; anything loaded ends when another opens
static int playbackTab = -1;

void UndoChangeMenu()
{
    SaveFolder();
    UpdateMenuImages(menuCurrent, menuPrevious);
    menuCurrent = menuPrevious;
    menuPrevious = menuUndo;

    // a tab that sends the user back hands over what it loaded
    playbackTab = menuCurrent > MENU_SETTINGS ? MENU_SETTINGS : menuCurrent;
}

static int menuTabClicks = 0;

static void ChangeMenu(void *ptr, int menu)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        menuTabClicks++;
        ChangeMenu(menu);
        b->resetState();
    }
}

// the row at the top: Videos, Music, DVD, Online Media, Settings, and the logo
bool IsMenuTab(GuiElement *e)
{
    return e && (e == videosBtn || e == musicBtn || e == dvdBtn || e == onlineBtn || e == settingsBtn ||
        e == logoBtn);
}

// whether the d-pad's highlight is on the row at the top
bool TabHighlighted()
{
    return guiHideSelection;
}

// how many times a tab was clicked, the current menu's own included
int MenuTabClicks()
{
    return menuTabClicks;
}

static void ChangeMenuVideos(void *ptr) { ChangeMenu(ptr, MENU_BROWSE_VIDEOS); }
static void ChangeMenuMusic(void *ptr) { ChangeMenu(ptr, MENU_BROWSE_MUSIC); }
static void ChangeMenuDVD(void *ptr) { ChangeMenu(ptr, MENU_DVD); }
static void ChangeMenuOnline(void *ptr) { ChangeMenu(ptr, MENU_BROWSE_ONLINEMEDIA); }
static void ChangeMenuSettings(void *ptr) { ChangeMenu(ptr, MENU_SETTINGS); }

/****************************************************************************
 * ResumeGui
 *
 * Signals the GUI thread to start, and resumes the thread. This is called
 * after finishing the removal/insertion of new elements, and after initial
 * GUI setup.
 ***************************************************************************/
void ResumeGui()
{
    if(guithread == LWP_THREAD_NULL || guiShutdown)
        return;

    guiHalt = 0;
    LWP_ResumeThread (guithread);
}

/****************************************************************************
 * SuspendGui
 *
 * Signals the GUI thread to stop, and waits for GUI thread to stop
 * This is necessary whenever removing/inserting new elements into the GUI.
 * This eliminates the possibility that the GUI is in the middle of accessing
 * an element that is being changed.
 ***************************************************************************/
void SuspendGui()
{
    if(guithread == LWP_THREAD_NULL)
        return;

    guiHalt = 1;

    // Wait for the thread to finish its frame. Another thread's ResumeGui
    // can cancel the request meanwhile, so it is made again on every look.
    while(!LWP_ThreadIsSuspended(guithread))
    {
        if(guiHalt == 0)
            guiHalt = 1;
        usleep(THREAD_SLEEP);
    }
}

static u64 reloadTimer = 0;
int waitReload = 0;
int getMESS;
static int LoadNewFile();

//bool testBoolean = true;
static bool ssFirst = true;
static int lessPos = 0;
static bool changeDirection = true;
bool bannerSSactive = false;
bool ssIsActive = false; // for tiled rendering in ss
static bool doneSafe = true;
//testing overlay
static void ShowAudioVolumeLevelBar();

static GuiImage *thumbImg;
bool isAnisonFM = false;
bool artSettingsChanged = false; // fixes delay when changing settings in real time.
int thumbHeight = 188;

static void *ScreensaverThread(void *arg)
{
    GuiWindow *oldWindow;

    GuiImageData logoLarge(logo_large_png);
    GuiImage logoLargeImg(&logoLarge);
    logoLargeImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    static int logoReset;

    // This isn't really needed, it also brings a small problem if one changes the style from the gui.
    //GuiWindow w(WiiSettings.screensaverArt == ART_SIDE ? logoLargeImg.getWidth()-140 : logoLargeImg.getWidth(),
        //      logoLargeImg.getHeight()+100);
    //GuiWindow w(logoLargeImg.getWidth()-140, logoLargeImg.getHeight()+100);
    GuiWindow w(logoLargeImg.getWidth(), logoLargeImg.getHeight()+100);
    if((menuCurrent == MENU_BROWSE_MUSIC && WiiSettings.screensaverArt < ART_FULL) || (menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit == 0))
        w.append(&logoLargeImg);
    w.setPosition(screenwidth/2-w.getWidth()/2, screenheight/2-w.getHeight()/2);

    int threadsleep;

    while(1)
    {
        LWP_SuspendThread (screensaverthread);

        if(screensaverThreadHalt == 2)
            break;

        oldWindow = mainWindow;

        SuspendGui();
        audiobar->remove(audiobarNowPlayingBtn);

        for(int i=1; i < 4; i++)
            audiobarNowPlaying[i]->setMaxWidth(logoLargeImg.getWidth());

        w.append(audiobarNowPlayingBtn);
        audiobarNowPlayingBtn->setPosition(-8, logoLargeImg.getHeight()+20);

        static bool correctss;
        oldWindow->remove(thumbImg);
        if(thumbImg != NULL && audiobarNowPlayingBtn->isVisible() && WiiSettings.screensaverArt) {
            selectLoadedFile = true;
            FindFile();
            if(foundArt) { // found the file
                w.append(thumbImg);
                thumbImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
                switch(WiiSettings.screensaverArt) {
                    case ART_TOP:
                        //thumbImg->setPosition(4, -96); // Type Top
                        thumbImg->setPosition(4, -80);

                        //banner ss
                        //hide text info
                        if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                            if(audiobarNowPlayingBtn->isVisible())
                                audiobarNowPlayingBtn->setVisible(false);
                        }
                    /*  if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                            thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                            thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                            thumbImg->setScale(448, screenheight-32);
                            if(audiobarNowPlayingBtn->isVisible())
                                audiobarNowPlayingBtn->setVisible(false);
                            if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                                w.setPosition(586, 170);
                            } else
                            w.setPosition(372, 170);
                        } */
                        break;
                    case ART_SIDE:
                        //thumbImg->setPosition(-189, -16); // Type Side
                        thumbImg->setPosition(-189, -2);

                        // Only do this once per run?
                        w.setPosition(208, 170);

                        //banner ss
                        //hide text info
                        if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                            if(audiobarNowPlayingBtn->isVisible())
                                audiobarNowPlayingBtn->setVisible(false);
                        }
                        break;
                    case ART_FULL:
                        thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                        thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                        thumbImg->setScale(448, screenheight-32);
                        //hide text info
                        if(audiobarNowPlayingBtn->isVisible())
                            audiobarNowPlayingBtn->setVisible(false);

                        if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                            w.setPosition(586, 170);
                        } else
                        w.setPosition(372, 170);
                        break;
                    case ART_FULL_ALT:
                        thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                        thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                        thumbImg->setScale(448, screenheight-32);
                        //hide text info
                        if(audiobarNowPlayingBtn->isVisible())
                            audiobarNowPlayingBtn->setVisible(false);

                        if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                            w.setPosition(586, 170);
                        } else
                        w.setPosition(372, 170);
                        break;
                } // 16:9 messes up width, og 0=T -170=S
                w.remove(&logoLargeImg);
                dontdim = true;
                correctss = true;
                foundArt = false;
            } else if(menuCurrent == MENU_BROWSE_ONLINEMEDIA && audiobarNowPlayingBtn->isVisible()) {
                selectLoadedFile = true;
                FindFile();
                //This code only hits if the playing file is not highlighted.

                w.append(thumbImg);
                thumbImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM); // should be bottom, for poster art being of inconsistent size
                switch(WiiSettings.screensaverArt) {
                    case ART_TOP:
                        //thumbImg->setPosition(4, -96); // Type Top
                        thumbImg->setPosition(4, -80);

                        break;
                    case ART_SIDE:
                        //thumbImg->setPosition(-189, -16); // Type Side
                        thumbImg->setPosition(-189, -2);

                        // Only do this once per run?
                        w.setPosition(208, 170);
                        break;
                    case ART_FULL:
                        thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                        thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                        thumbImg->setScale(448, screenheight-32);
                        //hide text info
                        if(audiobarNowPlayingBtn->isVisible())
                            audiobarNowPlayingBtn->setVisible(false);

                        if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                            w.setPosition(586, 170);
                        } else
                        w.setPosition(372, 170);
                        break;
                    case ART_FULL_ALT:
                        thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                        thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                        thumbImg->setScale(448, screenheight-32);
                        //hide text info
                        if(audiobarNowPlayingBtn->isVisible())
                            audiobarNowPlayingBtn->setVisible(false);

                        if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                            w.setPosition(586, 170);
                        } else
                        w.setPosition(372, 170);
                        break;
                } // 16:9 messes up width, og 0=T -170=S
                w.remove(&logoLargeImg);
                dontdim = true;
                correctss = true;
                foundArt = false;
            } else if (menuCurrent != MENU_BROWSE_VIDEOS){
                w.remove(thumbImg);
                if(WiiSettings.screensaverArt < ART_FULL)
                    w.append(&logoLargeImg);
                correctss = false;
            }
        }

        if(thumbImg && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
            // Prevent file thumbs from appearing in the ss
            thumbImg->setVisible(false);

            // If you select 'no' for cover art in ss, you'll get the logo stuck in the BG.
            w.remove(&logoLargeImg);

            // NOTE: when using this variant of the screensaver, it may be best to disable burn-in reduction.

            w.append(thumbImg);
            thumbImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
            thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
            thumbImg->setScale(978, 550);
            // Hide text info
            if(audiobarNowPlayingBtn->isVisible())
                audiobarNowPlayingBtn->setVisible(false);
        }

        if((menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit == 0 && (!thumbImg || !thumbImg->isVisible()) && !audiobarNowPlayingBtn->isVisible() && WiiSettings.screensaverArt < ART_FULL)
             || !WiiSettings.screensaverArt) {
            w.remove(thumbImg);
            w.append(&logoLargeImg);
            correctss = false;
        }

        mainWindow = &w;
        ResumeGui();

        while(1)
        {
            //hack for reconnecting audio streams
        /*  if(waitReload && reloadTimer == 0)
                reloadTimer = gettime();
            if(waitReload && loadedFile[0] != 0 && diff_sec(reloadTimer, gettime()) > 6) {
                waitReload = 0;
                reloadTimer = 0;

                FindNextFile(true);

                //LoadNewFile();
                //it keeps crashing but works sometimes.

                //wiiLoadFile(loadedFile, NULL);
            }*/
            //if I could just test with a fake button press


            threadsleep = 1000*1000*6; // 6 sec
            if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                //VIDEO_WaitVSync();
            //  threadsleep = 1000*100; //works well, but skippy
                threadsleep = CONF_GetAspectRatio() == CONF_ASPECT_4_3 ? 1000*56 : 1000*100;
                //threadsleep = 0;
            }
        /*  static vu16* const _vigReg = (vu16*)0xCC002030;
            if(*_vigReg == 0x120E || *_vigReg == 0x1107) {
                *_vigReg = 0x1001; //0x1001(30fps), 0x120E(480p60fps) 0x1107(480i60fps)
            }*/
        //  thumbImg->draw();
        //  Menu_Render();

            while(threadsleep > 0)
            {
                if(screensaverThreadHalt != 0 && doneSafe)
                    goto done;
                usleep(THREAD_SLEEP);
                threadsleep -= THREAD_SLEEP;

                // For video showcase
            /*  if(userInput[0].pad.btns_d & PAD_TRIGGER_Z) {
                    StopMPlayerFile(); // end this song
                    while(controlledbygui == 2) // wait for song to end
                        usleep(THREAD_SLEEP);
                    FindNextFile(true); // find next song
                } */
            /*  if(ssUpdateArt) {
                    streamtitle_changed = 1;
                    //update_art = true;
                    ssUpdateArt = false;
                } */
            }

        //  for(j=1;j<4;++j)
            //  audiobarNowPlaying[j]->getTextWidth();
            int al;
            int max = 188;
        /*  for(j=1;j<4;++j) {
                if(audiobarNowPlaying[j]->getTextWidth() > 185) {
                    max = audiobarNowPlaying[j]->getTextWidth();
                    break;
                } else {
                    max = 185;
                    continue;
                }
            }*/
            if(MAX(audiobarNowPlaying[1]->getTextWidth(), audiobarNowPlaying[2]->getTextWidth()) > audiobarNowPlaying[3]->getTextWidth())
                al = MAX(audiobarNowPlaying[1]->getTextWidth(), audiobarNowPlaying[2]->getTextWidth());
            else
                al = audiobarNowPlaying[3]->getTextWidth(); // really grasping at straws here.

            // Detect really long titles/artists/albums
            for(int j=1;j<4;++j) {
                if(audiobarNowPlaying[j]->getTextWidth() > 347)
                    al = 336;
            }
            // Current: give me size: 430,507 // Amadeus
            // Limit:   give me size: 340,347

            if(al > max)
                max = al;

            int x=0,y=0;
/*
            while(x < 30 || x > (screenwidth-w.getWidth()-30))
                x = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenwidth);
            while(y < 30 || y > (screenheight-w.getHeight()-30))
                y = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenheight);
*/
            if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                ;
            } else {
            if(correctss && WiiSettings.screensaverArt == ART_TOP) {
                while(x < 30 || x > (screenwidth-max-30))
                    x = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenwidth);
                while(y < thumbHeight-72 || y > (screenheight-w.getHeight()-30))
                    y = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenheight);
            } else if(correctss && WiiSettings.screensaverArt == ART_SIDE) {
                while(x < 210 || x > (screenwidth-max-30))
                    x = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenwidth);
                while(y < thumbHeight-172+30 || y > (screenheight-w.getHeight()-30))
                    y = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenheight);
            } else {
                while(x < 30 || x > (screenwidth-w.getWidth()-30))
                    x = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenwidth);
                while(y < 30 || y > (screenheight-w.getHeight()-30))
                    y = (int)(((double)rand() / double(RAND_MAX + 1.0)) * screenheight);
            }
            }

            // Sometimes this happens when it shouldn't, fixit
            if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit == 0 && !audiobarNowPlayingBtn->isVisible() && WiiSettings.screensaverArt < ART_FULL) {
                ++logoReset;
                if(logoReset > 1) {
                    w.remove(thumbImg);
                //  if(WiiSettings.screensaverArt != ART_FULL)
                        w.append(&logoLargeImg);
                    correctss = false;
                    logoReset = 0;
                }
            } else
                logoReset = 0; //check if this fixes it.

            if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
                    x = 530;
                    y = 170;
                } else {
                    x = 420;
                    y = 170;
                }
            } else if(WiiSettings.screensaverArt >= ART_FULL && thumbImg != NULL) {
                x = CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? 586 : 372;
                y = 170;

                if(WiiSettings.screensaverArt == ART_FULL_ALT)
                    x = CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? rand() % (750 + 1 - 422) + 422 :
                            rand() % (440 + 1 - 300) + 300;
            }

            if(menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                if(!changeDirection)
                    ++lessPos;
                else
                    --lessPos;

                if(audiobarNowPlayingBtn->isVisible())
                    audiobarNowPlayingBtn->setVisible(false);
                    //w.remove(audiobarNowPlayingBtn);

                // Hey! This should be a setting
            //  lessPos = 160;

                //if(lessPos > 2)
                if(thumbImg)
                    thumbImg->setVisible(true);
                w.setPosition(x-lessPos, y);
            } else
                w.setPosition(x, y);

            if(WiiSettings.inactivityShutdown > 0 &&
                !(wiiAudioOnly() && !wiiIsPaused()) &&
                diff_sec(ssTimer, gettime()) > (u32)(WiiSettings.inactivityShutdown*3600))
            {
                ExitRequested = true;
                ShutdownRequested = true;
            }
        }
done:
        SuspendGui();
        w.remove(audiobarNowPlayingBtn);

        //artwork
        w.remove(thumbImg);

        // To fix cover art appearing in the credits screen, exit immediately.
        if(creditsThreadHalt == 0)
            creditsThreadHalt = 1;
        if(thumbImg) {
            oldWindow->append(thumbImg);
            thumbImg->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
            thumbImg->setPosition(-33, 91);
        }
        dontdim = false;
        foundArt = false; // doing this in the loop doesn't work right.

        //For video tab ss (banner shift)
        ssFirst = true;
        changeDirection = true;
        lessPos = 0;
        bannerSSactive = false;
        ssIsActive = false;
        if(thumbImg && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
            thumbImg->setVisible(false);
        }
        if(!audiobarNowPlayingBtn->isVisible())
            audiobarNowPlayingBtn->setVisible(true);

        if(WiiSettings.screensaverArt >= ART_FULL) {
            if (thumbImg && thumbImg->getWidth() == 256)
                thumbImg->setScale(256, screenheight-100);
            else if (thumbImg)
                thumbImg->setScale(188, screenheight-100);

            if(!audiobarNowPlayingBtn->isVisible() && wiiAudioOnly())
                audiobarNowPlayingBtn->setVisible(true);
        }

        // Fixes volume bar covered by artwork.
        if(menuCurrent == MENU_BROWSE_MUSIC || (menuCurrent == MENU_BROWSE_ONLINEMEDIA &&
                audiobarNowPlayingBtn->isVisible() && wiiAudioOnly())) {
            if(creditsThreadHalt != 0)
                oldWindow->append(audiobar);
        }

        // Check layer order, dolphin fails disconnecting remote in real-time.
        //ShowAudioVolumeLevelBar();

        //dynamic themes
        if(isDynamic) {
            sprintf(curTheme, "%s", "dynamic");
            ChangeTheme();
        }

        if(WiiSettings.screenDim == 1)
            *HW_VIDIM &= ~1 << 7;

        for(int i=1; i < 4; i++)
            audiobarNowPlaying[i]->setMaxWidth(screenwidth-460);

        audiobar->append(audiobarNowPlayingBtn);
        audiobarNowPlayingBtn->setPosition(0, 0);
        mainWindow = oldWindow;
        ResumeGui();
        if(screensaverThreadHalt == 2)
            break;
    }
    return NULL;
}

//for debug
//int test_if_work = 0;

extern "C" {
extern unsigned int *xfb[2];
extern u8 whichfb;
extern bool flip_pending;
}

// Prevent hang if loading a file.
static bool isLoadingFile = false;

static void ResumeScreensaverThread()
{
    if(screensaverthread == LWP_THREAD_NULL || guiShutdown)
        return;
    //else if(menuCurrent > MENU_BROWSE_ONLINEMEDIA)
    //  return;
    else if(isLoadingFile)
        return;

    // quick fade for ss
    if(screensaverThreadHalt) {
        for(int i = 0; i <= 255; i += 25)
        {
            mainWindow->draw();
            Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);
            Menu_Render();
        }
        for(int j=0;j < 2;++j)
            VIDEO_ClearFrameBuffer (vmode, xfb[j], COLOR_BLACK);
        // Solution for screensaverThreadHalt not always being accurate.
        ssIsActive = true;
        // Avoid undefined behavior by forcing setting off.
        if(!WiiSettings.screensaverArt)
            WiiSettings.bannerLimit = 0;
    }

    screensaverThreadHalt = 0;
    LWP_ResumeThread(screensaverthread);
}

static bool videoPaused;
static bool videoSkips = true; // the skip buttons are on the bar
static void VideoSettingsUpdate();

extern "C" void DoMPlayerGuiDraw()
{
    if(menuMode != 1)
        return;

    mainWindow->draw();
//  mainWindow->drawTooltip();

    if(userInput[0].wpad->ir.valid)
        Menu_DrawImg(userInput[0].wpad->ir.x-48, userInput[0].wpad->ir.y-48,
            96, 96, pointer->getImage(), userInput[0].wpad->ir.angle, 1, 1, 255, pointer->getFormat(), 255);

    DoRumble(0);
    mainWindow->update(&userInput[3]);
    mainWindow->update(&userInput[2]);
    mainWindow->update(&userInput[1]);
    mainWindow->update(&userInput[0]);
    VideoSettingsUpdate();

    if(mainWindow->isVisible() && wiiInDVDMenu())
    {
        mainWindow->setVisible(false);
        mainWindow->setState(STATE::DISABLED);
    }
    else if(!mainWindow->isVisible() && !wiiInDVDMenu())
    {
        mainWindow->setVisible(true);
        mainWindow->setState(STATE::DEFAULT);
        HideVideoVolumeLevelBar();
        HideVideoSettings();
        statusText->setVisible(false);
    }

    // A network video can seek once its stream turns out to take ranges.
    // The buttons were off the bar when it was last shown or hidden, which
    // does the same to all it holds, so they're shown here to match it.
    if(!videoSkips && wiiCanSeek())
    {
        videoSkips = true;
        GuiButton *skip[2] = { videobarBackwardBtn, videobarForwardBtn };
        for(int i = 0; i < 2; i++)
        {
            skip[i]->setVisible(videobar->isVisible());
            skip[i]->setState(videobar->getState() == STATE::DISABLED ? STATE::DISABLED : STATE::DEFAULT);
            videobar->append(skip[i]);
        }
    }

    if(videoPaused != wiiIsPaused())
    {
        videoPaused = !videoPaused;
        if(videoPaused)
        {
            videobarPauseImg->setImage(actionbarPlay);
            videobarPauseTip->setText("Play");
        }
        else
        {
            videobarPauseImg->setImage(actionbarPause);
            videobarPauseTip->setText("Pause");
        }
    }
}

static bool thumbLoad = false;
int banner_pic = 0;
char banner_path[1024] = { 0 };
extern char onlineBNR[];
extern char onlinePLS[];

//Try to avoid crash when loading files and suddenly starting the SS
//static bool isLoadingFile = false;

/****************************************************************************
 * Tab bar
 *
 * 1, 2, Tab, L, and R move a highlight along the tabs at the top, and so does
 * the d-pad once Up at the top of a screen reaches them. A opens the
 * highlighted tab, and the highlight stays on it. B, Down, or A on the tab
 * already open goes back into the screen. The logo is the last stop along the
 * row: A on it shows the credits.
 *
 * Only one thing is highlighted at a time. The screen below shows no
 * highlight while a tab has it, and the pointer takes it from the tabs
 * whenever it is on the screen. 1 and 2 then change the tab at once.
 ***************************************************************************/

#define TAB_LOGO 1000 // the logo's place in the row, after the last menu

static int tabHighlight = -1; // the menu whose tab is highlighted, or -1

static void ResumeCreditsThread();

static GuiButton *TabButton(int menu)
{
    switch(menu)
    {
        case TAB_LOGO:                  return logoBtn;
        case MENU_BROWSE_VIDEOS:        return videosBtn;
        case MENU_BROWSE_MUSIC:         return musicBtn;
        case MENU_DVD:                  return dvdBtn;
        case MENU_BROWSE_ONLINEMEDIA:   return onlineBtn;
        default:                        return settingsBtn;
    }
}

static int CurrentTab()
{
    return menuCurrent > MENU_SETTINGS ? MENU_SETTINGS : menuCurrent;
}

/****************************************************************************
 * StopLoadedFile
 *
 * Ends the song that is playing or the video that was stopped. Each tab
 * keeps its own player, so this runs when another tab opens. It also runs
 * when a video is stopped, where keepPlace leaves the file's name for the
 * list to put the highlight back on it.
 ***************************************************************************/
static void StopLoadedFile(bool keepPlace = false)
{
    if(!wiiIsPlaying())
        return;

    StopMPlayerFile();
    while(controlledbygui == 2) // wait for the file to end
        usleep(THREAD_SLEEP);

    if(!keepPlace)
    {
        loadedFile[0] = 0;
        loadedFileDisplay[0] = 0;
    }

    for(BROWSERENTRY *i = browser.first; keepPlace && i; i = i->next)
        if(i->icon == ICON_PLAY)
            i->icon = ICON_NONE;

    for(int i = 1; i < 4; i++)
        audiobarNowPlaying[i]->setText(NULL);
}

static int NextTab(int menu, int dir)
{
    if(menu == TAB_LOGO)
        return dir > 0 ? MENU_BROWSE_VIDEOS : MENU_SETTINGS;

    menu += dir;
    if(menu == MENU_DVD && WiiSettings.dvdDisabled)
        menu += dir;
    if(menu > MENU_SETTINGS || menu < MENU_BROWSE_VIDEOS)
        menu = TAB_LOGO;
    return menu;
}

static void HighlightTab(int menu)
{
    if(tabHighlight >= 0)
        TabButton(tabHighlight)->resetState();

    tabHighlight = menu;

    if(tabHighlight >= 0)
        TabButton(tabHighlight)->setState(STATE::SELECTED);
}

static bool PadDown(GuiTrigger *t, u32 wii, u16 gc, u32 ctr)
{
    return t->wpad->btns_d & wii || t->pad.btns_d & gc || t->cpad.data.down & ctr;
}

// the Wii Remote's record, while the screen is shown a copy with buttons left out
static WPADData *tabRealWpad = NULL;

static void TabBarShowButtons()
{
    if(tabRealWpad)
        userInput[0].wpad = tabRealWpad;
    tabRealWpad = NULL;
}

static bool PadHeld(GuiTrigger *t, u32 wii, u16 gc, u32 ctr)
{
    return t->wpad->btns_h & wii || t->pad.btns_h & gc || t->cpad.data.held & ctr;
}

enum { TAB_NEXT = 1, TAB_PREV = 2, TAB_RIGHT = 4, TAB_LEFT = 8, TAB_A = 16, TAB_B = 32, TAB_DOWN = 64 };

// before the screen sees the buttons: the tab bar takes them while it's highlighted
static void TabBarInput()
{
    GuiTrigger *t = &userInput[0];
    static int lastMenu = -1;
    static int heldBefore = 0;
    static int leaving = 0; // the buttons still held from leaving the tabs
    static u64 holdStart = 0, lastStep = 0;

    TabBarShowButtons();

    // One move for each press, worked out here from the buttons held, and
    // more only after Left or Right has been held a while, as a remote does
    int held = 0;
    if(PadHeld(t, WPAD_BUTTON_2 | WPAD_CLASSIC_BUTTON_Y, PAD_TRIGGER_R, CTR_BUTTON_R)) held |= TAB_NEXT;
    if(PadHeld(t, WPAD_BUTTON_1 | WPAD_CLASSIC_BUTTON_X, PAD_TRIGGER_L, CTR_BUTTON_L)) held |= TAB_PREV;
    if(PadHeld(t, WPAD_BUTTON_RIGHT | WPAD_CLASSIC_BUTTON_RIGHT, PAD_BUTTON_RIGHT, CTR_BUTTON_RIGHT)) held |= TAB_RIGHT;
    if(PadHeld(t, WPAD_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_LEFT, PAD_BUTTON_LEFT, CTR_BUTTON_LEFT)) held |= TAB_LEFT;
    if(PadHeld(t, WPAD_BUTTON_A | WPAD_CLASSIC_BUTTON_A, PAD_BUTTON_A, CTR_BUTTON_A)) held |= TAB_A;
    if(PadHeld(t, WPAD_BUTTON_B | WPAD_CLASSIC_BUTTON_B, PAD_BUTTON_B, CTR_BUTTON_B)) held |= TAB_B;
    if(PadHeld(t, WPAD_BUTTON_DOWN | WPAD_CLASSIC_BUTTON_DOWN, PAD_BUTTON_DOWN, CTR_BUTTON_DOWN)) held |= TAB_DOWN;
    int down = held & ~heldBefore;
    int side = held & (TAB_LEFT | TAB_RIGHT);
    u64 now = gettime();
    if(!side || side != (heldBefore & (TAB_LEFT | TAB_RIGHT)))
        holdStart = lastStep = now;
    else if(diff_usec(holdStart, now) > SCROLL_DELAY_INITIAL && diff_usec(lastStep, now) > 300000)
    {
        down |= side;
        lastStep = now;
    }
    heldBefore = held;
    leaving &= held;

    // the credits take the whole screen, and every button with it
    if(mainWindow != menuWindow)
        return;

    guiUpMoved = false;
    guiUpAtTop = false;

    // a tab picked with the pointer, or a menu change from elsewhere
    if(tabHighlight >= 0 && menuCurrent != lastMenu && tabHighlight != CurrentTab())
        HighlightTab(-1);
    lastMenu = menuCurrent;

    if(mainWindow->getState() == STATE::DISABLED)
        return;

    int dir = 0;

    if(down & TAB_NEXT)
        dir = 1;
    else if(down & TAB_PREV)
        dir = -1;

    // the pointer owns the highlight while it is on the screen
    if(GuiPointerOn(t))
    {
        HighlightTab(-1);
        int menu = NextTab(CurrentTab(), dir);
        if(menu == TAB_LOGO)
            menu = NextTab(menu, dir);
        if(dir && screensaverThreadHalt != 0)
            ChangeMenu(menu);
        return;
    }

    if(dir)
    {
        HighlightTab(NextTab(tabHighlight >= 0 ? tabHighlight : CurrentTab(), dir));
        return;
    }

    if(tabHighlight < 0 && !leaving)
        return;

    bool onTabs = tabHighlight >= 0;

    if(!onTabs)
    {
        // The button that left the tabs is still held. The screen would
        // take it for a held d-pad and move on at once.
    }
    else if(down & TAB_RIGHT)
        HighlightTab(NextTab(tabHighlight, 1));
    else if(down & TAB_LEFT)
        HighlightTab(NextTab(tabHighlight, -1));
    else if(down & TAB_A)
    {
        // The highlight stays on a tab that A opens, and on the logo. A on
        // the tab already open goes into its screen.
        // GC controller can crash if screensaver is active.
        if(tabHighlight == TAB_LOGO)
            ResumeCreditsThread();
        else if(tabHighlight != CurrentTab() && screensaverThreadHalt != 0)
            ChangeMenu(tabHighlight);
        else
            HighlightTab(-1);
    }
    else if(down & (TAB_B | TAB_DOWN))
    {
        HighlightTab(-1);
    }

    if(onTabs && tabHighlight < 0)
        leaving = held & (TAB_A | TAB_B | TAB_DOWN);

    // the screen underneath doesn't move or act while the tabs have the highlight
    u32 wii = WPAD_BUTTON_UP | WPAD_BUTTON_DOWN | WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT |
        WPAD_BUTTON_A | WPAD_BUTTON_B | WPAD_CLASSIC_BUTTON_UP | WPAD_CLASSIC_BUTTON_DOWN |
        WPAD_CLASSIC_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_RIGHT | WPAD_CLASSIC_BUTTON_A |
        WPAD_CLASSIC_BUTTON_B;
    u16 gc = PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT |
        PAD_BUTTON_A | PAD_BUTTON_B;
    u32 ctr = CTR_BUTTON_UP | CTR_BUTTON_DOWN | CTR_BUTTON_LEFT | CTR_BUTTON_RIGHT |
        CTR_BUTTON_A | CTR_BUTTON_B | CTR_STICK_UP | CTR_STICK_DOWN | CTR_STICK_LEFT | CTR_STICK_RIGHT;

    // The Wii Remote's buttons are libogc's own record, which it tells new
    // presses from: the screen gets a copy without them instead.
    static WPADData hidden;
    hidden = *t->wpad;
    hidden.btns_d &= ~wii;
    hidden.btns_h &= ~wii;
    tabRealWpad = t->wpad;
    t->wpad = &hidden;
    t->pad.btns_d &= ~gc;
    t->pad.btns_h &= ~gc;
    t->pad.stickX = 0;
    t->pad.stickY = 0;
    t->cpad.data.down &= ~ctr;
    t->cpad.data.held &= ~ctr;
}

// after the screen has had the buttons: Up at its top reaches the tabs
static void TabBarAfterInput()
{
    GuiTrigger *t = &userInput[0];

    TabBarShowButtons();

    if(mainWindow != menuWindow)
    {
        guiHideSelection = false;
        return;
    }

    guiHideSelection = tabHighlight >= 0 && mainWindow->getState() != STATE::DISABLED;

    if(mainWindow->getState() == STATE::DISABLED)
        return;

    if(tabHighlight >= 0)
    {
        if(TabButton(tabHighlight)->getState() == STATE::DEFAULT)
            TabButton(tabHighlight)->setState(STATE::SELECTED);

        // nothing on the screen below stays highlighted
        for(u32 i = 0; i < mainWindow->getSize(); i++)
        {
            GuiElement *e = mainWindow->getGuiElementAt(i);
            if(IsMenuTab(e))
                continue;
            if(e->getState() == STATE::SELECTED)
                e->resetState();
            GuiWindow *w = dynamic_cast<GuiWindow *>(e);
            int sel = w ? w->getSelected() : -1;
            if(sel >= 0)
                w->getGuiElementAt(sel)->resetState();
        }
        return;
    }

    if(guiUpAtTop && !guiUpMoved && !GuiPointerOn(t) &&
        PadDown(t, WPAD_BUTTON_UP | WPAD_CLASSIC_BUTTON_UP, PAD_BUTTON_UP, CTR_BUTTON_UP))
        HighlightTab(CurrentTab());
}

/****************************************************************************
 * GuiThread
 *
 * Primary GUI thread to allow GUI to respond to state changes, and draws GUI
 ***************************************************************************/
static void *GuiThread (void *arg)
{
    int i;
    ssTimer = 0;
    ssTimer_2 = 0;
    u32 bannerTimer = 16;
    if(CONF_GetAspectRatio() == CONF_ASPECT_16_9)
        bannerTimer = 14;

    while(1)
    {
        if(guiHalt == 1)
            LWP_SuspendThread(guithread);

        if(guiHalt == 2)
            break;

        //Tiled rendering might be out of the question pero que tal para el screensaver??
        //if(!screensaverThreadHalt) {
        //if(ssIsActive && menuCurrent == MENU_BROWSE_VIDEOS) { //works well to avoid rare crash in music tab.
        if(CONF_GetAspectRatio() == CONF_ASPECT_16_9 && ssIsActive) {
        if(vmode->fbWidth == 640) {
            vmode->fbWidth = 720;
            vmode->viWidth = 720;
            for(int j=0;j < 2;++j)
                VIDEO_ClearFrameBuffer (vmode, xfb[j], COLOR_BLACK);
            GX_SetViewport(1.0f/24.0f,1.0f/24.0f,vmode->fbWidth,vmode->efbHeight,0,1);
            f32 yscale = GX_GetYScaleFactor(vmode->efbHeight,vmode->xfbHeight);
            u32 xfbHeight = GX_SetDispCopyYScale(yscale);
            GX_SetScissor(0,0,vmode->fbWidth,vmode->efbHeight);
            GX_SetDispCopySrc(0,0,vmode->fbWidth,vmode->efbHeight);
            //GX_SetDispCopySrc(0, 0, ((640) + 15) & ~15, vmode->efbHeight);
            GX_SetDispCopyDst(vmode->fbWidth,xfbHeight);
            GX_SetFieldMode(GX_DISABLE,((vmode->viHeight==2*vmode->xfbHeight)?GX_ENABLE:GX_DISABLE));
            GX_Flush();
            SetVIscale();
        }
        UpdatePads();
        TabBarInput();
        mainWindow->update(&userInput[3]);
        mainWindow->update(&userInput[2]);
        mainWindow->update(&userInput[1]);
        mainWindow->update(&userInput[0]);

        GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
        GX_SetColorUpdate(GX_TRUE);
        GX_DrawDone();
        if (flip_pending) {
            VIDEO_SetNextFramebuffer(xfb[whichfb]);
            VIDEO_Flush();
            whichfb ^= 1;
            flip_pending = false;
            VIDEO_WaitVSync();
        }
        int half_ht = vmode->efbHeight; // >> 2 causes trouble, but let's not do height.
        int half_wh = vmode->fbWidth / 2;
        bool pad_wh = (half_wh / 8) % 2;
        int corr_wh = half_wh + (8 * pad_wh);
        int y = 0;
        for (int x = 0; x < 2; x++)
        {
            int hor_offset = (half_wh - (8 * pad_wh)) * x;

            GX_SetScissor(hor_offset, half_ht * y, corr_wh + ((8 * pad_wh) * x), half_ht);
            GX_SetScissorBoxOffset(hor_offset, half_ht * y);
            GX_SetDispCopySrc(0, 0, corr_wh, half_ht);

            //! render everything
            mainWindow->draw();

            u32 xfb_offset = (((vmode->fbWidth * VI_DISPLAY_PIX_SZ) * (vmode->xfbHeight / 2)) * y) + ((half_wh * VI_DISPLAY_PIX_SZ) * x);
            GX_CopyDisp((void *)((u32)xfb[whichfb] + xfb_offset), GX_TRUE);
        }
        //VIDEO_SetNextFramebuffer(xfb[whichfb]);
        //VIDEO_Flush();
    }
    else
    {
        //Switch back if needed
        if(vmode->fbWidth == 720) {
            vmode->fbWidth = 640;
        //  vmode->viWidth = Settings.viWidth;
            GX_SetScissorBoxOffset(0, 0);
            GX_SetViewport(1.0f/24.0f,1.0f/24.0f,vmode->fbWidth,vmode->efbHeight,0,1);
            f32 yscale = GX_GetYScaleFactor(vmode->efbHeight,vmode->xfbHeight);
            u32 xfbHeight = GX_SetDispCopyYScale(yscale);
            GX_SetScissor(0,0,vmode->fbWidth,vmode->efbHeight);
            GX_SetDispCopySrc(0,0,vmode->fbWidth,vmode->efbHeight);
            //GX_SetDispCopySrc(0, 0, ((640) + 15) & ~15, vmode->efbHeight);
            GX_SetDispCopyDst(vmode->fbWidth,xfbHeight);
            GX_SetFieldMode(GX_DISABLE,((vmode->viHeight==2*vmode->xfbHeight)?GX_ENABLE:GX_DISABLE));
            GX_Flush();
            if(WiiSettings.viWidth == 1)
                SetVIscale();
            else
                SetVIscaleback();
        }

        UpdatePads();
        mainWindow->draw();

        if (mainWindow->getState() != STATE::DISABLED)
            mainWindow->drawTooltip();

        if(userInput[0].wpad->ir.valid)
            Menu_DrawImg(userInput[0].wpad->ir.x-48, userInput[0].wpad->ir.y-48,
                96, 96, pointer->getImage(), userInput[0].wpad->ir.angle, 1, 1, 255, pointer->getFormat(), 255);

        DoRumble(0);
        TabBarInput();
        mainWindow->update(&userInput[3]);
        mainWindow->update(&userInput[2]);
        mainWindow->update(&userInput[1]);
        mainWindow->update(&userInput[0]);

        TabBarAfterInput();
        //! render to screen
        Menu_Render();
    }

        //banner ss
        if(ssTimer_2 == 0)
            ssTimer_2 = gettime();

        if((ssFirst && !screensaverThreadHalt && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) ||
          (!screensaverThreadHalt && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0 &&
             diff_sec(ssTimer_2, gettime()) > bannerTimer)) {
            //cnt_tes++;
            //printf("disIs: %d", cnt_tes);

            //fade-out effect
            for(i = ssFirst ? 255 : 0; i <= 255; i += 15)
            {
                //Avoid the distortion caused in 4:3 mode, the extra resolution
                //isn't useful if the texture has to be scaled.

                //don't bother triggering the first fade
                if(ssFirst) {
                    doneSafe = true;
                    break;
                }

                if(CONF_GetAspectRatio() != CONF_ASPECT_16_9) {
                    for(i = ssFirst ? 255 : 0; i <= 255; i += 15)
                    {
                        doneSafe = false;
                        mainWindow->draw();
                        Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);
                        Menu_Render();
                    }
                    doneSafe = true;
                    break;
                }

                GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
                GX_SetColorUpdate(GX_TRUE);
                GX_DrawDone();
                if (flip_pending) {
                    VIDEO_SetNextFramebuffer(xfb[whichfb]);
                    VIDEO_Flush();
                    whichfb ^= 1;
                    flip_pending = false;
                    VIDEO_WaitVSync();
                }

                int half_ht = vmode->efbHeight; // >> 2 causes trouble, but let's not do height.
                int half_wh = vmode->fbWidth / 2;
                bool pad_wh = (half_wh / 8) % 2;
                int corr_wh = half_wh + (8 * pad_wh);
                int y = 0;
                for (int x = 0; x < 2; x++)
                {
                    int hor_offset = (half_wh - (8 * pad_wh)) * x;

                    GX_SetScissor(hor_offset, half_ht * y, corr_wh + ((8 * pad_wh) * x), half_ht);
                    GX_SetScissorBoxOffset(hor_offset, half_ht * y);
                    GX_SetDispCopySrc(0, 0, corr_wh, half_ht);

                    doneSafe = false;
                    mainWindow->draw();
                    Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);

                    u32 xfb_offset = (((vmode->fbWidth * VI_DISPLAY_PIX_SZ) * (vmode->xfbHeight / 2)) * y) + ((half_wh * VI_DISPLAY_PIX_SZ) * x);
                    GX_CopyDisp((void *)((u32)xfb[whichfb] + xfb_offset), GX_TRUE);
                }
            }
            doneSafe = true;

            //old fade-out effect
        /*  for(i = ssFirst ? 255 : 0; i <= 255; i += 15)
            {
                doneSafe = false;
                mainWindow->draw();
                Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);
                Menu_Render();
            }
            doneSafe = true; */
            // Avoid burn-in reduction to work in video tab ss.
            dontdim = true;

            ssFirst = false;
            thumbLoad = true;
            banner_pic = 1;
            bannerSSactive = true;
            // account for drift
            if(changeDirection)
                lessPos = 0;
            changeDirection ^= 1;

            if(thumbImg)
                thumbImg->setVisible(false);
            ssTimer_2 = 0;
        }

        if(userInput[0].wpad->data_present > 0 || (userInput[0].pad.btns_d > 0 &&
                                            userInput[0].pad.btns_d != 0x1000) ||
                                            userInput[0].pad.stickX < -36 ||
                                            userInput[0].pad.stickY < -36 ||
                                            userInput[0].pad.stickX > 36 ||
                                            userInput[0].pad.stickY > 36 ||
                                            //3DS Controller
                                            userInput[0].cpad.data.down > 0)
        {
            if(ssTimer != 0)
            {
                ssTimer = 0;
                screensaverThreadHalt = 1;
            }
        }
        else if(!slideshow)
        {
            if(ssTimer == 0)
                ssTimer = gettime();

            if(diff_sec(ssTimer, gettime()) > (u32)(WiiSettings.screensaverDelay-60)) //-50 for quick test
                ResumeScreensaverThread();
            if(WiiSettings.screenDim == 1 && !dontdim) {
                if(diff_sec(ssTimer, gettime()) > (u32)(WiiSettings.screensaverDelay-60+4)) {
                    *HW_VIDIM |= 1 << 7; // Enable dimming
                    //*HW_VIDIM |= 1 << 5; //luma = 2
                    *HW_VIDIM |= 1 << 4;
                    //*HW_VIDIM |= 1 << 3;
                    //*HW_VIDIM |= 1 << 2; //chroma = 2
                    *HW_VIDIM |= 1 << 1;
                    //*HW_VIDIM |= 1 << 0;
                }
            }
        }

        // Hack to reconnect radio streams
        if(waitReload && reloadTimer == 0)
            reloadTimer = gettime();
        if(waitReload && loadedFile[0] != 0 && diff_sec(reloadTimer, gettime()) > 72) {
            waitReload = 0;
            reloadTimer = 0;

            //if(add_time != 0)
            //  ++test_if_work;

            //60 doesn't work...
            //65...doesn't work...
            //68...doesn't work...
            //69...works
            //99 secs works but can be better

            //LoadNewFile();
            //it keeps crashing but works sometimes.

            //if()
            //  wiiLoadFile("http://shirayuki.org:9200/", NULL);
            //else
            getMESS = 0;
            wiiLoadFile(loadedFile, NULL);
        }

        CheckSleepTimer();

        if(userInput[0].wpad->btns_d & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME) ||
                userInput[0].pad.btns_d & PAD_BUTTON_START || userInput[0].cpad.data.down & CTR_BUTTON_START)
            ExitRequested = true; // exit program
            //ResumeScreensaverThread(); // for quicker testing

        if(ExitRequested)
        {
            if(screensaverThreadHalt) {
                for(i = 0; i <= 255; i += 15)
                {
                    mainWindow->draw();
                    Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);
                    Menu_Render();
                }
            } else {
                for(i = 0; i <= 255; i += 15)
                {
                    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
                    GX_SetColorUpdate(GX_TRUE);
                    GX_DrawDone();
                    if (flip_pending) {
                        VIDEO_SetNextFramebuffer(xfb[whichfb]);
                        VIDEO_Flush();
                        whichfb ^= 1;
                        flip_pending = false;
                        VIDEO_WaitVSync();
                    }
                    int half_ht = vmode->efbHeight; // >> 2 causes trouble, but let's not do height.
                    int half_wh = vmode->fbWidth / 2;
                    bool pad_wh = (half_wh / 8) % 2;
                    int corr_wh = half_wh + (8 * pad_wh);
                    int y = 0;
                    for (int x = 0; x < 2; x++)
                    {
                        int hor_offset = (half_wh - (8 * pad_wh)) * x;
                        GX_SetScissor(hor_offset, half_ht * y, corr_wh + ((8 * pad_wh) * x), half_ht);
                        GX_SetScissorBoxOffset(hor_offset, half_ht * y);
                        GX_SetDispCopySrc(0, 0, corr_wh, half_ht);

                        mainWindow->draw();
                        Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, i},1);
                        u32 xfb_offset = (((vmode->fbWidth * VI_DISPLAY_PIX_SZ) * (vmode->xfbHeight / 2)) * y) + ((half_wh * VI_DISPLAY_PIX_SZ) * x);
                        GX_CopyDisp((void *)((u32)xfb[whichfb] + xfb_offset), GX_TRUE);
                    }
                }
            }
            // Turn off dimming on exit
            if(WiiSettings.screenDim == 1)
                *HW_VIDIM &= ~1 << 7;
            // Clean fallback server
            if(hide_onlinemediafolder)
                WiiSettings.onlinemediaFolder[0] = 0;

            // Update message board time
            Playlog_Exit();

            guiShutdown = true;
            guiHalt = 1;
            ActivateExitThread();
            SaveFolder();
        }
        usleep(THREAD_SLEEP);
    }
    return NULL;
}

extern "C" void ShutdownGui()
{
    if(menuMode == 1) // prevent MPlayer from shutting down OSD
        return;

    guiShutdown = true;
    CancelAction();
    SuspendGui();

    while(menuMode != 1)
        usleep(100); // wait for GUI mode to switch
}

static void ResetText()
{
    LoadLanguage();

    videobar->resetText();
    audiobar->resetText();

    if(mainWindow)
        mainWindow->resetText();
}

static int currentFont = FONT_DEFAULT;
static u8 *ext_font_ttf = NULL;
static u8 *fallback_ttf = NULL; // a language font lent to the built-in one, in the same memory

/****************************************************************************
 * LoadFallbackFont
 *
 * Reads a language font so the built-in font can borrow glyphs from it for
 * file names in other scripts. Only while no language font is loaded, as
 * both use the language font's memory. FreeTypeGX closes the old fallback
 * face before calling this.
 ***************************************************************************/
u8 *LoadFallbackFont(int font, u32 *size)
{
    static const char *files[] = { "jp.ttf", "ko.ttf", "zh_cn.ttf", "zh_tw.ttf" };

    if(fallback_ttf)
    {
        mem2_free(fallback_ttf, MEM2_EXTFONT);
        fallback_ttf = NULL;
    }
    if(currentFont != FONT_DEFAULT || font < FALLBACK_JP || font > FALLBACK_ZH_TW)
        return NULL;

    char filepath[MAXPATHLEN];
    sprintf(filepath, "%s/%s", appPath, files[font]);
    FILE *file = fopen(filepath, "rb");
    if(!file)
        return NULL;

    fseeko(file, 0, SEEK_END);
    u32 loadSize = ftello(file);
    if(loadSize > 0 && AddMem2Area(loadSize+1024, MEM2_EXTFONT))
    {
        fallback_ttf = (u8 *)mem2_memalign(32, loadSize, MEM2_EXTFONT);
        fseeko(file, 0, SEEK_SET);
        if(fallback_ttf && fread(fallback_ttf, 1, loadSize, file) != loadSize)
        {
            mem2_free(fallback_ttf, MEM2_EXTFONT);
            fallback_ttf = NULL;
        }
    }
    fclose(file);
    *size = loadSize;
    return fallback_ttf;
}

void ChangeLanguage()
{
    char error[128] = {0};

    if(WiiSettings.language >= 0 && WiiSettings.language < LANG_LENGTH)
    {
        char filepath[MAXPATHLEN];
        int newFont = 0;

        switch(WiiSettings.language)
        {
            case LANG_KOREAN:
                if(currentFont == FONT_KOREAN) return;
                sprintf(filepath, "%s/ko.ttf", appPath);
                newFont = FONT_KOREAN;
                break;
            case LANG_JAPANESE:
                if(currentFont == FONT_JAPANESE) return;
                sprintf(filepath, "%s/jp.ttf", appPath);
                newFont = FONT_JAPANESE;
                break;
            case LANG_SIMP_CHINESE:
                if(currentFont == FONT_SIMP_CHINESE) return;
                sprintf(filepath, "%s/zh_cn.ttf", appPath);
                newFont = FONT_SIMP_CHINESE;
                break;
            case LANG_TRAD_CHINESE:
                if(currentFont == FONT_TRAD_CHINESE) return;
                sprintf(filepath, "%s/zh_tw.ttf", appPath);
                newFont = FONT_TRAD_CHINESE;
                break;
            case LANG_ENGLISH:
            case LANG_GERMAN:
            case LANG_FRENCH:
            case LANG_SPANISH:
            case LANG_ITALIAN:
            case LANG_DUTCH:
                //if(currentFont == FONT_GENERIC) return;
                sprintf(filepath, "%s/def.ttf", appPath);
                newFont = FONT_GENERIC;
                break;
        }

        // try to load font
restart:
        FILE *file = fopen (filepath, "rb");

        if(file)
        {
            if(fallback_ttf) // the language font needs this memory
            {
                SuspendGui();
                DropFallbackFont();
                mem2_free(fallback_ttf, MEM2_EXTFONT);
                fallback_ttf = NULL;
            }

            fseeko(file,0,SEEK_END);
            u32 loadSize = ftello(file);

            if(loadSize == 0)
            {
                if(remove(filepath) == 0)
                {
                    goto restart;
                }
                else
                {
                    ErrorPrompt("Error opening font file!");
                    goto error;
                }
            }

            if(ext_font_ttf)
            {
                SuspendGui();
                mem2_free(ext_font_ttf, MEM2_EXTFONT);
                ext_font_ttf = NULL;
            }

            if(AddMem2Area(loadSize+1024,MEM2_EXTFONT))
            {
                ext_font_ttf = (u8 *)mem2_memalign(32, loadSize, MEM2_EXTFONT); // can be a problem we have to see how to manage it
                if(ext_font_ttf)
                {
                    fseeko(file,0,SEEK_SET);
                    fread (ext_font_ttf, 1, loadSize, file);
                }
            }
            fclose(file);

            if(ext_font_ttf)
            {
                SuspendGui();
                DeinitFreeType();

                currentFont = newFont;
                if(InitFreeType(ext_font_ttf, loadSize))
                {
                    ResetText();
                    ResumeGui();
                    return;
                }
                else
                {
                    sprintf(error, "Could not change language. The font file is corrupted!");
                }
            }
            else
            {
                sprintf(error, "Could not change language. Not enough memory!");
            }
        }
error:
        WiiSettings.language = WiiSettings.language;
        if(WiiSettings.language == LANG_KOREAN || WiiSettings.language == LANG_JAPANESE ||
            WiiSettings.language == LANG_SIMP_CHINESE || WiiSettings.language == LANG_TRAD_CHINESE)
            WiiSettings.language = LANG_ENGLISH;
    }

    if(currentFont != FONT_DEFAULT)
    {
        SuspendGui();
        DeinitFreeType();
        if(ext_font_ttf) mem2_free(ext_font_ttf, MEM2_EXTFONT);
        ext_font_ttf = NULL;
        RemoveMem2Area(MEM2_EXTFONT); // hand the language font's memory back
        InitFreeType((u8*)font_ttf, font_ttf_size);
        currentFont = FONT_DEFAULT;
        ResetText();
        ResumeGui();

        if(error[0] != 0)
            ErrorPrompt(error);
    }
    else
    {
        SuspendGui();
        ResetText();
        ResumeGui();
    }
}

// A theme given as a launch argument wins until the setting is changed
static bool themeFromArgument = false;

static void ApplyThemeSetting()
{
    isDynamic = WiiSettings.theme >= ThemeCount();
    strcpy(curTheme, isDynamic ? "dynamic" : ThemeName(WiiSettings.theme));
    ChangeTheme();
}

void ChangeTheme()
{
    if(curTheme[0] == 0)
        strcpy(curTheme, ThemeName(0));

    SuspendGui();
    if(strcmp(curTheme, "random") == 0 || strcmp(curTheme, "dynamic") == 0)
    {
        int val = rand() % ThemeCount();
        if(val == isRepeat)
            val = (val + 1) % ThemeCount();
        isRepeat = val;
        strcpy(curTheme, ThemeName(val));
    }

    if(strcmp(curTheme, "blank") == 0)
    {
        bgImg->setAlpha(0);
    }
    else
    {
        int theme = ThemeFind(curTheme);
        if(theme < 0)
            theme = 0;
        bgImg->setAlpha(200);
        bgImg->Render(theme);
        navDivider->setImage(nav_divider_png);
        ThemeTint(navDivider, theme);
        btnBottom->setImage(button_bottom_png);
        ThemeTint(btnBottom, theme);
        btnBottomOver->setImage(button_bottom_over_png);
        ThemeTint(btnBottomOver, theme);
        arrowRightSmall->setImage(arrow_right_small_png);
        ThemeTint(arrowRightSmall, theme);
    }
    ResumeGui();
}

/****************************************************************************
 * RenderBackgroundAgain
 *
 * The background is dithered for the copy filter in use, so a change of the
 * Night Filter or Deflicker setting builds it again.
 ***************************************************************************/
static void RenderBackgroundAgain()
{
    const int theme = ThemeFind(curTheme);
    if(theme < 0)
        return;
    SuspendGui();
    bgImg->Render(theme);
    ResumeGui();
}

/****************************************************************************
 * WindowPrompt
 *
 * Displays a prompt window to user, with information, an error message, or
 * presenting a user with a choice
 ***************************************************************************/
int
WindowPrompt(const char *title, wchar_t *msg, const char *btn1Label, const char *btn2Label)
{
    if(!mainWindow || ExitRequested)
        return 0;

    int choice = -1;

    GuiWindow promptWindow(556,244);
    promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    promptWindow.setPosition(0, -10);
    GuiImageData dialogBox(dialogue_box_png);
    dialogBox.setStretch(556, 244, 32, 32);
    GuiImage dialogBoxImg(&dialogBox);
    dialogBoxImg.setAlpha(220);

    GuiText titleTxt(title, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    titleTxt.setPosition(0,18);
    GuiText msgTxt(NULL, 20, (PixelColor){255, 255, 255, 255});
    msgTxt.setWText(msg);
    msgTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    msgTxt.setPosition(0,-20);
    msgTxt.setWrap(true, 430);

    GuiText btn1Txt(btn1Label, 20, (PixelColor){255, 255, 255, 255});
    GuiImage btn1Img(btnOutline);
    GuiImage btn1ImgOver(btnOutlineOver);
    GuiButton btn1(btnOutline->getWidth(), btnOutline->getHeight());

    if(btn2Label)
    {
        btn1.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
        btn1.setPosition(20, -40);
    }
    else
    {
        btn1.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
        btn1.setPosition(0, -40);
    }

    btn1.setLabel(&btn1Txt);
    btn1.setImage(&btn1Img);
    btn1.setImageOver(&btn1ImgOver);
    btn1.setTrigger(trigA);
    btn1.setSelectable(false);
    btn1.setEffectGrow();

    GuiText btn2Txt(btn2Label, 20, (PixelColor){255, 255, 255, 255});
    GuiImage btn2Img(btnOutline);
    GuiImage btn2ImgOver(btnOutlineOver);
    GuiButton btn2(btnOutline->getWidth(), btnOutline->getHeight());
    btn2.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    btn2.setPosition(-20, -40);
    btn2.setLabel(&btn2Txt);
    btn2.setImage(&btn2Img);
    btn2.setImageOver(&btn2ImgOver);
    btn2.setTrigger(trigA);
    btn2.setSelectable(false);
    btn2.setEffectGrow();

    promptWindow.append(&dialogBoxImg);
    promptWindow.append(&titleTxt);
    promptWindow.append(&msgTxt);
    promptWindow.append(&btn1);

    if(btn2Label)
        promptWindow.append(&btn2);

    promptWindow.setEffect(EFFECT::FADE, 50);
    CancelAction();

    bool isDisabled = mainWindow->find(disabled);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    if(!isDisabled)
        mainWindow->append(disabled);
    mainWindow->append(&promptWindow);
    ResumeGui();

    while(choice == -1)
    {
        usleep(THREAD_SLEEP);

        // A and B answer without the pointer, as on the GameCube and 3DS
        // controllers. A takes the first button only while the pointer is off
        // screen, so a press that just misses Cancel doesn't mean OK, and not
        // when the D-pad is on a button, which answers through its own trigger.
        // B takes the second button anywhere.
        u32 wbtns = userInput[0].wpad->btns_d;
        bool onButton = btn1.getState() == STATE::SELECTED || btn1.getState() == STATE::CLICKED ||
                        btn2.getState() == STATE::SELECTED || btn2.getState() == STATE::CLICKED;

        if(btn1.getState() == STATE::CLICKED || userInput[0].pad.btns_d == PAD_BUTTON_A ||
                userInput[0].cpad.data.down == CTR_BUTTON_A ||
                ((wbtns & (WPAD_BUTTON_A | WPAD_CLASSIC_BUTTON_A)) && !userInput[0].wpad->ir.valid && !onButton))
            choice = 1;
        else if(btn2.getState() == STATE::CLICKED || userInput[0].pad.btns_d == PAD_BUTTON_B ||
                userInput[0].cpad.data.down == CTR_BUTTON_B ||
                (wbtns & (WPAD_BUTTON_B | WPAD_CLASSIC_BUTTON_B)))
            choice = 0;

        if(guiShutdown)
            choice = 0;
    }

    promptWindow.setEffect(EFFECT::FADE, -50);
    while(promptWindow.getEffect() > 0 && !guiShutdown) usleep(THREAD_SLEEP);
    SuspendGui();
    mainWindow->remove(&promptWindow);
    if(!isDisabled)
        mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();
    return choice;
}

int WindowPrompt(const char *title, const char *msg, const char *btn1Label, const char *btn2Label)
{
    wchar_t *tempmsg = charToWideChar(gettext(msg));
    int res = WindowPrompt(title, tempmsg, btn1Label, btn2Label);
    delete[] tempmsg;
    return res;
}

/****************************************************************************
 * ProgressWindow
 *
 * Opens a window, which displays progress to the user. Can either display a
 * progress bar showing % completion, or a throbber that only shows that an
 * action is in progress.
 ***************************************************************************/
static int progsleep = 0;
static UpdateCallback progressCancelCallback = NULL;

static void
ProgressWindow(char *title, char *msg)
{
    GuiWindow promptWindow(556,244);
    promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    promptWindow.setPosition(0, -10);
    GuiImageData dialogBox(dialogue_box_png);
    dialogBox.setStretch(556, 244, 32, 32);
    GuiImage dialogBoxImg(&dialogBox);
    dialogBoxImg.setAlpha(220);

    int baroffset = 556/2 - progressEmpty->getWidth()/2;

    GuiImage progressEmptyImg(progressEmpty);
    progressEmptyImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    progressEmptyImg.setPosition(baroffset, 40);

    GuiImage progressLeftImg(progressLeft);
    progressLeftImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    progressLeftImg.setPosition(baroffset, 40);
    progressLeftImg.setVisible(false);

    GuiImage progressMidImg(progressMid);
    progressMidImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    progressMidImg.setPosition(baroffset+8, 40);
    progressMidImg.setTile(0);

    GuiImage progressLineImg(progressLine);
    progressLineImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    progressLineImg.setPosition(baroffset+8, 40);
    progressLineImg.setVisible(false);

    GuiImage progressRightImg(progressRight);
    progressRightImg.setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
    progressRightImg.setPosition(-baroffset, 40);
    progressRightImg.setVisible(false);

    GuiImage throbberImg(throbber);
    throbberImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    throbberImg.setPosition(0, 40);

    GuiText titleTxt(title, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    titleTxt.setPosition(0,18);
    GuiText msgTxt(msg, 20, (PixelColor){255, 255, 255, 255});
    msgTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    msgTxt.setPosition(0, 80);

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());

    cancelBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(0, -20);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setSelectable(false);
    cancelBtn.setEffectGrow();
    cancelBtn.setUpdateCallback(progressCancelCallback);

    promptWindow.append(&dialogBoxImg);
    promptWindow.append(&titleTxt);
    promptWindow.append(&msgTxt);

    if(progressCancelCallback)
    {
        msgTxt.setPosition(0, 60);
        throbberImg.setPosition(0, 10);
        promptWindow.append(&cancelBtn);
    }

    if(showProgress == 1)
    {
        promptWindow.append(&progressEmptyImg);
        promptWindow.append(&progressLeftImg);
        promptWindow.append(&progressMidImg);
        promptWindow.append(&progressLineImg);
        promptWindow.append(&progressRightImg);
    }
    else
    {
        promptWindow.append(&throbberImg);
    }

    // wait to see if progress flag changes soon
    progsleep = 400000;

    while(progsleep > 0)
    {
        if(!showProgress)
            break;
        usleep(THREAD_SLEEP);
        progsleep -= THREAD_SLEEP;
    }

    if(!showProgress || progressThreadHalt > 0)
        return;

    SuspendGui();
    STATE oldState = mainWindow->getState();
    bool isDisabled = mainWindow->find(disabled);
    mainWindow->setState(STATE::DISABLED);
    if(!isDisabled)
        mainWindow->append(disabled);
    mainWindow->append(&promptWindow);
    ResumeGui();

    float angle = 0;
    u32 count = 0;
    float done = 0;
    int tile = 0;
    int maxtile = (progressEmpty->getWidth()-16)/4;

    while(showProgress && progressThreadHalt == 0)
    {
        progsleep = 20000;

        while(progsleep > 0)
        {
            if(!showProgress)
                break;
            usleep(THREAD_SLEEP);
            progsleep -= THREAD_SLEEP;
        }

        if(ssTimer != 0) //avoind the screensaver, it causes weird glitches
        {
            ssTimer = 0;
            screensaverThreadHalt = 1;
        }

        if(showProgress == 1)
        {
            done = progressDone/(float)progressTotal;

            if(done > 0.02)
            {
                progressLeftImg.setVisible(true);
                tile = (maxtile+2)*(done-0.02);
                if(tile > maxtile) tile = maxtile;
                progressMidImg.setTile(tile);
                progressLineImg.setPosition(baroffset+8 + tile*4, 40);
                progressLineImg.setVisible(true);
            }

            if(tile == maxtile)
            {
                progressLineImg.setVisible(false);
                progressRightImg.setVisible(true);
            }
        }
        else if(showProgress == 2)
        {
            if(count % 5 == 0)
            {
                angle+=45.0f;
                if(angle >= 360.0f)
                    angle = 0;
                throbberImg.setAngle(angle);
            }
            ++count;
        }
    }

    SuspendGui();
    mainWindow->remove(&promptWindow);
    if(!isDisabled)
        mainWindow->remove(disabled);
    mainWindow->setState(oldState);
    ResumeGui();
}

static void *ProgressThread (void *arg)
{
    while(1)
    {
        if(progressThreadHalt == 1)
            LWP_SuspendThread (progressthread);
        if(progressThreadHalt == 2)
            return NULL;

        ProgressWindow(progressTitle, progressMsg);
        usleep(THREAD_SLEEP);
    }
    return NULL;
}

/****************************************************************************
 * CancelAction
 *
 * Signals the GUI progress window thread to halt, and waits for it to
 * finish. Prevents multiple progress window events from interfering /
 * overriding each other.
 ***************************************************************************/
void
CancelAction()
{
    progressThreadHalt = 1;
    showProgress = 0;
    progressCancelCallback = NULL;

    if(progressthread == LWP_THREAD_NULL)
        return;

    // wait for thread to finish
    while(!LWP_ThreadIsSuspended(progressthread))
        usleep(THREAD_SLEEP);
}

/****************************************************************************
 * ShowProgress
 *
 * Updates the variables used by the progress window for drawing a progress
 * bar. Also resumes the progress window thread if it is suspended.
 ***************************************************************************/
extern "C" {
void
ShowProgress (const char *msg, int done, int total)
{
    if(progressthread == LWP_THREAD_NULL || guiShutdown)
        return;

    if(!mainWindow || ExitRequested)
        return;

    if(total <= 0 || done < 0) // invalid values
        return;

    if(done > total) // this shouldn't happen
        done = total;

    if(showProgress != 1)
        CancelAction(); // wait for previous progress window to finish

    snprintf(progressMsg, 200, "%s", gettext(msg));
    sprintf(progressTitle, "Please Wait");
    progressThreadHalt = 0;
    showProgress = 1;
    progressTotal = total;
    progressDone = done;

    LWP_ResumeThread (progressthread);
}
}
/****************************************************************************
 * ShowAction
 *
 * Shows that an action is underway. Also resumes the progress window thread
 * if it is suspended.
 ***************************************************************************/
void
ShowAction (const char *msg, UpdateCallback cancelCallback)
{
    if(!mainWindow || ExitRequested)
        return;

    if(progressthread == LWP_THREAD_NULL || guiShutdown)
        return;

    if(showProgress != 2)
        CancelAction(); // wait for previous progress window to finish

    // Reduce the loop times for ADX/BRSTM/etc to 0 so that other files load freely
    wiiSpecialLoops(0);
    //loop_ed_point = 0;

    snprintf(progressMsg, 200, "%s", gettext(msg));
    sprintf(progressTitle, "Please Wait");
    progressThreadHalt = 0;
    showProgress = 2;
    progressDone = 0;
    progressTotal = 0;
    progressCancelCallback = cancelCallback;

    LWP_ResumeThread (progressthread);
}

void
ShowAction (const char *msg)
{
    ShowAction (msg, NULL);
}

void ErrorPrompt(const char *msg)
{
    WindowPrompt("Error", gettext(msg), "OK", NULL);
}

int ErrorPromptRetry(const char *msg)
{
    return WindowPrompt("Error", gettext(msg), "Retry", "Cancel");
}

void ErrorPrompt(wchar_t *msg)
{
    WindowPrompt("Error", msg, "OK", NULL);
}

int ErrorPromptRetry(wchar_t *msg)
{
    return WindowPrompt("Error", msg, "Retry", "Cancel");
}

void InfoPrompt(const char *msg)
{
    WindowPrompt("Information", gettext(msg), "OK", NULL);
}

void InfoPrompt(const char *title, const char *msg)
{
    WindowPrompt(title, gettext(msg), "OK", NULL);
}

void InfoPrompt(wchar_t *msg)
{
    WindowPrompt("Information", msg, "OK", NULL);
}

void InfoPrompt(const char *title, wchar_t *msg)
{
    WindowPrompt(title, msg, "OK", NULL);
}

/****************************************************************************
 * OnScreenKeyboard
 *
 * Opens an on-screen keyboard window, with the data entered being stored
 * into the specified variable.
 ***************************************************************************/
bool OnScreenKeyboard(char *var, u32 maxlen)
{
    int save = -1;

    GuiKeyboard keyboard(var, maxlen);

    GuiText okBtnTxt("OK", 20, (PixelColor){255, 255, 255, 255});
    GuiImage okBtnImg(btnOutline);
    GuiImage okBtnImgOver(btnOutlineOver);
    GuiButton okBtn(btnOutline->getWidth(), btnOutline->getHeight());

    okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    okBtn.setPosition(25, -25);

    okBtn.setLabel(&okBtnTxt);
    okBtn.setImage(&okBtnImg);
    okBtn.setImageOver(&okBtnImgOver);
    okBtn.setTrigger(trigA);
    okBtn.setEffectGrow();

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());
    cancelBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(-25, -25);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setEffectGrow();

    keyboard.append(&okBtn);
    keyboard.append(&cancelBtn);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    mainWindow->append(&keyboard);
    ResumeGui();

    while(save == -1)
    {
        usleep(THREAD_SLEEP);

        if(okBtn.getState() == STATE::CLICKED || keyboard.enterPressed)
            save = 1;
        else if(cancelBtn.getState() == STATE::CLICKED || keyboard.backPressed) // B with no text left, or Esc
            save = 0;
    }

    if(save)
        snprintf(var, maxlen+1, "%s", keyboard.kbtextstr);

    SuspendGui();
    mainWindow->remove(&keyboard);
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();

    return save;
}

bool OnScreenKeypad(char *var, u32 maxlen, bool enableNegative = false)
{
    int save = -1;

    GuiKeypad keypad(var, maxlen);

    if(enableNegative)
        keypad.enableNegative();

    GuiText okBtnTxt("OK", 20, (PixelColor){255, 255, 255, 255});
    GuiImage okBtnImg(btnOutline);
    GuiImage okBtnImgOver(btnOutlineOver);
    GuiButton okBtn(btnOutline->getWidth(), btnOutline->getHeight());

    okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    okBtn.setPosition(25, -25);

    okBtn.setLabel(&okBtnTxt);
    okBtn.setImage(&okBtnImg);
    okBtn.setImageOver(&okBtnImgOver);
    okBtn.setTrigger(trigA);
    okBtn.setEffectGrow();

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());
    cancelBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(-25, -25);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setEffectGrow();

    keypad.append(&okBtn);
    keypad.append(&cancelBtn);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    mainWindow->append(&keypad);
    ResumeGui();

    while(save == -1)
    {
        usleep(THREAD_SLEEP);

        if(okBtn.getState() == STATE::CLICKED)
            save = 1;
        else if(cancelBtn.getState() == STATE::CLICKED)
            save = 0;
    }

    if(save)
        snprintf(var, maxlen+1, "%s", keypad.kptextstr);

    SuspendGui();
    mainWindow->remove(&keypad);
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();

    return save;
}

/****************************************************************************
 * SettingWindow
 *
 * Opens a new window, with the specified window element appended. Allows
 * for a customizable prompted setting.
 ***************************************************************************/
static int
SettingWindow(const char *title, GuiWindow *w)
{
    int save = -1;

    GuiWindow promptWindow(556,244);
    promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    GuiImageData dialogBox(dialogue_box_png);
    dialogBox.setStretch(556, 244, 32, 32);
    GuiImage dialogBoxImg(&dialogBox);
    dialogBoxImg.setAlpha(220);

    GuiText titleTxt(title, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    titleTxt.setPosition(0,18);

    GuiText okBtnTxt("OK", 20, (PixelColor){255, 255, 255, 255});
    GuiImage okBtnImg(btnOutline);
    GuiImage okBtnImgOver(btnOutlineOver);
    GuiButton okBtn(btnOutline->getWidth(), btnOutline->getHeight());

    okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    okBtn.setPosition(20, -25);

    okBtn.setLabel(&okBtnTxt);
    okBtn.setImage(&okBtnImg);
    okBtn.setImageOver(&okBtnImgOver);
    okBtn.setTrigger(trigA);
    okBtn.setSelectable(false);
    okBtn.setEffectGrow();

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());
    cancelBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(-20, -25);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setSelectable(false);
    cancelBtn.setEffectGrow();

    promptWindow.append(&dialogBoxImg);
    promptWindow.append(&titleTxt);
    promptWindow.append(&okBtn);
    promptWindow.append(&cancelBtn);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    mainWindow->append(&promptWindow);
    mainWindow->append(w);
    ResumeGui();

    while(save == -1)
    {
        usleep(THREAD_SLEEP);

        if(okBtn.getState() == STATE::CLICKED)
            save = 1;
        else if(cancelBtn.getState() == STATE::CLICKED)
            save = 0;

        else if(userInput[0].pad.btns_d == PAD_BUTTON_A ||
                userInput[0].cpad.data.down == CTR_BUTTON_A)
            save = 1;
        else if(userInput[0].pad.btns_d == PAD_BUTTON_B ||
                userInput[0].cpad.data.down == CTR_BUTTON_B ||
                userInput[0].wpad->btns_d & WPAD_CLASSIC_BUTTON_B)
            save = 0;
    }
    SuspendGui();
    mainWindow->remove(&promptWindow);
    mainWindow->remove(w);
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();
    return save;
}

/****************************************************************************
 * CreditsWindow
 * Display credits, legal copyright and licence
 *
 * THIS MUST NOT BE REMOVED OR DISABLED IN ANY DERIVATIVE WORK
 ***************************************************************************/

//int debug_mem = 0;
char name[] = "Diego A.";

//static vu32* SIPOLL = (vu32*)0xCC006430;

/*int lp0 = 0;
int lp1 = 0;
int lp2 = 0;
int lp3 = 0;
*/

// these are used in cache2.c, move 'em, and name them better geez
//int getMESS = 0;
int cntReconnect = 0;

static void CreditsWindow()
{
    int i = 0;
    int y = 76;

    GuiWindow *oldWindow = mainWindow;
    GuiWindow creditsWindow(screenwidth, screenheight);

    creditsWindow.append(bgImg);

    GuiImage logoImg(logo);
    logoImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    logoImg.setPosition(0, 30);

    creditsWindow.append(&logoImg);

    GuiWindow alignWindow(0, screenheight);
    alignWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    creditsWindow.append(&alignWindow);

    int numEntries = 19;
    GuiText *txt[numEntries];

    wchar_t appVersion[20];
    swprintf(appVersion, 20, L"%s %s", gettext("Version"), APPVERSION);

    char iosVersion[30];

    sprintf(iosVersion, "IOS: %d", IOS_GetVersion());

    txt[i] = new GuiText(NULL, 16, (PixelColor){255, 255, 255, 255});
    txt[i]->setWText(appVersion);
    txt[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    txt[i]->setPosition((screenwidth/2)-45,30); i++;

    txt[i] = new GuiText(iosVersion, 16, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    txt[i]->setPosition((screenwidth/2)-45,56); i++;

    txt[i] = new GuiText(" ", 16, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    txt[i]->setPosition(0,y); i++; y+=44;

    txt[i] = new GuiText("Programming", 20, (PixelColor){160, 160, 160, 255});
    txt[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    txt[i]->setPosition(-15,y); i++;
    txt[i] = new GuiText(name, 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++;

    txt[i] = new GuiText("|  DeltaResero", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15+94,y); i++; y+=26;

    txt[i] = new GuiText("Tantric", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++;

    txt[i] = new GuiText("|  rodries", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15+94,y); i++; y+=26;

    txt[i] = new GuiText("Extrems", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++;

    txt[i] = new GuiText("|  FFmpeg", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15+94,y); i++; y+=26;

    //break
    txt[i] = new GuiText(" ", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++; y+=26;

    txt[i] = new GuiText("Menu artwork", 20, (PixelColor){160, 160, 160, 255});
    txt[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    txt[i]->setPosition(-15,y); i++;
    txt[i] = new GuiText("Sam Mularczyk", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++; y+=26;

    txt[i] = new GuiText("Logo", 20, (PixelColor){160, 160, 160, 255});
    txt[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    txt[i]->setPosition(-15,y); i++;
    txt[i] = new GuiText("Psyche & drmr", 20, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    txt[i]->setPosition(15,y); i++; y+=44;

    txt[i] = new GuiText("\0Thanks to", 20, (PixelColor){160, 160, 160, 255});
    txt[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    txt[i]->setPosition(0,y); i++; y+=36;

    txt[i] = new GuiText("\0Yuji Naka", 16, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    txt[i]->setPosition(0,y); i++; y+=20;

    txt[i] = new GuiText("\0Makoto Raiku", 16, (PixelColor){255, 255, 255, 255});
    txt[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    txt[i]->setPosition(0,y); i++; y+=44;

    txt[i] = new GuiText("\0This is a private build of WiiMC.", 14, (PixelColor){160, 160, 160, 255});
    txt[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    txt[i]->setPosition(0,y);
    txt[i]->setWrap(true, 500);

    for(i=0; i < numEntries; i++)
        alignWindow.append(txt[i]);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    creditsWindow.append(&backBtn);

    SuspendGui();
    mainWindow = &creditsWindow;
    ResumeGui();

    while(creditsThreadHalt == 0)
    {
        usleep(THREAD_SLEEP);

        // without the pointer, A is on the only button there is
        if(!GuiPointerOn(&userInput[0]) && backBtn.getState() == STATE::DEFAULT)
            backBtn.setState(STATE::SELECTED);

        if(backBtn.getState() == STATE::CLICKED)
            break;
    }

    SuspendGui();
    mainWindow = oldWindow;
    ResumeGui();

    if(isDynamic) {
        sprintf(curTheme, "%s", "dynamic");
        ChangeTheme();
    }

    for(i=0; i < numEntries; i++)
        delete txt[i];

/*  FILE* fp = fopen("sd1:/REGS_VI.bin", "wb");
    fwrite((void*)0xCC002000, 1, 0x40, fp);
    fclose(fp); */
}

static void *CreditsThread(void *arg)
{
    while(1)
    {
        LWP_SuspendThread (creditsthread);

        if(creditsThreadHalt == 2)
            break;

        CreditsWindow();
        usleep(THREAD_SLEEP);
    }
    return NULL;
}

static void ResumeCreditsThread()
{
    if(creditsthread == LWP_THREAD_NULL || guiShutdown)
        return;

    creditsThreadHalt = 0;
    LWP_ResumeThread(creditsthread);
}

static void DisplayCredits(void *ptr)
{
    if(logoBtn->getState() != STATE::CLICKED)
        return;

    logoBtn->resetState();
    ResumeCreditsThread();
}

static void UpdateAudiobarModeBtn()
{
    switch(WiiSettings.playOrder)
    {
        case PLAY_SINGLE:
            audiobarModeImg->setImage(actionbarSingle);
            audiobarModeTip->setText("Single Play");
            break;
        case PLAY_CONTINUOUS:
            audiobarModeImg->setImage(actionbarContinuous);
            audiobarModeTip->setText("Continuous Play");
            break;
        case PLAY_SHUFFLE:
            audiobarModeImg->setImage(actionbarShuffle);
            audiobarModeTip->setText("Shuffle");
            break;
        case PLAY_LOOP:
            audiobarModeImg->setImage(actionbarLoop);
            audiobarModeTip->setText("Loop");
            break;
        case PLAY_THROUGH:
            audiobarModeImg->setImage(actionbarThrough);
            audiobarModeTip->setText("Through");
            break;
    }
}

// A live stream plays at its live edge, so its bar shows full. It can't
// seek, so the bar stays disabled, and a disabled button never runs the
// update callback that fills it: fill it here.
static void ShowAudioProgressLive()
{
    audiobarProgressBtn->setVisible(true);
    audiobarProgressBtn->setState(STATE::DISABLED);
    audiobarProgressBtn->setAlpha(255);
    audiobarProgressLeftImg->setVisible(true);
    audiobarProgressMidImg->setVisible(true);
    audiobarProgressMidImg->setTile(86);
    audiobarProgressLineImg->setVisible(false);
    audiobarProgressRightImg->setVisible(true);
}

u16 numarray[8192];
static bool shuffleOnce = true;
unsigned get_inf = time(0);

static bool BNRonce = true;

//Shuffle ss banners, stackoverflow.com

void ShuffleBanners()
{
    //if(WiiSettings.bannerLimit == 1)
        //return;

    WiiSettings.bannerLimit = ParseJPEG();

    int low = 0;
    int high = WiiSettings.bannerLimit-1;

    int arraylength = high - low + 1; //not sure why, but it's including 0 so the 2 fixes that.
    //numarray[arraylength];

    /* Create array from low and high numbers provided. */
    int i;
    int j = low;
    for (i = 0; i < arraylength; i++)
    {
       numarray[i] = j + i;
     //  printf("%d\t", numarray[i]);
    }

    /* Shuffle array. */
    int temp;
    int randindex;
    for (i = 0; i < arraylength; i++)
    {
        temp = numarray[i];
        randindex = rand_r(&get_inf) % arraylength;
        if (numarray[i] == numarray[randindex])
        {
            i = i - 1;
        }
        else
        {
            numarray[i] = numarray[randindex];
            numarray[randindex] = temp;
        }
    }
}

/****************************************************************************
 * MenuBrowse
 ***************************************************************************/

static BROWSERENTRY *thumbIndex = NULL;
//static bool thumbLoad = false;
int embedded_pic = 0;

char locate_paths[1024] = { 0 };
char actual_path[1024] = { 0 };
char art_disp[256] = { 0 };
char art_disp_2[256] = { 0 };
bool same_dir = false;
bool secure_type = false; // Make sure xml info doesn't stick with other types

char year_txt[32] = { 0 };
char desc_txt[1024] = { 0 };

bool isTunein = false;
bool isYggdrasil = false;
//bool isAnisonFM = false; //moved, NOTE: anison.fm wants to drop http support
bool isCVGM = false;
char linktoArt[8*1024] = { 0 };
char finalArt[8*1024] = { 0 };
char dupeArt[8*1024] = { 0 }; // For verifying updates
char dataofArt[] = "http://yggdrasilradio.net/api/";
char transactionid[16] = { 0 };
static bool yggNoUpdate = false;
//int cnt_trans = 0;
//char dataofArt[] = "http://192.168.0.6:12345/download.json"; //server test
char dataofANISON[] = "http://anison.fm/status.php?widget=true";
char dataofCVGM[] = "http://www.cvgm.net/demovibes/ajax/nowplaying/";
//char defaultArt[] = "http://cdn-radiotime-logos.tunein.com/s120196q.png";
//char datArtTunein[] = "http://feed.tunein.com/profiles/s120196/nowPlaying"; // fails sometimes

//bool use_thumbs = true;
bool artFailed = false; // Used to reduce number of http requests when we know there is no link.

//int debug_space = 0;
//int artCounter = 0;

extern u8 *pos_pic;

static void *ThumbThread (void *arg)
{
    GuiImageData *thumb = NULL;
    char *thumbBuffer = (char *)mem2_malloc(880*1024, MEM2_OTHER);
    thumbLoad = false;
    thumbThreadHalt = 0;
    // tunein json is less than 3KB, adjust?
    char *upArt = (char *)mem2_malloc(1024*8, MEM2_DESC);
    char *dlBNR = (char *)mem2_malloc(4, MEM2_DESC);
    // built-in sites, anison.fm max size is unknown.
    char *upArt_hard = (char *)mem2_malloc(1024*8, MEM2_DESC);

    while(!thumbThreadHalt)
    {
                    // Avoid trying to load image if in the settings menu.
                    //if(menuCurrent > MENU_BROWSE_ONLINEMEDIA)
                        //thumbThreadHalt = 1;

                    if(upArt && upArt_hard && isUpdateArt) {
                            isUpdateArt = false;

                        //NOTE: Changing all sprintf to snprintf gave me constant crashes.
                        //Why? Maybe I should remove all snprintf to avoid random crashes?

                        // Call art parsing function here.
                        //memset solved crash when switching to settings from yggdrasil.
                        memset(upArt, 0, 1024*8);
                        memset(upArt_hard, 0, 1024*8);
                        int read = 0;
                        yggNoUpdate = false;

                        read = browser.selIndex->tunein != NULL ?
                            http_request(browser.selIndex->tunein, NULL, upArt, 1024*8, SILENT) : 0;
                            //http_request("https://yggdrasilradio.net/api/", NULL, upArt, 1024*8, SILENT) : 0;
                        char *pCh = NULL;

                        // Skip tunein if specified by settings
                        if((isYggdrasil && WiiSettings.yggdrasilQuality > YGG_TUNEIN)
                            || (isAnisonFM && WiiSettings.anisonfmQuality > ANISON_TUNEIN_ANISON))
                            read = 0;

                        // Modify json to grab the image link.
                        if(read > 0) {
                            sprintf(linktoArt, "%s", upArt);

                            pCh = strstr(linktoArt, "http://cdn-album"); // for Tunein
                            if(pCh) {
                                //sprintf(linktoArt, "%s", pCh);
                                snprintf(linktoArt, strlen(linktoArt), "%s", pCh);
                                //strtok(linktoArt, "\",");
                                char* loc_dot;
                                loc_dot = strchr(linktoArt,0x22); // "
                                if (loc_dot != NULL) {
                                    loc_dot-=1; // clip the 'g' in jpg
                                    *loc_dot = 0;
                                } else
                                    artFailed = true;
                            } else
                                artFailed = true;
                        } else
                            artFailed = true;

#if 1

                        if(pCh == NULL && isYggdrasil && WiiSettings.yggdrasilQuality > YGG_NONE) {
                            artFailed = false;
                            int read = 0;
                            char ygg_merge[64] = { 0 };
                            if(artFirst)
                                transactionid[0] = 0;
                            //char ygg_trans[8*1024] = { 0 };
                            sprintf(ygg_merge, "%s?transactionid=%s", dataofArt, transactionid);
                            read = http_request(ygg_merge, NULL, upArt_hard, 1024*8, SILENT); // use Yggdrasil site
                            if(read > 0) {
                                sprintf(linktoArt, "%s", upArt_hard);
                                //sprintf(ygg_trans, "%s", upArt_hard);
                            } else
                                yggNoUpdate = true;

                            //search for transactionid
                            if(linktoArt[0] > 0) {
                                char *dCh = strstr(linktoArt, "\"transactionid\"");
                                if(dCh) {
                                    dCh+=18;
                                    snprintf(transactionid, 16, "%s", dCh);
                                    char* loc_dot;
                                    loc_dot = strchr(transactionid,'"');
                                    if (loc_dot != NULL) {
                                        *loc_dot = 0;
                                    }
                                    //printf("give me info: %sx%d,,", transactionid, read);
                                    //++cnt_trans;
                                    //printf("give me info: %dx%dx%s,,", cnt_trans, read, transactionid);
                                }
                            }

                            if(WiiSettings.yggdrasilQuality != YGG_HI) {
                                // For thumbs
                                char *dCh = strstr(linktoArt, "songi"); // for site, thumb (more compatible)
                                //dCh+=9;

                                if(dCh) {
                                    dCh+=9;
                                    snprintf(linktoArt, strlen(linktoArt), "%s", dCh);
                                    char* loc_dot;
                                    loc_dot = strchr(linktoArt,',');
                                    if (loc_dot != NULL)
                                        *loc_dot = 0;
                                    else
                                        artFailed = true;
                                } else
                                    artFailed = true;
                            } else {
                                // For full-res site
                                char *dCh = strstr(linktoArt, "\"image\"");

                                if(dCh) {
                                    dCh+=10;
                                    snprintf(linktoArt, strlen(linktoArt), "%s", dCh);
                                    char* loc_dot;
                                    loc_dot = strchr(linktoArt,'"'); // " gets both jpg and png
                                    if (loc_dot != NULL) {
                                    //  loc_dot-=1; // clip the 'g' in jpg
                                        *loc_dot = 0;
                                    } else
                                        artFailed = true;
                                } else
                                    artFailed = true;
                            }
                        }
                        else if(pCh == NULL && isAnisonFM && WiiSettings.anisonfmQuality > ANISON_TUNEIN_ONLY) {
                            artFailed = false;
                            int read = 0;
                            read = http_request(dataofANISON, NULL, upArt_hard, 1024*8, SILENT); // use ANISON.FM site
                            if(read > 0) {
                                sprintf(linktoArt, "%s", upArt_hard);
                            }

                            char *dCh = strstr(linktoArt, "catalog");
                            //dCh+=9;

                            if(dCh) {
                                dCh+=9;
                                snprintf(linktoArt, strlen(linktoArt), "%s", dCh);
                                char* loc_dot;
                                loc_dot = strchr(linktoArt,'\\'); //0x5C
                                if (loc_dot != NULL)
                                    *loc_dot = 0;
                                else
                                    artFailed = true;
                            } else
                                artFailed = true;
                        }
                        else if(pCh == NULL && isCVGM) {
                            artFailed = false;
                            int read = 0;
                            read = http_request(dataofCVGM, NULL, upArt_hard, 1024*8, SILENT); // use CVGM site
                            if(read > 0) {
                                sprintf(linktoArt, "%s", upArt_hard);
                            }
                            // NOTE: for some reason hot/thumb/ is getting added to the final link but it doesn't match
                            // when I download the html file, site art works by chopping off those 10 characters.
                            char *dCh = strstr(linktoArt, "><img src");
                            //dCh+=32; // +10 for just the title

                            if(dCh) {
                                dCh+=32;
                                snprintf(linktoArt, strlen(linktoArt), "%s", dCh);
                                char* loc_dot;
                                loc_dot = strchr(linktoArt,'"');
                                if (loc_dot != NULL)
                                    *loc_dot = 0;
                                else
                                    artFailed = true;
                            } else
                                artFailed = true;
                        }
#endif
                        //printf("give me info: %s", linktoArt);
                        //test links
                        //http://yggdrasilradio.net/images/albumart/az_B6177_Beatless_Tokyo Performance Doll.jpg
                        //http://yggdrasilradio.net/images/albumart/az_B5275__Kawada Mami.jpg

                        if(pCh == NULL && isYggdrasil) {
                            switch(WiiSettings.yggdrasilQuality) {
                                case YGG_HI:
                                    sprintf(finalArt, "http://yggdrasilradio.net/images/albumart/%s", linktoArt); // site highest quality
                                    //TODO: test -- no longer append g to url.
                                    //clipping .jpg and adding 'g' fixes reconnection after no image.
                                    //this creates a small issue because not every file has the correct ext.
                                    //e.g. http://yggdrasilradio.net/images/albumart/az_B71819__Kimura%20Yuki.na
                                    break;
                                case YGG_THUMB_LARGE:
                                    sprintf(finalArt, "http://yggdrasilradio.net/images/albumart/largethumbs/%s.jpg", linktoArt); // site thumbs
                                    break;
                                case YGG_TUNEIN:
                                case YGG_THUMB:
                                    sprintf(finalArt, "http://yggdrasilradio.net/images/albumart/thumbs/%s.jpg", linktoArt); // site thumbs
                                    break;
                            }
                        } else if(pCh == NULL && isAnisonFM) {
                            switch(WiiSettings.anisonfmQuality)
                            {
                                case ANISON_TUNEIN_ANISON:  sprintf(finalArt, "http://anison.fm/resources/poster/200/%s.jpg", linktoArt);
                                    break;
                                case ANISON_JUST_ANISON:
                                case ANISON_POSTER:
                                case ANISON_POSTER_HI:
                                    sprintf(finalArt, "http://anison.fm/resources/poster/%d/%s.jpg", WiiSettings.anisonfmQuality, linktoArt);
                                    break;
                            }
                            //sprintf(finalArt, "http://anison.fm/resources/poster/200/%s.jpg", linktoArt); // anime poster
                        } else if(pCh == NULL && isCVGM)
                            sprintf(finalArt, "http://www.cvgm.net/static/media/screens%s", linktoArt); // site thumbs
                        else
                            sprintf(finalArt, "%sg", linktoArt); // tunein

                        //printf("give me info: %s", finalArt);
                        //artFailed = false;
                        if(artFailed) {
                            if(browser.selIndex->image)
                                sprintf(finalArt, "%s", browser.selIndex->image);
                            //else
                                //finalArt[0] = '\0';
                            artFailed = false;
                        }

                        // Only update art if the url is different.
                        char * ach;
                        ach = strstr (finalArt, dupeArt);
                        //if(artFirst || (ach == NULL && !artFailed)) //not quite there
                        if(ach == NULL || artFirst)
                            update_art = true;
                        if(yggNoUpdate)
                            update_art = false;
                        sprintf(dupeArt, "%s", finalArt);
                        artFirst = false;

                        //audiobarNowPlaying[0]->setText(finalArt);
                        //audiobarNowPlaying[1]->setText(dupeArt);

                        // Stress test
                        //update_art = true; // always download art
                        //++artCounter;
                        // Report: #2620 runs, no problem so far (~4 hours)
                    }

        if(thumbBuffer && thumbLoad)
        {
            thumbLoad = false;

            SuspendGui();
            //Only enable this if fades are off
            if(!cover_fade || !screensaverThreadHalt) {
                thumbImg->setVisible(false);
                thumbImg->setImage(NULL);
            }
            ResumeGui();

            if(thumb)
            {
                if(cover_fade != 0 && screensaverThreadHalt) {
                    thumbImg->setEffect(EFFECT::FADE, -cover_fade);
                    // If the images load fast enough, the fade is useless
                    do {
                        usleep(50);
                        //for some reason EFFECT::FADE is not reset when exiting ssaver
                        if(!thumbImg->isVisible())
                            break;
                    } while (thumbImg->getEffect() == EFFECT::FADE);
                }

                delete thumb;
                thumb = NULL;
            }

            if(thumbIndex || embedded_pic || banner_pic)
            {
                BROWSERENTRY *loadIndex = thumbIndex;
                int read = 0;
                //if(!bannerSSactive && loadIndex->image && strncmp(loadIndex->image, "http:", 5) == 0) {
                if(!bannerSSactive && loadIndex->image && IsHttpUrl(browser.selIndex->file)) {
                    //read = http_request(loadIndex->image, NULL, thumbBuffer, 200*1024, SILENT);
                    //read = http_request("https://cdn-albums.tunein.com/gn/B3XTN3P0BRg.jpg", NULL, thumbBuffer, 200*1024, SILENT);

                    //if((isTunein || isYggdrasil || isAnisonFM || isCVGM) && !artFailed) {
                    if(isTunein || isYggdrasil || isAnisonFM || isCVGM) {
                        read = http_request(finalArt, NULL, thumbBuffer, 880*1024, SILENT);
                        // If art downloading fails fallback to xml image.
                        if(read < 1) {
                            read = loadIndex->image[0] == 'h' ? http_request(loadIndex->image, NULL, thumbBuffer, 880*1024, SILENT)
                            //load from sd or usb
                            : LoadFile(thumbBuffer, 880*1024, loadIndex->image, SILENT);
                        }
                    } else
                        read = loadIndex->image[0] == 'h' ? http_request(loadIndex->image, NULL, thumbBuffer, 880*1024, SILENT)
                            //load from sd or usb
                            : LoadFile(thumbBuffer, 880*1024, loadIndex->image, SILENT);

                    // Reset flag
                    //artFailed = false;

                    LoadThumbsFileHTTP(loadIndex->xml);

                    if (WiiSettings.numThumb > 0) {
                        snprintf(year_txt, sizeof(year_txt), "%s", WiiSettings.yearNum);
                        snprintf(desc_txt, sizeof(desc_txt), "%s", WiiSettings.descTxt);

                        WiiSettings.numThumb = 0;
                        if(WiiSettings.descTxt && WiiSettings.yearNum) {
                        // PLX XMLs would leak otherwise
                            mem2_free(WiiSettings.descTxt, MEM2_DESC);
                            mem2_free(WiiSettings.yearNum, MEM2_DESC);
                        }
                    }
                    secure_type = false;
                } else if(!bannerSSactive && loadIndex->image && strncmp(loadIndex->image, "smb", 3) == 0) // SMB crashes
                    read = 0;
                else if(!bannerSSactive) {
                    StripExt(loadIndex->image);
                    StripExt(loadIndex->xml);
                    sprintf(art_disp, loadIndex->image); // Copy regular path
                    char *slash = strrchr(loadIndex->image, '/');
                    if(slash) snprintf(loadIndex->image, 256, "%s", slash+1);
                    char *slash_2 = strrchr(loadIndex->xml, '/');
                    if(slash_2) snprintf(loadIndex->xml, 256, "%s", slash_2+1);
                    snprintf(art_disp_2, sizeof(art_disp_2), "%s", loadIndex->xml); // For LoadThumbsFile to always load xml

                    snprintf(locate_paths, sizeof(locate_paths), "%s%s.xml", WiiSettings.artworkFolder, art_disp_2);
                //  usleep(6000);
                    LoadThumbsFile(locate_paths);
                /*  LoadThumbsFile(locate_paths);
                    LoadThumbsFile(locate_paths);
                    LoadThumbsFile(locate_paths);
                    LoadThumbsFile(locate_paths); */
                    //memset(locate_paths,0,strlen(locate_paths));
                    //printf("THUMBS: %s", locate_paths);
                    if (WiiSettings.numThumb > 0) {
                        int rand_jpg = rand_r(&get_inf) % (WiiSettings.numThumb + 1 - 1) + 1;
                        if(forceArtVal > 0)
                            rand_jpg = forceArtVal > WiiSettings.numThumb ? 1 : forceArtVal;

                        /* art_disp_2 has the og title(without the _xx appended)
                         * so it's the best way to maintain the actual_path fresh. */
                        snprintf(actual_path, sizeof(actual_path), "%s%s_%02d.jpg", WiiSettings.artworkFolder, art_disp_2, rand_jpg);
                        snprintf(year_txt, sizeof(year_txt), "%s", WiiSettings.yearNum);
                        snprintf(desc_txt, sizeof(desc_txt), "%s", WiiSettings.descTxt);
                        mem2_free(WiiSettings.descTxt, MEM2_DESC);
                        mem2_free(WiiSettings.yearNum, MEM2_DESC);

                    //  ++get_num;
                //      printf("THUMBS: %s", actual_path);
                        WiiSettings.numThumb = 0;
                        same_dir = false;
                        secure_type = false;
                    } else {
                        // Try to look for regular art.
                        snprintf(actual_path, sizeof(actual_path), "%s%s.jpg", WiiSettings.artworkFolder, loadIndex->image);
                        struct stat st;
                        if(stat(actual_path, &st) == 0) {
                            same_dir = false;
                            secure_type = true;
                        } else
                            same_dir = true;
                    }
                    if (same_dir) {
                        snprintf(actual_path, sizeof(actual_path), "%s.jpg", art_disp);
                        same_dir = false;
                        secure_type = true;
                    }
                    mem2_free(loadIndex->image, MEM2_BROWSER);
                    loadIndex->image = mem2_strdup(actual_path, MEM2_BROWSER);
                    read = LoadFile(thumbBuffer, 880*1024, actual_path, SILENT);
                    //memset(art_disp,0,strlen(art_disp));
                    //memset(art_disp_2,0,strlen(art_disp_2));
                    //memset(actual_path,0,strlen(actual_path));
                //  printf("THUMBS: %s", loadIndex->year);


                }
                //banner pic
                    if(banner_pic == 1) {
                        //http banners
                        if(WiiSettings.onlineBanners) {
                            int BNRread = 0;
                            BNRread = http_request(onlineBNR, NULL, dlBNR, 4, SILENT);
                            if(BNRonce) {
                                BNRonce = false;
                                if(BNRread) {
                                    uint16_t value = (dlBNR[0] << 8) | dlBNR[1];
                                    WiiSettings.bannerLimit = value;

                                    // remove the file from the link
                                    char* loc_dot;
                                    loc_dot = strrchr(onlineBNR, 0x2F); // /
                                    if (loc_dot != NULL)
                                        *loc_dot = 0;
                                }
                            }
                        }
                        //testing every banner
                //      if(cnt_tes > WiiSettings.bannerLimit) {
                //          cnt_tes = 0;
                //          shuffleOnce = true;
                //      }
                        if(shuffleOnce) {
                            ShuffleBanners();
                            shuffleOnce = false;
                        }
                        if(!WiiSettings.onlineBanners) {
                        #if 0
                            sprintf(banner_path,"%s%04d.jpg", WiiSettings.bannerFolder, numarray[cnt_tes]);
                            read = LoadFile(thumbBuffer, 880*1024, banner_path, SILENT);
                        #else
                            // Do it regardless of name
                            DIR *dir;
                            struct dirent *entry;
                            dir = opendir(WiiSettings.bannerFolder);
                            if (dir!=NULL) {
                                u32 index = 0;

                                while ((entry = readdir(dir)))
                                {
                                    size_t length = strlen(entry->d_name);
                                    int i = 0;
                                    while(entry->d_name[i] != 0)
                                    {
                                        if(entry->d_name[i] == 0x2F) { // assume dir
                                            length = 0;
                                            break;
                                        }
                                        ++i;
                                    }
                                    if(length < 4)
                                        continue;

                                    if (numarray[cnt_tes]==index++)
                                        break;
                                }

                                sprintf(banner_path,"%s%s", WiiSettings.bannerFolder, entry->d_name);
                                closedir(dir);
                                read = LoadFile(thumbBuffer, 880*1024, banner_path, SILENT);

                                if(cnt_tes > (WiiSettings.bannerLimit-2)) {
                                    cnt_tes = 0;
                                    shuffleOnce = true;
                                }
                            }
                        #endif
                        } else {
                            sprintf(banner_path,"%s/%04d.jpg", onlineBNR, numarray[cnt_tes]);
                            read = http_request(banner_path, NULL, thumbBuffer, 880*1024, SILENT);
                        }
                        cnt_tes++;
                        //read = LoadFile(thumbBuffer, 880*1024, "sd1:/apps/wiimc/Toradora!_03.jpg", SILENT);
                        //banner_pic = 0;

                        // avoid embedded pictures from showing up.
                        if(embedded_pic) {
                            embedded_pic = 0;
                            if(pos_pic) mem2_free(pos_pic, MEM2_OTHER);
                        }
                    }

                //if(read > 0 && loadIndex == thumbIndex) // file loaded and index has not changed
                if((read > 0 && loadIndex == thumbIndex) || (pos_pic && embedded_pic) || (read > 0 && banner_pic)) // file loaded and index has not changed
                {
                    if(!embedded_pic)
                        thumb = new GuiImageData((u8 *)thumbBuffer, read, GX_TF_RGB565);
                    else {
                        thumb = new GuiImageData((u8 *)pos_pic, 1.5*1024*1024, GX_TF_RGB565);
                        if(pos_pic) mem2_free(pos_pic, MEM2_OTHER);
                    }
                    embedded_pic = 0;
                    banner_pic = 0;

                    if(thumb->getImage())
                    {
                        //Store current height for screensaver
                        thumbHeight = thumb->getHeight();
                        SuspendGui();
                        thumbImg->setImage(thumb);
                        if (thumbImg->getWidth() == 256)
                            thumbImg->setScale(256, screenheight-100);
                        else
                            thumbImg->setScale(188, screenheight-100);

                        //Fade in effect makes scrolling through art not flashy
                        if(cover_fade != 0 && screensaverThreadHalt)
                            thumbImg->setEffect(EFFECT::FADE, cover_fade);

                        //For ss set to full
                        if((!screensaverThreadHalt && WiiSettings.screensaverArt >= ART_FULL) ||
                            (!screensaverThreadHalt && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0)) {
                            thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                            thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                            thumbImg->setScale(448, screenheight-32);
                        }

                        //Video tab screensaver = banners
                        if(!screensaverThreadHalt && menuCurrent == MENU_BROWSE_VIDEOS && WiiSettings.bannerLimit != 0) {
                            thumbImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
                            thumbImg->setPosition(((thumbImg->getWidth()*thumbImg->getScaleX())-screenwidth)/2, (448-screenheight)/2);
                            thumbImg->setScale(978, 550);

                            //fade-in effect
                            for(int j = 255; j >= 0; j -= 15)
                            {
                                //Avoid issue with scaling in 4:3 mode
                                if(CONF_GetAspectRatio() != CONF_ASPECT_16_9) {
                                    for(int j = 255; j >= 0; j -= 15)
                                    {
                                        mainWindow->draw();
                                        Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, j},1);
                                        Menu_Render();
                                    }
                                    break;
                                }
                                GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
                                GX_SetColorUpdate(GX_TRUE);
                                GX_DrawDone();
                                if (flip_pending) {
                                    VIDEO_SetNextFramebuffer(xfb[whichfb]);
                                    VIDEO_Flush();
                                    whichfb ^= 1;
                                    flip_pending = false;
                                    VIDEO_WaitVSync();
                                }

                                int half_ht = vmode->efbHeight; // >> 2 causes trouble, but let's not do height.
                                int half_wh = vmode->fbWidth / 2;
                                bool pad_wh = (half_wh / 8) % 2;
                                int corr_wh = half_wh + (8 * pad_wh);
                                int y = 0;
                                for (int x = 0; x < 2; x++)
                                {
                                    int hor_offset = (half_wh - (8 * pad_wh)) * x;

                                    GX_SetScissor(hor_offset, half_ht * y, corr_wh + ((8 * pad_wh) * x), half_ht);
                                    GX_SetScissorBoxOffset(hor_offset, half_ht * y);
                                    GX_SetDispCopySrc(0, 0, corr_wh, half_ht);

                                    mainWindow->draw();
                                    Menu_DrawRectangle(0,0,screenwidth,screenheight,(GXColor){0, 0, 0, j},1);

                                    u32 xfb_offset = (((vmode->fbWidth * VI_DISPLAY_PIX_SZ) * (vmode->xfbHeight / 2)) * y) + ((half_wh * VI_DISPLAY_PIX_SZ) * x);
                                    GX_CopyDisp((void *)((u32)xfb[whichfb] + xfb_offset), GX_TRUE);
                                }
                            }
                        }

                        // Should work but because of the 768px difference I increase it depending on size.
                        //thumbImg->setScaleX(thumbImg->getWidth() == 256 ? (float)192/thumbImg->getWidth() : (float)138/thumbImg->getWidth());

                        //printf("get that width: %.4f", thumbImg->getScaleX());
                        thumbHeight *= thumbImg->getScaleY();
                        //banner ss, I think this was to avoid a glitch
                        //but it makes the banner ss black screen unless cover art is loaded.
                    //  if(!screensaverThreadHalt && menuCurrent == MENU_BROWSE_VIDEOS)
                    //      ;
                    //  else
                        thumbImg->setVisible(true);

                        if(WiiSettings.descTxt != NULL && !secure_type)  // NOTE: Is this necessary?
                            fileInfo->setText(WiiSettings.descTxt);
                        if(WiiSettings.yearNum != NULL && !secure_type)
                            fileYear->setText(WiiSettings.yearNum);

                        ResumeGui();
                    }
                    else
                    {
                        delete thumb;
                        thumb = NULL;
                    }
                }
            }
        }
        usleep(THREAD_SLEEP);
    }
    if(thumb) delete thumb;
    if(thumbBuffer) mem2_free(thumbBuffer, MEM2_OTHER);
    if(upArt) mem2_free(upArt, MEM2_DESC);
    if(dlBNR) mem2_free(dlBNR, MEM2_DESC);
    if(upArt_hard) mem2_free(upArt_hard, MEM2_DESC);
    //if(pos_pic) mem2_free(pos_pic, MEM2_OTHER);
    return NULL;
}

static int LoadNewFile()
{
    if(!ChangeInterface(loadedFile, NOTSILENT))
        return 0;

    isLoadingFile = true;

    ResetVideos();
    wiiWantPicture(menuCurrent == MENU_BROWSE_VIDEOS);
    LoadMPlayerFile();
    artFirst = true; // For radio stream

    audiobarNowPlaying[1]->setText(NULL);
    audiobarNowPlaying[2]->setText(NULL);
    audiobarNowPlaying[3]->setText(NULL);

    //dynamic themes, this is too much
/*  if(isDynamic) {
        sprintf(curTheme, "%s", "dynamic");
        ChangeTheme();
    } */

    // wait until MPlayer is ready to take control (or return control)
    while(!guiShutdown && controlledbygui != 1)
        usleep(THREAD_SLEEP);

    if(guiShutdown)
    {
        browserMusic.selIndex = NULL;
        PopulateVideoPlaylist();

        isLoadingFile = false;
        return 1; // playing a video
    }

    // failed or we are playing audio
    ResumeDeviceThread();

    if(!wiiAudioFileLoaded())
    {
        browserMusic.selIndex = NULL;

        if(wii_error == 1)
            ErrorPrompt("Resolution exceeds maximum allowed (1024x720)!");
        else if(wii_error == 2)
            ErrorPrompt(wii_error_text);
        else if(lavc_missing_video_feature[0])
        {
            char msg[200];
            snprintf(msg, sizeof(msg), "Unsupported: %s",
                lavc_missing_video_feature);
            ErrorPrompt(msg);
        }
        else
            ErrorPrompt("Error loading file!");

        isLoadingFile = false;
        return 0;
    }

    // we are playing audio

    // clear any play icons
    BROWSERENTRY *i = browser.first;
    while(i)
    {
        if(i->icon == ICON_PLAY)
        {
            if(menuCurrent == MENU_BROWSE_ONLINEMEDIA)
                i->icon = ICON_NONE;
            else if(MusicPlaylistFind(i))
                i->icon = ICON_FILE_CHECKED;
            else
                i->icon = ICON_FILE;
        }
        i = i->next;
    }

    FindFile(); // try to find this file
    findLoadedFile = 2; // trigger browser to update

    wiiSetVolume(WiiSettings.volume);

    if(wiiIsPaused())
        wiiPause(); // unpause playback

    // update the audio bar
    if(wiiGetTimeLength() > 0)
    {
        audiobarProgressBtn->setVisible(true);
        audiobarProgressBtn->setState(STATE::DEFAULT);
        audiobarProgressMidImg->setVisible(true);
    }
    else if(wiiIsLive())
    {
        ShowAudioProgressLive();
    }
    else // this is a stream - hide progress bar
    {
        audiobarProgressBtn->setVisible(false);
        audiobarProgressBtn->setState(STATE::DISABLED);
        audiobarProgressLeftImg->setVisible(false);
        audiobarProgressMidImg->setVisible(false);
        audiobarProgressLineImg->setVisible(false);
        audiobarProgressRightImg->setVisible(false);
    }
    isLoadingFile = false;
    return 2; // playing audio
}

static void HideAudioVolumeLevelBar();

static GuiFileBrowser *fileBrowser = NULL;

void UpdateBrowser()
{
    if(!fileBrowser)
        return;

    fileBrowser->triggerUpdate();
}

/****************************************************************************
 * BrowseYouTube
 *
 * Runs the YouTube screen over the browser, and plays what was picked.
 * Returns LoadNewFile's result, or 0 when nothing was picked.
 ***************************************************************************/
static int BrowseYouTube()
{
    char url[128], title[256];

    SuspendGui();
    fileBrowser->setVisible(false);
    ResumeGui();

    bool picked = YouTubeScreen(url, sizeof(url), title, sizeof(title));

    SuspendGui();
    fileBrowser->setVisible(true);
    fileBrowser->resetState();
    mainWindow->changeFocus(fileBrowser);
    ResumeGui();

    if(!picked)
        return 0;

    strcpy(loadedFile, url);
    snprintf(loadedFileDisplay, 128, "%s", title);
    browserMusic.selIndex = MusicPlaylistFindIndex(loadedFile);

    if(!mainWindow->find(disabled))
        mainWindow->append(disabled);
    mainWindow->setState(STATE::DISABLED);

    ShowAction("Loading...");
    int res = LoadNewFile();
    CancelAction();

    if(res != 1)
    {
        YouTubeScreenReopen(); // nothing is playing to come back from
        mainWindow->remove(disabled);
        mainWindow->setState(STATE::DEFAULT);
    }
    return res;
}

static void MenuBrowse(int menu)
{
    ShutoffRumble();
    ResetFiles();

    switch(menu)
    {
        case MENU_BROWSE_VIDEOS:
            strcpy(browser.dir, WiiSettings.videosFolder);
            break;
        case MENU_BROWSE_MUSIC:
            strcpy(browser.dir, WiiSettings.musicFolder);
            break;
        case MENU_BROWSE_ONLINEMEDIA:
            strcpy(browser.dir, WiiSettings.onlinemediaFolder);
            break;
        default:
            return;
    }

    browser.menu = menu;

    GuiTrigger trigPlus;
    trigPlus.setButtonOnlyTrigger(-1, WPAD_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_PLUS, PAD_BUTTON_Y, CTR_BUTTON_Y);

    GuiTrigger trigMinus;
    trigMinus.setButtonOnlyTrigger(-1, WPAD_BUTTON_MINUS | WPAD_CLASSIC_BUTTON_MINUS, PAD_BUTTON_X, CTR_BUTTON_X);

    GuiButton upOneLevelBtn(0,0);
    upOneLevelBtn.setTrigger(trigB);
    upOneLevelBtn.setSelectable(false);

    if(isDynamic) {
        sprintf(curTheme, "%s", "dynamic");
        ChangeTheme();
    }

    int play = -1;
    int pagesize = 11;
    char origname[1024]; // store original filename when performing searches

    if(menu == MENU_BROWSE_MUSIC || (menu == MENU_BROWSE_ONLINEMEDIA && wiiAudioOnly()))
        pagesize = 8;

    if(menu == MENU_BROWSE_ONLINEMEDIA || (WiiSettings.artwork && (menu == MENU_BROWSE_VIDEOS || menu == MENU_BROWSE_MUSIC)))
    {
        fileBrowser = new GuiFileBrowser(screenwidth-200, pagesize);
        fileBrowser->setRightCutoff();
        LWP_CreateThread (&thumbthread, ThumbThread, NULL, NULL, 0, 60);
    }
    else
    {
        fileBrowser = new GuiFileBrowser(screenwidth, pagesize);
    }

    fileBrowser->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    fileBrowser->setPosition(0, 90);

    GuiButton playlistAddBtn(0, 0);
    playlistAddBtn.setTrigger(&trigPlus);
    playlistAddBtn.setSelectable(false);

    GuiButton playlistResetBtn(0, 0);
    playlistResetBtn.setTrigger(&trigMinus);
    playlistResetBtn.setSelectable(false);

    BROWSERENTRY *currentIndex = NULL;

    if(menu == MENU_BROWSE_ONLINEMEDIA)
    {
        if(!browserOnlineMedia.first)
        {
            // check if file exists
            struct stat buf;
            char filepath[1024];
            sprintf(filepath, "%s/onlinemedia.xml", appPath);

            if(stat(filepath, &buf) == 0)
                ErrorPrompt("Online media file is invalid.");
            else if(onlinePLS[0] == 0)
                ErrorPrompt("Online media file not found.");

            sprintf(filepath, "%s", onlinePLS);
            strcpy(browser.dir, filepath);
            hide_onlinemediafolder = true;

        //  if(menuPrevious == MENU_BROWSE_ONLINEMEDIA)
        //      menuPrevious = MENU_BROWSE_VIDEOS;
        //  UndoChangeMenu();
        //  goto done;
        }

        thumbImg = new GuiImage;
        thumbImg->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
        thumbImg->setVisible(false);
        thumbImg->setPosition(-34, 91);
        mainWindow->append(thumbImg);

        // PLX desc/year
        fileYear = new GuiText(NULL, 16, (PixelColor){200, 200, 200, 255});
        fileYear->setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
        fileYear->setPosition(-26, -107);

        fileInfo = new GuiText(NULL, 14, (PixelColor){255, 255, 255, 255});
        fileInfo->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
        fileInfo->setPosition(CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? 608 : 396, -92);
        fileInfo->setWrap(true, 230);
        mainWindow->append(fileInfo);
        mainWindow->append(fileYear);
    } else if ((menu == MENU_BROWSE_VIDEOS || menu == MENU_BROWSE_MUSIC) && WiiSettings.artwork) {
        thumbImg = new GuiImage;
        thumbImg->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
        thumbImg->setVisible(false);
        thumbImg->setPosition(-34, 91);
        mainWindow->append(thumbImg);

        fileYear = new GuiText(NULL, 16, (PixelColor){200, 200, 200, 255});
        fileYear->setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    //  fileYear->setVisible(false);
        fileYear->setPosition(-26, -107);
        // description
        fileInfo = new GuiText(NULL, 14, (PixelColor){255, 255, 255, 255});
        fileInfo->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    //  fileInfo->setVisible(false);
        fileInfo->setPosition(CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? 608 : 396, -92);
        fileInfo->setWrap(true, 230);
        mainWindow->append(fileInfo);
        mainWindow->append(fileYear);
    }

    ResumeGui();

    // populate initial directory listing

    // check if USB drive is not yet mounted - delay if not
    static bool firstLoad = true;
    if(firstLoad && strncmp(browser.dir, "usb", 3) == 0 && !ChangeInterface(browser.dir, false))
    {
        firstLoad = false; // only do this on initial application load

        // wait to see if USB mounts soon
        int progsleep = 400000;

        while(progsleep > 0 && !guiShutdown)
        {
            if(ChangeInterface(browser.dir, false))
                break;
            usleep(THREAD_SLEEP);
            progsleep -= THREAD_SLEEP;
        }

        // still not mounted - wait an additional 8 seconds
        if(!ChangeInterface(browser.dir, false))
        {
            mainWindow->append(disabled);
            mainWindow->setState(STATE::DISABLED);
            ShowAction("Loading...");
            u64 start = gettime();
            usleep(THREAD_SLEEP);

            while(diff_sec(start, gettime()) < 8 && !guiShutdown)
            {
                if(ChangeInterface(browser.dir, false))
                    break;
                usleep(THREAD_SLEEP);
            }
        }
    }

    if(IsHttpUrl(browser.dir))
    {
        mainWindow->append(disabled);
        mainWindow->setState(STATE::DISABLED);
        ShowAction("Loading...");
    }

    BrowserChangeFolder(false);

    if(mainWindow->find(disabled))
    {
        CancelAction();
        mainWindow->remove(disabled);
        mainWindow->setState(STATE::DEFAULT);
    }

    if(findLoadedFile == 2)
    {
        findLoadedFile = 0;
        fileBrowser->triggerUpdate();
    }

    SuspendGui();
    mainWindow->append(fileBrowser);
    mainWindow->append(&upOneLevelBtn);
    ResumeGui();

    if(menu == MENU_BROWSE_MUSIC || menu == MENU_BROWSE_ONLINEMEDIA)
    {
        SuspendGui();
        audiobar->setState(STATE::DEFAULT);
        HideAudioVolumeLevelBar();

        if(menu == MENU_BROWSE_MUSIC) // add playlist functionality
        {
            audiobarPlaylistBtn->setVisible(true);
            audiobarModeBtn->setVisible(true);
            audiobarBackwardBtn->setVisible(true);
            audiobarForwardBtn->setVisible(true);
            audiobarPlaylistBtn->setState(STATE::DEFAULT);
            audiobarModeBtn->setState(STATE::DEFAULT);
            audiobarBackwardBtn->setState(STATE::DEFAULT);
            audiobarForwardBtn->setState(STATE::DEFAULT);
            mainWindow->append(&playlistAddBtn);
            mainWindow->append(&playlistResetBtn);
            UpdateAudiobarModeBtn();
            mainWindow->append(audiobar);
        }
        else // hide playlist functionality for online media area
        {
            audiobarPlaylistBtn->setVisible(false);
            audiobarModeBtn->setVisible(false);
            audiobarBackwardBtn->setVisible(false);
            audiobarForwardBtn->setVisible(false);
            audiobarPlaylistBtn->setState(STATE::DISABLED);
            audiobarModeBtn->setState(STATE::DISABLED);
            audiobarBackwardBtn->setState(STATE::DISABLED);
            audiobarForwardBtn->setState(STATE::DISABLED);

            if(wiiAudioOnly())
                mainWindow->append(audiobar);
        }

        if(wiiGetTimeLength() == 0 && wiiIsLive())
        {
            ShowAudioProgressLive();
        }
        else if(wiiGetTimeLength() == 0)
        {
            audiobarProgressBtn->setVisible(false);
            audiobarProgressBtn->setState(STATE::DISABLED);
            audiobarProgressLeftImg->setVisible(false);
            audiobarProgressMidImg->setVisible(false);
        }
        ResumeGui();
    }

    // back from a video picked on the YouTube screen: show the screen again
    bool reopenYouTube = menu == MENU_BROWSE_ONLINEMEDIA && YouTubeScreenReopen();

    while(menuCurrent == menu && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        if(reopenYouTube)
        {
            reopenYouTube = false;
            if(BrowseYouTube() == 1)
                goto done;
            continue;
        }

        if(findLoadedFile == 2)
        {
            findLoadedFile = 0;
            fileBrowser->triggerUpdate();
        }

        // devices were inserted or removed - update the filebrowser!
        if(devicesChanged)
        {
            devicesChanged = false;

            if(!ChangeInterface(browser.dir, SILENT))
            {
                fileBrowser->setState(STATE::DISABLED);

                if(!BrowserChangeFolder(false))
                    goto done;

                fileBrowser->resetState();
            }
        }

        // up one level
        if(upOneLevelBtn.getState() == STATE::CLICKED)
        {
            upOneLevelBtn.resetState();

            // at the top there's no folder to load, so no wait to show
            if(browser.dir[0] != 0 && browser.selIndex && browser.selIndex->file && IsHttpUrl(browser.selIndex->file))
            {
                mainWindow->append(disabled);
                mainWindow->setState(STATE::DISABLED);
                ShowAction("Loading...");
            }
            if(browser.dir[0] != 0)
            {
                fileBrowser->setState(STATE::DISABLED);
                browser.selIndex = browser.first;
                if(!BrowserChangeFolder())
                {
                    CancelAction();
                    mainWindow->remove(disabled);
                    mainWindow->setState(STATE::DEFAULT);
                    goto done;
                }
            }
            fileBrowser->resetState();
            CancelAction();
            mainWindow->remove(disabled);
            mainWindow->setState(STATE::DEFAULT);
        }

        // update file browser based on arrow buttons
        // request guiShutdown if A button pressed on a file
        for(int i=0; i<pagesize; i++)
        {
            if(fileBrowser->fileList[i]->getState() == STATE::CLICKED)
            {
                fileBrowser->fileList[i]->resetState();

                // check corresponding browser entry
                if(!browser.selIndex || !browser.selIndex->file || browser.selIndex->type == TYPE_FOLDER)
                {
                    fileBrowser->setState(STATE::DISABLED);

                    if(!BrowserChangeFolder())
                        goto done;

                    fileBrowser->resetState();
                    continue;
                }

                if(browser.selIndex->type == TYPE_YOUTUBE)
                {
                    if(BrowseYouTube() == 1)
                        goto done;
                    continue;
                }

                if(browser.selIndex->type == TYPE_SEARCH)
                {
                    char query[100] = {0};
                    char escquery[100*3+1];
                    OnScreenKeyboard(query, 100);

                    if(query[0] == 0)
                        continue;

                    strcpy(origname, browser.selIndex->file); // save original URL
                    url_escape_string(escquery, query); // escape the string for use in a URL

                    //check original url for first asterisk, wildcard
                    bool wild = false;
                    char *dCh = strstr(browser.selIndex->file, "*");
                    if(dCh != NULL)
                        wild = true; // append query replacing asterisk
                    if(wild) {
                        char* loc_ast;
                        loc_ast = strrchr(browser.selIndex->file,'*');
                        if (loc_ast != NULL)
                        *loc_ast = 0;
                    }

                    // append query to search URL
                    char tmp[1024];
                    if(wild)
                        snprintf(tmp, 1024, "%s%s%s", browser.selIndex->file, escquery, dCh+1);
                    else
                        snprintf(tmp, 1024, "%s%s", browser.selIndex->file, escquery);
                    mem2_free(browser.selIndex->file, MEM2_BROWSER);
                    browser.selIndex->file = mem2_strdup(tmp, MEM2_BROWSER);
                }

                // this is a file
                char ext[7];
                GetExt(browser.selIndex->file, ext);
                int numItems = 0;

                /*if(strncmp(browser.selIndex->file, "http://www.youtube.", 19) == 0)
                {
                    if(!mainWindow->find(disabled))
                        mainWindow->append(disabled);
                    mainWindow->setState(STATE::DISABLED);
                    ShowAction("Loading...");

                    char url[MAXPATHLEN + 1];

                    if(LoadYouTubeFile(browser.selIndex->file, url))
                    {
                        snprintf(loadedFileDisplay, 128, "%s", browser.selIndex->display);
                        strcpy(loadedFile, url);
                        int res = LoadNewFile();
                        strcpy(loadedFile, browser.selIndex->file);
                        CancelAction();

                        if(res == 1) // loaded a video file
                            goto done;
                    }
                    CancelAction();
                    mainWindow->remove(disabled);
                    mainWindow->setState(STATE::DEFAULT);
                    ErrorPrompt("Error loading YouTube file!");
                    continue;
                }*/

                // identified as a playlist, or file is an unrecognized audio or video extension or allowed protocol
                // parse as a playlist
                if(!IsAllowedExt(ext) &&
                    (browser.selIndex->type == TYPE_PLAYLIST ||
                    IsPlaylistExt(ext) ||
                    !IsAllowedProtocol(browser.selIndex->file) ||
                    (IsHttpUrl(browser.selIndex->file) && !IsInternetStream(browser.selIndex->file)))
                    )
                {
                    if(IsHttpUrl(browser.selIndex->file))
                    {
                        mainWindow->append(disabled);
                        mainWindow->setState(STATE::DISABLED);
                        ShowAction("Loading...");
                    }

                    fileBrowser->setState(STATE::DISABLED);
                    numItems = BrowserChangeFolder();

                    if(numItems > 1)
                    {
                        char ext2[7];
                        GetExt(browser.first->next->file, ext2);
                        // let's load this one file
                        if(numItems == 2 && IsPlaylistExt(ext) && !IsPlaylistExt(ext2))
                        {
                            sprintf(loadedFile, browser.first->next->file);
                            GetDisplay(browser.first->next, loadedFileDisplay, 128);
                            // go up one level
                            browser.selIndex = 0;
                            BrowserChangeFolder();
                            fileBrowser->resetState();
                        }
                        else
                        {
                            CancelAction();
                            mainWindow->remove(disabled);
                            mainWindow->setState(STATE::DEFAULT);
                            fileBrowser->resetState();
                            continue;
                        }
                    }
                    else if(browser.selIndex->type != TYPE_FILE)
                    {
                        CancelAction();
                        mainWindow->remove(disabled);
                        mainWindow->setState(STATE::DEFAULT);

                        if(browser.selIndex->type == TYPE_SEARCH)
                        {
                            strcpy(browser.selIndex->file, origname); // restore original URL
                            InfoPrompt("No Results Found", "Your search did not match any media files.");
                        }
                        fileBrowser->resetState();
                        continue;
                    }
                }

                if(numItems == 0)
                {
                    if(menuCurrent == MENU_BROWSE_VIDEOS)
                    {
                        char aux[1024];
                        GetFullPath(browser.selIndex, aux);
                        if(wiiIsPlaying() && strcmp(loadedFile, aux) == 0)
                        {
                            ResumeMPlayerFile();
                            // wait until MPlayer is ready to take control (or return control)
                            while(!guiShutdown && controlledbygui != 1)
                                usleep(THREAD_SLEEP);

                            goto done;
                        }
                    }

                    GetFullPath(browser.selIndex, loadedFile);
                    GetDisplay(browser.selIndex, loadedFileDisplay, 128);
                }

                browserMusic.selIndex = MusicPlaylistFindIndex(loadedFile);

                if(!mainWindow->find(disabled))
                    mainWindow->append(disabled);
                mainWindow->setState(STATE::DISABLED);

                ShowAction("Loading...");
                int res = LoadNewFile();
                CancelAction();

                if(res == 1) // loaded a video file
                    goto done;

                mainWindow->remove(disabled);
                mainWindow->setState(STATE::DEFAULT);

                if(res == 2) // loaded an audio-only file
                {
                    selectLoadedFile = true;
                    FindFile();

                    // re-adjust for audio bar, if necessary
                    if(pagesize != 8)
                    {
                        pagesize = 8;
                        SuspendGui();
                        fileBrowser->changeSize(pagesize);
                        mainWindow->append(audiobar);

                // Trigger a refresh to avoid audiobar clipping some files.
                //ChangeMenuNoHistory(MENU_BROWSE_ONLINEMEDIA);
                //selectLoadedFile = true;
                //FindFile();
                //UpdateBrowser();

                        ResumeGui();
                        break;
                    }
                }
            }

            if((menu == MENU_BROWSE_ONLINEMEDIA && update_art) || (menu == MENU_BROWSE_ONLINEMEDIA && browser.selIndex != currentIndex)
                || ((WiiSettings.artwork && (menu == MENU_BROWSE_VIDEOS || menu == MENU_BROWSE_MUSIC)) && browser.selIndex != currentIndex))
            {
                currentIndex = browser.selIndex;
                thumbIndex = NULL;
                // Tunein dynamic art
                if(!update_art) {
                    isTunein = false;
                    isYggdrasil = false;
                    isAnisonFM = false;
                    isCVGM = false;
                    artTimer = 0;
                    transactionid[0] = 0;
                }

                if(WiiSettings.descTxt != NULL) {
                //  WiiSettings.descTxt = NULL; //crashes
                    fileInfo->setText(NULL);
                    WiiSettings.descTxt[0] = 0;
                }
                if(WiiSettings.yearNum != NULL) {
                //  WiiSettings.yearNum = NULL;
                    fileYear->setText(NULL);
                    WiiSettings.yearNum[0] = 0;
                }

            //  ShowAreaInfo(MEM2_DESC);
                //ClearMem2Area(MEM2_DESC);

                if(currentIndex && currentIndex->image)
                {
                    char ext[7];
                    GetExt(currentIndex->image, ext);
                    if(IsImageExt(ext)) thumbIndex = browser.selIndex;
                }
                thumbLoad = true;
                update_art = false;
            }
        }
        //timer for banner ss


        if(playlistAddBtn.getState() == STATE::CLICKED)
        {
            playlistAddBtn.resetState();
            BROWSERENTRY *addIndex = browser.selIndex;

            if(addIndex && addIndex != browser.first)
            {
                if(addIndex->icon == ICON_FILE_CHECKED ||
                    addIndex->icon == ICON_FOLDER_CHECKED)
                {
                    MusicPlaylistDequeue(addIndex);
                }
                else
                {
                    ShowAction("Adding files to playlist...");
                    MusicPlaylistEnqueue(addIndex);
                    CancelAction();
                }
                fileBrowser->triggerUpdate();
            }
        }

        if(playlistResetBtn.getState() == STATE::CLICKED)
        {
            playlistResetBtn.resetState();

            ResetMusic();

            if ((browser.dir[0] != 0)
                && (strcmp(browser.first->display, "Exit Playlist") == 0))
            {
                fileBrowser->setState(STATE::DISABLED);
                browser.selIndex = browser.first;
                if(!BrowserChangeFolder())
                {
                    CancelAction();
                    mainWindow->remove(disabled);
                    mainWindow->setState(STATE::DEFAULT);
                    goto done;
                }
            }
            fileBrowser->resetState();
            CancelAction();
            mainWindow->remove(disabled);
            mainWindow->setState(STATE::DEFAULT);
        }

        if(!mainWindow->find(audiobar))
            continue; // updating audio bar elements is not required

        if(audiobarPauseBtn->getState() == STATE::CLICKED)
        {
            audiobarPauseBtn->resetState();

            if(wiiAudioOnly())
            {
                wiiPause();
            }
            else if(browserMusic.numEntries > 0)
            {
                // start playlist
                if(!mainWindow->find(disabled))
                    mainWindow->append(disabled);
                mainWindow->setState(STATE::DISABLED);
                ShowAction("Loading...");

                FindNextFile(false);
                LoadNewFile();

                CancelAction();
                mainWindow->remove(disabled);
                mainWindow->setState(STATE::DEFAULT);
            }
        }

        if(!wiiIsPlaying() || wiiIsPaused() || !wiiAudioOnly())
        {
            if(play != 1)
            {
                audiobarPauseImg->setImage(actionbarPlay);
                audiobarPauseTip->setText("Play");
                play = 1;
            }
        }
        else
        {
            if(play != 0)
            {
                audiobarPauseImg->setImage(actionbarPause);
                audiobarPauseTip->setText("Pause");
                play = 0;
            }
        }

        if(wiiAudioOnly() || (browserMusic.numEntries > 0 && menu == MENU_BROWSE_MUSIC))
        {
            if(audiobarPauseBtn->getAlpha() == 128 || audiobarPauseBtn->getState() == STATE::DISABLED)
            {
                audiobarPauseBtn->setState(STATE::DEFAULT);
                audiobarPauseBtn->setAlpha(255);
            }
        }
        else
        {
            if(audiobarPauseBtn->getAlpha() == 255 || audiobarPauseBtn->getState() != STATE::DISABLED)
            {
                audiobarPauseBtn->setState(STATE::DISABLED);
                audiobarPauseBtn->setAlpha(128);
            }
        }

        if(wiiAudioOnly())
        {
            if(wiiGetTimeLength() > 0)
            {
                if(audiobarProgressBtn->getAlpha() == 128)
                {
                    audiobarProgressBtn->setState(STATE::DEFAULT);
                    audiobarProgressBtn->setAlpha(255);
                }
            }
            else if(wiiIsLive())
            {
                if(audiobarProgressBtn->getState() != STATE::DISABLED ||
                    !audiobarProgressRightImg->isVisible())
                    ShowAudioProgressLive();
            }
            else
            {
                if(audiobarProgressBtn->getState() != STATE::DISABLED)
                {
                    audiobarProgressBtn->setState(STATE::DISABLED);
                    audiobarProgressBtn->setAlpha(128);
                    audiobarProgressLeftImg->setVisible(false);
                    audiobarProgressMidImg->setTile(0);
                    audiobarProgressLineImg->setVisible(false);
                    audiobarProgressRightImg->setVisible(false);
                }
            }
        }
        else
        {
            if(audiobarProgressBtn->getAlpha() == 255 || audiobarProgressBtn->getState() != STATE::DISABLED)
            {
                audiobarProgressBtn->setState(STATE::DISABLED);
                audiobarProgressBtn->setAlpha(128);
                audiobarProgressLeftImg->setVisible(false);
                audiobarProgressMidImg->setTile(0);
                audiobarProgressLineImg->setVisible(false);
                audiobarProgressRightImg->setVisible(false);
            }
        }

        if(menu == MENU_BROWSE_ONLINEMEDIA)
            continue;

        if(audiobarPlaylistBtn->getState() == STATE::CLICKED)
        {
            audiobarPlaylistBtn->resetState();
            SuspendParseThread();
            MusicPlaylistLoad();
            FindFile();
            fileBrowser->triggerUpdate();
        }

        if(audiobarBackwardBtn->getState() == STATE::CLICKED)
        {
            audiobarBackwardBtn->resetState();
            wiiSeekPos(0);
        }

        if(audiobarForwardBtn->getState() == STATE::CLICKED)
        {
            audiobarForwardBtn->resetState();

            if(browserMusic.numEntries > 0)
            {
                if(wiiAudioOnly())
                {
                    StopMPlayerFile(); // end this song
                    while(controlledbygui == 2) // wait for song to end
                        usleep(THREAD_SLEEP);
                    FindNextFile(true); // find next song
                }
                else
                {
                    // start playlist
                    if(!mainWindow->find(disabled))
                        mainWindow->append(disabled);
                    mainWindow->setState(STATE::DISABLED);
                    ShowAction("Loading...");

                    FindNextFile(false);
                    LoadNewFile();

                    CancelAction();
                    mainWindow->remove(disabled);
                    mainWindow->setState(STATE::DEFAULT);
                }
            }
        }

        if(audiobarModeBtn->getState() == STATE::CLICKED)
        {
            audiobarModeBtn->resetState();
            WiiSettings.playOrder++;
            if(WiiSettings.playOrder > PLAY_THROUGH)
                WiiSettings.playOrder = PLAY_SINGLE;

            UpdateAudiobarModeBtn();
        }

        if(browserMusic.numEntries > 0)
        {
            if(browserMusic.numEntries == 1)
            {
                if(audiobarForwardBtn->getAlpha() == 255 || audiobarForwardBtn->getState() != STATE::DISABLED)
                {
                    audiobarForwardBtn->setState(STATE::DISABLED);
                    audiobarForwardBtn->setAlpha(128);
                }
            }
            else if(audiobarForwardBtn->getAlpha() == 128)
            {
                audiobarForwardBtn->setState(STATE::DEFAULT);
                audiobarForwardBtn->setAlpha(255);
            }
        }
        else
        {
            if(audiobarForwardBtn->getAlpha() == 255 || audiobarForwardBtn->getState() != STATE::DISABLED)
            {
                audiobarForwardBtn->setState(STATE::DISABLED);
                audiobarForwardBtn->setAlpha(128);
            }
        }

        if(wiiAudioOnly())
        {
            audiobarNowPlayingBtn->setState(STATE::DEFAULT);

            if(wiiGetTimeLength() > 0)
            {
                if(audiobarBackwardBtn->getAlpha() == 128)
                {
                    audiobarBackwardBtn->setState(STATE::DEFAULT);
                    audiobarBackwardBtn->setAlpha(255);
                }
            }
            else
            {
                if(audiobarBackwardBtn->getState() != STATE::DISABLED)
                {
                    audiobarBackwardBtn->setState(STATE::DISABLED);
                    audiobarBackwardBtn->setAlpha(128);
                }
            }
        }
        else
        {
            if(audiobarBackwardBtn->getState() != STATE::DISABLED)
            {
                audiobarBackwardBtn->setState(STATE::DISABLED);
                audiobarBackwardBtn->setAlpha(128);
            }

            if(audiobarNowPlayingBtn->isVisible())
                audiobarNowPlayingBtn->setVisible(false);
        }
    }
done:
    SuspendParseThread(); // halt parsing
    SuspendGui();
    if(menu == MENU_BROWSE_ONLINEMEDIA || (WiiSettings.artwork && (menu == MENU_BROWSE_VIDEOS || menu == MENU_BROWSE_MUSIC)))
    {
        thumbThreadHalt = 1;
        LWP_JoinThread(thumbthread, NULL);
        thumbthread = LWP_THREAD_NULL;
        mainWindow->remove(thumbImg);
        delete thumbImg;
        thumbImg = NULL;
        // Prevent year/desc to remain stuck in some cases
        mainWindow->remove(fileYear);
        mainWindow->remove(fileInfo);
    }
    mainWindow->remove(fileBrowser);
    mainWindow->remove(&upOneLevelBtn);
    delete fileBrowser;
    fileBrowser = NULL;

    if(menu == MENU_BROWSE_MUSIC || menu == MENU_BROWSE_ONLINEMEDIA)
        mainWindow->remove(audiobar);

    if(menu == MENU_BROWSE_MUSIC) // remove playlist functionality
    {
        mainWindow->remove(&playlistAddBtn);
        mainWindow->remove(&playlistResetBtn);
    }

    if(guiShutdown)
        SaveFolder();
}

static void MenuDVD()
{
    // A disc that was played is not loaded again when its video stops. The
    // tab then waits with a Play button, and the other tabs stay in reach.
    static bool played = false;

    ResumeGui();

    if(played)
    {
        played = false;

        GuiText playBtnTxt("Play", 18, (PixelColor){255, 255, 255, 255});
        playBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
        playBtnTxt.setPosition(-6, 10);
        GuiImage playBtnImg(btnBottom);
        GuiImage playBtnImgOver(btnBottomOver);
        if(screenwidth > 640) {
            playBtnImg.setScaleX(1.112f);
            playBtnImgOver.setScaleX(1.112f);
        }
        GuiImage playBtnArrow(arrowRightSmall);
        playBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
        playBtnArrow.setPosition(playBtnTxt.getTextWidth()/2 + 6, 11);
        GuiButton playBtn(screenwidth, btnBottom->getHeight());
        playBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
        playBtn.setPosition(0, 0);
        playBtn.setLabel(&playBtnTxt);
        playBtn.setImage(&playBtnImg);
        playBtn.setImageOver(&playBtnImgOver);
        playBtn.setIcon(&playBtnArrow);
        playBtn.setTrigger(trigA);

        // in a window of its own, so that Up from the button reaches the tabs
        GuiWindow w(screenwidth, screenheight);
        w.append(&playBtn);

        SuspendGui();
        mainWindow->append(&w);
        mainWindow->changeFocus(&w);
        ResumeGui();

        while(menuCurrent == MENU_DVD && !guiShutdown && playBtn.getState() != STATE::CLICKED)
        {
            usleep(THREAD_SLEEP);

            // without the pointer, A is on the only button there is
            if(!GuiPointerOn(&userInput[0]) && !TabHighlighted() && playBtn.getState() == STATE::DEFAULT)
                playBtn.setState(STATE::SELECTED);
        }

        bool play = playBtn.getState() == STATE::CLICKED;

        SuspendGui();
        mainWindow->remove(&w);

        if(!play)
            return;

        ResumeGui();
    }

    int device = -1;

    if(USBStorage_IsDVD())
    {
        if (ChangeInterface(WIIMC_DEVICE_DVD, -1, SILENT))
            device = WIIMC_DEVICE_DVD;
        else
            device = WIIMC_DEVICE_USB;
    }
    else if (ChangeInterface(WIIMC_DEVICE_DVD, -1, NOTSILENT))
    {
        device = WIIMC_DEVICE_DVD;
    }

    if (device == -1)
    {
        if(menuPrevious == MENU_DVD)
            menuPrevious = MENU_BROWSE_VIDEOS;
        UndoChangeMenu(); // go back to last menu
        return;
    }

    if(WiiSettings.dvdMenu == 0)
        sprintf(loadedFile, "dvdnav://");
    else
        sprintf(loadedFile, "dvd://"); // e.g. 2|start-end, not working.

    if (device == WIIMC_DEVICE_DVD)
        sprintf(loadedDevice, "/dev/di");
    else
        sprintf(loadedDevice, "/dev/usb");

    sprintf(loadedFileDisplay, "DVD");
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    ShowAction("Loading...");
    ResetVideos();
    LoadMPlayerFile();

    // wait until MPlayer is ready to take or return control
    while(!guiShutdown && controlledbygui != 1)
        usleep(THREAD_SLEEP);

    CancelAction();
    SuspendGui();

    if(!guiShutdown) // load failed
    {
        if(menuPrevious == MENU_DVD)
            menuPrevious = MENU_BROWSE_VIDEOS;
        UndoChangeMenu(); // go back to last menu
        mainWindow->remove(disabled);
        mainWindow->setState(STATE::DEFAULT);
        ErrorPrompt("Unrecognized DVD format!");
    }
    else
        played = true;
}

static void MenuSettingsGlobal()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;
    char nulo[1] = {'\0'};

    sprintf(options.name[i++], "Language");
    sprintf(options.name[i++], "Volume");
    sprintf(options.name[i++], "File Extensions");
    sprintf(options.name[i++], "Exit Action");
    sprintf(options.name[i++], "Wii Remote Rumble");
    sprintf(options.name[i++], "Sleep Timer");
    sprintf(options.name[i++], "Screensaver Delay");
    sprintf(options.name[i++], "Inactivity Shutdown");
    sprintf(options.name[i++], "Browser Folders");
    sprintf(options.name[i++], "Starting Area");
    sprintf(options.name[i++], "Artwork Viewer");
    sprintf(options.name[i++], "Art Folder");
    sprintf(options.name[i++], "Screensaver Banners");
    sprintf(options.name[i++], "Banner Folder");
    sprintf(options.name[i++], "JPEG Resample");
    sprintf(options.name[i++], "Night Filter");
    sprintf(options.name[i++], "Screen Burn-in Reduction");

    if(hide240p)
        sprintf(options.name[i++], nulo);
    else
        sprintf(options.name[i++], "Double Strike");

    if(VIDEO_HaveComponentCable() && !hide576p)
        sprintf(options.name[i++], "Force 576p");
    else
        sprintf(options.name[i++], nulo);
    sprintf(options.name[i++], "Enhanced Resolution");
    sprintf(options.name[i++], "Theme");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - Global", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    int ssDelay[] = { 120, 300, 600, 900, 1800, 3600 };
    int ssNum = sizeof(ssDelay) / sizeof(int);
    int ssDelayNum = 1;

    for(i=0; i < ssNum; i++)
        if(WiiSettings.screensaverDelay == ssDelay[i])
            ssDelayNum = i;

    while(menuCurrent == MENU_SETTINGS_GLOBAL && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                WiiSettings.language = (WiiSettings.language + 1) % LANG_LENGTH;
                break;
            case 1:
                WiiSettings.volume += 10;
                if(WiiSettings.volume > 100)
                    WiiSettings.volume = 0;
                wiiSetVolume(WiiSettings.volume);
                break;
            case 2:
                WiiSettings.hideExtensions ^= 1;
                break;
            case 3:
                WiiSettings.exitAction++;
                if(WiiSettings.exitAction > EXIT_LOADER)
                    WiiSettings.exitAction = 0;
                break;
            case 4:
                WiiSettings.rumble ^= 1;
                break;
            case 5:
                ResetSleepTimer();
                WiiSettings.sleepTimer += 30;
                if(WiiSettings.sleepTimer > 180)
                    WiiSettings.sleepTimer = 0;
                break;
            case 6:
                ssDelayNum++;
                if(ssDelayNum == ssNum) ssDelayNum = 0;
                WiiSettings.screensaverDelay = ssDelay[ssDelayNum];
                break;
            case 7:
                WiiSettings.inactivityShutdown++;
                if(WiiSettings.inactivityShutdown > 8)
                    WiiSettings.inactivityShutdown = 0;
                break;
            case 8:
                WiiSettings.lockFolders ^= 1;
                break;
            case 9:
                WiiSettings.startArea++;
                if(WiiSettings.startArea > MENU_BROWSE_ONLINEMEDIA)
                    WiiSettings.startArea = MENU_BROWSE_VIDEOS;
                if(WiiSettings.startArea == MENU_DVD && WiiSettings.dvdDisabled)
                    WiiSettings.startArea++;
                break;
            case 10:
                WiiSettings.artwork ^= 1;
                break;
            case 11:
                OnScreenKeyboard(WiiSettings.artworkFolder, MAXPATHLEN);
                CleanupPath(WiiSettings.artworkFolder);
                break;
            case 12:
            //  char limit[8];
            //  sprintf(limit, "%04d", WiiSettings.bannerLimit);
                if(WiiSettings.bannerLimit != 0)
                    WiiSettings.bannerLimit = 0;
                else
                    WiiSettings.bannerLimit = 1;

                // count all files so one doesn't need to recall the amount each time
            #if 0
                if(WiiSettings.bannerLimit > 0 && WiiSettings.bannerFolder != NULL) {
                    u32 parseVal = ParseJPEG();

                    if(parseVal > 0)
                        sprintf(limit, "%04d", parseVal);
                }
            #endif
            #if 0
                if(OnScreenKeypad(limit, 4, true))
                {
                    if(limit[0] == 0)
                    {
                        WiiSettings.bannerLimit = 0;
                    }
                    else
                    {
                        int bannerValue = atoi(limit);
                        WiiSettings.bannerLimit = bannerValue;
                    }
                }
            #endif
                break;
            case 13:
                OnScreenKeyboard(WiiSettings.bannerFolder, MAXPATHLEN);
                CleanupPath(WiiSettings.bannerFolder);
                break;
            case 14:
                WiiSettings.jpegQuality ^= 1;
                break;
            case 15:
                WiiSettings.night ^= 1;
                if (WiiSettings.night == 1) {
                    WiiSettings.videoDf = 0;
                    nightfade_cb();
                } else
                    nofade_cb();
                RenderBackgroundAgain();
                break;
            case 16:
                WiiSettings.screenDim ^= 1;
                break;
            case 17:
                if(WiiSettings.force576p == 1) {
                    Set576pOff();
                    WiiSettings.force576p = 0;
                }
                WiiSettings.doubleStrike ^= 1;
                if(WiiSettings.doubleStrike == 1) {
                    SetDoubleStrike();
                    WiiSettings.videoDf = 0; // Not necessary but if enabled when 240p gets turned off it will do nothing so reset it
                } else {
                    SetDoubleStrikeOff();
                    WiiSettings.videoDf = 0;
                }
                if(WiiSettings.viWidth == 1)
                        SetVIscale();
                    else
                        SetVIscaleback();
                break;
            case 18:
                if(WiiSettings.doubleStrike == 1) {
                    SetDoubleStrikeOff();
                    WiiSettings.doubleStrike = 0;
                    WiiSettings.videoDf = 0;
                }
                WiiSettings.force576p ^= 1;
                if(WiiSettings.force576p == 1) {
                    Set576p();
                } else {
                    Set576pOff();
                }
                if(WiiSettings.viWidth == 1)
                        SetVIscale();
                    else
                        SetVIscaleback();
                break;
            case 19:
                //WiiSettings.tiledRender ^= 1;
                WiiSettings.tiledRender++;
                if (WiiSettings.tiledRender > 2)
                    WiiSettings.tiledRender = 0;
                if (WiiSettings.tiledRender == 1)
                    wiiSetTiledVar();
                else if (WiiSettings.tiledRender == 2)
                    wiiSetTiledAuto();
                else if (!WiiSettings.tiledRender)
                    wiiSetTiledOFF();
                break;
            case 20:
                WiiSettings.theme++;
                if(WiiSettings.theme > ThemeCount()) // the one past the last is Random
                    WiiSettings.theme = 0;
                ApplyThemeSetting();
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;

            switch(WiiSettings.language)
            {
                case LANG_JAPANESE:             sprintf(options.value[0], "Japanese"); break;
                case LANG_ENGLISH:              sprintf(options.value[0], "English"); break;
                case LANG_GERMAN:               sprintf(options.value[0], "Deutsch"); break;
                case LANG_FRENCH:               sprintf(options.value[0], "Français"); break;
                case LANG_SPANISH:              sprintf(options.value[0], "Español"); break;
                case LANG_ITALIAN:              sprintf(options.value[0], "Italiano"); break;
                case LANG_DUTCH:                sprintf(options.value[0], "Nederlands"); break;
                case LANG_SIMP_CHINESE:         sprintf(options.value[0], "Chinese (Simplified)"); break;
                case LANG_TRAD_CHINESE:         sprintf(options.value[0], "Chinese (Traditional)"); break;
                case LANG_KOREAN:               sprintf(options.value[0], "Korean"); break;
            }

            sprintf (options.value[1], "%d%%", WiiSettings.volume);
            sprintf(options.value[2], "%s", WiiSettings.hideExtensions ? "Hide" : "Show");

            switch(WiiSettings.exitAction)
            {
                case EXIT_AUTO:     sprintf(options.value[3], "Auto"); break;
                case EXIT_WIIMENU:  sprintf(options.value[3], "Return to Wii Menu"); break;
                case EXIT_POWEROFF: sprintf(options.value[3], "Power Off Wii"); break;
                case EXIT_LOADER:   sprintf(options.value[3], "Return to Loader"); break;
            }

            sprintf(options.value[4], "%s", WiiSettings.rumble ? "On" : "Off");

            if(WiiSettings.sleepTimer > 0)
                sprintf(options.value[5], "%d %s", WiiSettings.sleepTimer, gettext("min"));
            else
                sprintf(options.value[5], "Off");

            sprintf(options.value[6], "%d %s", (int)(WiiSettings.screensaverDelay/60), gettext("min"));

            if(WiiSettings.inactivityShutdown > 0)
                sprintf(options.value[7], "%d %s", WiiSettings.inactivityShutdown, gettext("hours"));
            else
                sprintf(options.value[7], "Off");

            sprintf(options.value[8], "%s", WiiSettings.lockFolders ? "Static" : "Use Last Browsed");

            switch(WiiSettings.startArea)
            {
                case MENU_BROWSE_VIDEOS:        sprintf(options.value[9], "Videos"); break;
                case MENU_BROWSE_MUSIC:         sprintf(options.value[9], "Music"); break;
                case MENU_DVD:                  sprintf(options.value[9], "DVD"); break;
                case MENU_BROWSE_ONLINEMEDIA:   sprintf(options.value[9], "Online Media"); break;
            }

            sprintf(options.value[10], "%s", WiiSettings.artwork ? "On" : "Off");
            snprintf(options.value[11], 60, "%s", WiiSettings.artworkFolder);
            sprintf(options.value[12], "%s, #%04d", WiiSettings.bannerLimit > 0 ?
                                                    "On" : "Off", WiiSettings.bannerLimit);
            snprintf(options.value[13], 60, "%s", WiiSettings.bannerFolder);
            sprintf(options.value[14], "%s", WiiSettings.jpegQuality ? "On" : "Off");
            sprintf(options.value[15], "%s", WiiSettings.night ? "On" : "Off");
            sprintf(options.value[16], "%s", WiiSettings.screenDim ? "On" : "Off");
            sprintf(options.value[17], "%s", WiiSettings.doubleStrike ? "On" : "Off");
            sprintf(options.value[18], "%s", WiiSettings.force576p ? "On" : "Off");
            //sprintf(options.value[16], "%s", WiiSettings.tiledRender ? "On" : "Off");
            switch(WiiSettings.tiledRender)
            {
                case 0:
                    sprintf (options.value[19], "Off"); break;
                case 1:
                    sprintf (options.value[19], "On"); break;
                case 2:
                    sprintf (options.value[19], "Auto"); break;
            }
            if(WiiSettings.theme < ThemeCount())
            {
                sprintf(options.value[20], "%s", gettext(ThemeName(WiiSettings.theme)));
                options.value[20][0] = toupper((unsigned char)options.value[20][0]);
            }
            else
                sprintf(options.value[20], "%s", gettext("Random"));

            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    ChangeLanguage();
    SuspendGui();
    SetSleepTimer();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

static void ScreenZoomWindowUpdate(void *ptr, float h, float v)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        if (h!=0.0)
            WiiSettings.videoZoomHor = ((int)((WiiSettings.videoZoomHor+h)/fabs(h)+0.5))*fabs(h);
        if (v!=0.0)
            WiiSettings.videoZoomVert = ((int)((WiiSettings.videoZoomVert+v)/fabs(v)+0.5))*fabs(v);

        char zoom[10];
        sprintf(zoom, "%.2f%%", WiiSettings.videoZoomHor*100);
        settingText->setText(zoom);
        sprintf(zoom, "%.2f%%", WiiSettings.videoZoomVert*100);
        settingText2->setText(zoom);
        b->resetState();

    }
}

static void ScreenZoomWindowLeftClick(void *ptr) { ScreenZoomWindowUpdate(ptr, -0.01, 0); }
static void ScreenZoomWindowRightClick(void *ptr) { ScreenZoomWindowUpdate(ptr, +0.01, 0); }
static void ScreenZoomWindowUpClick(void *ptr) { ScreenZoomWindowUpdate(ptr, 0, +0.01); }
static void ScreenZoomWindowDownClick(void *ptr) { ScreenZoomWindowUpdate(ptr, 0, -0.01); }

static void ScreenZoomWindow()
{
    GuiWindow *w = new GuiWindow(200,200);
    w->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

    // The other arrows are the up arrow, mirrored and turned. A plain arrow
    // is the highlighted one, dimmed
    GuiImageData arrowLeft(arrow_up_png);
    arrowLeft.setTurn(3, true);
    GuiImage arrowLeftImg(&arrowLeft);
    arrowLeftImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowLeftOverImg(&arrowLeft);
    GuiButton arrowLeftBtn(arrowLeft.getWidth(), arrowLeft.getHeight());
    arrowLeftBtn.setImage(&arrowLeftImg);
    arrowLeftBtn.setImageOver(&arrowLeftOverImg);
    arrowLeftBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    arrowLeftBtn.setPosition(46, 0);
    arrowLeftBtn.setTrigger(0, trigA);
    arrowLeftBtn.setTrigger(1, trigLeft);
    arrowLeftBtn.setSelectable(false);
    arrowLeftBtn.setUpdateCallback(ScreenZoomWindowLeftClick);

    GuiImageData arrowRight(arrow_up_png);
    arrowRight.setTurn(1);
    GuiImage arrowRightImg(&arrowRight);
    arrowRightImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowRightOverImg(&arrowRight);
    GuiButton arrowRightBtn(arrowRight.getWidth(), arrowRight.getHeight());
    arrowRightBtn.setImage(&arrowRightImg);
    arrowRightBtn.setImageOver(&arrowRightOverImg);
    arrowRightBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    arrowRightBtn.setPosition(136, 0);
    arrowRightBtn.setTrigger(0, trigA);
    arrowRightBtn.setTrigger(1, trigRight);
    arrowRightBtn.setSelectable(false);
    arrowRightBtn.setUpdateCallback(ScreenZoomWindowRightClick);

    GuiImageData arrowUp(arrow_up_png);
    GuiImage arrowUpImg(&arrowUp);
    arrowUpImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowUpOverImg(&arrowUp);
    GuiButton arrowUpBtn(arrowUp.getWidth(), arrowUp.getHeight());
    arrowUpBtn.setImage(&arrowUpImg);
    arrowUpBtn.setImageOver(&arrowUpOverImg);
    arrowUpBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    arrowUpBtn.setPosition(-76, -27);
    arrowUpBtn.setTrigger(0, trigA);
    arrowUpBtn.setTrigger(1, trigUp);
    arrowUpBtn.setSelectable(false);
    arrowUpBtn.setUpdateCallback(ScreenZoomWindowUpClick);

    GuiImageData arrowDown(arrow_up_png);
    arrowDown.setTurn(2, true);
    GuiImage arrowDownImg(&arrowDown);
    arrowDownImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowDownOverImg(&arrowDown);
    GuiButton arrowDownBtn(arrowDown.getWidth(), arrowDown.getHeight());
    arrowDownBtn.setImage(&arrowDownImg);
    arrowDownBtn.setImageOver(&arrowDownOverImg);
    arrowDownBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    arrowDownBtn.setPosition(-76, 27);
    arrowDownBtn.setTrigger(0, trigA);
    arrowDownBtn.setTrigger(1, trigDown);
    arrowDownBtn.setSelectable(false);
    arrowDownBtn.setUpdateCallback(ScreenZoomWindowDownClick);

    GuiImageData screenPosition(screen_position_png);
    GuiImage screenPositionImg(&screenPosition);
    screenPositionImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    screenPositionImg.setPosition(0, 0);

    settingText = new GuiText(NULL, 20, (PixelColor){255, 255, 255, 255});
    settingText2 = new GuiText(NULL, 20, (PixelColor){255, 255, 255, 255});
    char zoom[10];
    sprintf(zoom, "%.2f%%", WiiSettings.videoZoomHor*100);
    settingText->setText(zoom);
    settingText->setPosition(90, 0);
    sprintf(zoom, "%.2f%%", WiiSettings.videoZoomVert*100);
    settingText2->setText(zoom);
    settingText2->setPosition(-76, 0);

    float currentZoomHor = WiiSettings.videoZoomHor;
    float currentZoomVert = WiiSettings.videoZoomVert;

    w->append(&arrowLeftBtn);
    w->append(&arrowRightBtn);
    w->append(&arrowUpBtn);
    w->append(&arrowDownBtn);
    w->append(&screenPositionImg);
    w->append(settingText);
    w->append(settingText2);

    if(!SettingWindow("Screen Zoom",w))
    {
        // undo changes
        WiiSettings.videoZoomHor = currentZoomHor;
        WiiSettings.videoZoomVert = currentZoomVert;
    }

    delete(w);
    delete(settingText);
    delete(settingText2);
}

static void ScreenPositionWindowUpdate(void *ptr, int x, int y)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        WiiSettings.videoXshift += x;
        WiiSettings.videoYshift += y;

        char shift[24];
        sprintf(shift, "%i, %i", WiiSettings.videoXshift, WiiSettings.videoYshift);
        settingText->setText(shift);
        b->resetState();
    }
}

static void ScreenPositionWindowLeftClick(void *ptr) { ScreenPositionWindowUpdate(ptr, -1, 0); }
static void ScreenPositionWindowRightClick(void *ptr) { ScreenPositionWindowUpdate(ptr, +1, 0); }
static void ScreenPositionWindowUpClick(void *ptr) { ScreenPositionWindowUpdate(ptr, 0, -1); }
static void ScreenPositionWindowDownClick(void *ptr) { ScreenPositionWindowUpdate(ptr, 0, +1); }

static void ScreenPositionWindow()
{
    GuiWindow *w = new GuiWindow(120,120);
    w->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    w->setPosition(0, 0);

    GuiImageData arrowLeft(arrow_up_png);
    arrowLeft.setTurn(3, true);
    GuiImage arrowLeftImg(&arrowLeft);
    arrowLeftImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowLeftOverImg(&arrowLeft);
    GuiButton arrowLeftBtn(arrowLeft.getWidth(), arrowLeft.getHeight());
    arrowLeftBtn.setImage(&arrowLeftImg);
    arrowLeftBtn.setImageOver(&arrowLeftOverImg);
    arrowLeftBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    arrowLeftBtn.setTrigger(0, trigA);
    arrowLeftBtn.setTrigger(1, trigLeft);
    arrowLeftBtn.setSelectable(false);
    arrowLeftBtn.setUpdateCallback(ScreenPositionWindowLeftClick);

    GuiImageData arrowRight(arrow_up_png);
    arrowRight.setTurn(1);
    GuiImage arrowRightImg(&arrowRight);
    arrowRightImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowRightOverImg(&arrowRight);
    GuiButton arrowRightBtn(arrowRight.getWidth(), arrowRight.getHeight());
    arrowRightBtn.setImage(&arrowRightImg);
    arrowRightBtn.setImageOver(&arrowRightOverImg);
    arrowRightBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
    arrowRightBtn.setTrigger(0, trigA);
    arrowRightBtn.setTrigger(1, trigRight);
    arrowRightBtn.setSelectable(false);
    arrowRightBtn.setUpdateCallback(ScreenPositionWindowRightClick);

    GuiImageData arrowUp(arrow_up_png);
    GuiImage arrowUpImg(&arrowUp);
    arrowUpImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowUpOverImg(&arrowUp);
    GuiButton arrowUpBtn(arrowUp.getWidth(), arrowUp.getHeight());
    arrowUpBtn.setImage(&arrowUpImg);
    arrowUpBtn.setImageOver(&arrowUpOverImg);
    arrowUpBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    arrowUpBtn.setTrigger(0, trigA);
    arrowUpBtn.setTrigger(1, trigUp);
    arrowUpBtn.setSelectable(false);
    arrowUpBtn.setUpdateCallback(ScreenPositionWindowUpClick);

    GuiImageData arrowDown(arrow_up_png);
    arrowDown.setTurn(2, true);
    GuiImage arrowDownImg(&arrowDown);
    arrowDownImg.setAlpha(ARROW_PLAIN_ALPHA);
    GuiImage arrowDownOverImg(&arrowDown);
    GuiButton arrowDownBtn(arrowDown.getWidth(), arrowDown.getHeight());
    arrowDownBtn.setImage(&arrowDownImg);
    arrowDownBtn.setImageOver(&arrowDownOverImg);
    arrowDownBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    arrowDownBtn.setTrigger(0, trigA);
    arrowDownBtn.setTrigger(1, trigDown);
    arrowDownBtn.setSelectable(false);
    arrowDownBtn.setUpdateCallback(ScreenPositionWindowDownClick);

    GuiImageData screenPosition(screen_position_png);
    GuiImage screenPositionImg(&screenPosition);
    screenPositionImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

    settingText = new GuiText(NULL, 20, (PixelColor){0, 0, 0, 255});
    char shift[24];
    sprintf(shift, "%i, %i", WiiSettings.videoXshift, WiiSettings.videoYshift);
    settingText->setText(shift);

    int currentX = WiiSettings.videoXshift;
    int currentY = WiiSettings.videoYshift;

    w->append(&arrowLeftBtn);
    w->append(&arrowRightBtn);
    w->append(&arrowUpBtn);
    w->append(&arrowDownBtn);
    w->append(&screenPositionImg);
    w->append(settingText);

    if(!SettingWindow("Screen Position",w))
    {
        WiiSettings.videoXshift = currentX; // undo changes
        WiiSettings.videoYshift = currentY;
    }

    delete(w);
    delete(settingText);
}

static void LanguageWindow(char *lang)
{
    GuiWindow promptWindow(556,352);
    promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    GuiImageData dialogBox(dialogue_box_png);
    dialogBox.setStretch(556, 352, 32, 32);
    GuiImage dialogBoxImg(&dialogBox);
    dialogBoxImg.setAlpha(220);

    GuiText titleTxt(NULL, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);

    if(lang == WiiSettings.subtitleLanguage)
        titleTxt.setText("Subtitle Language");
    else
        titleTxt.setText("Audio Language");

    titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    titleTxt.setPosition(0,18);

    GuiText okBtnTxt("OK", 20, (PixelColor){255, 255, 255, 255});
    GuiImage okBtnImg(btnOutline);
    GuiImage okBtnImgOver(btnOutlineOver);
    GuiButton okBtn(btnOutline->getWidth(), btnOutline->getHeight());

    okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    okBtn.setPosition(20, -25);

    okBtn.setLabel(&okBtnTxt);
    okBtn.setImage(&okBtnImg);
    okBtn.setImageOver(&okBtnImgOver);
    okBtn.setTrigger(trigA);
    okBtn.setSelectable(false);
    okBtn.setEffectGrow();

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());
    cancelBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(-20, -25);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setSelectable(false);
    cancelBtn.setEffectGrow();

    int i;
    OptionList options;
    sprintf(options.name[0], "Default");

    for(i=1; i < LANGUAGE_SIZE; i++)
        sprintf(options.name[i], "%s (%s)", languages[i].language, languages[i].abbrev);

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiOptionBrowser optionBrowser(544, 6, &options);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    optionBrowser.setPosition(6, 70);
    optionBrowser.triggerUpdate();

    promptWindow.append(&dialogBoxImg);
    promptWindow.append(&titleTxt);
    promptWindow.append(&optionBrowser);
    promptWindow.append(&okBtn);
    promptWindow.append(&cancelBtn);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    mainWindow->append(&promptWindow);
    ResumeGui();

    int save = -1;

    while(save == -1)
    {
        usleep(THREAD_SLEEP);

        if(okBtn.getState() == STATE::CLICKED)
            save = 1;
        else if(cancelBtn.getState() == STATE::CLICKED)
            save = 0;
        else if(optionBrowser.getClickedOption() >= 0)
            save = 1;
    }

    if(save && optionBrowser.getSelectedOption() >= 0)
        strcpy(lang, languages[optionBrowser.getSelectedOption()].abbrev);

    SuspendGui();
    mainWindow->remove(&promptWindow);
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();
}

static void MenuSettingsVideos()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;
    char nulo[1] = {'\0'};

    sprintf(options.name[i++], "Screen Zoom");
    sprintf(options.name[i++], "Screen Position");
    sprintf(options.name[i++], "Frame Dropping");
    sprintf(options.name[i++], "Aspect Ratio");
    sprintf(options.name[i++], "Cache Fill");
    sprintf(options.name[i++], "Audio Language");
    sprintf(options.name[i++], "Audio Delay");
    sprintf(options.name[i++], "Auto-Resume");
    sprintf(options.name[i++], "Auto-Play Next Video");
    sprintf(options.name[i++], "Skip Backward");
    sprintf(options.name[i++], "Skip Forward");
    sprintf(options.name[i++], "Videos Folder");
    if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
        sprintf(options.name[i++], nulo);
    else
        sprintf(options.name[i++], "Force Fullscreen in 4:3");
    sprintf(options.name[i++], "Volume Normalizer");
    sprintf(options.name[i++], "Deflicker");
    sprintf(options.name[i++], "Set VI Width to 720");
    //sprintf(options.name[i++], "Delay Frame");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - Videos", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    int skip[] = { 5, 10, 15, 30, 60, 120, 300, 600, 1200 };
    int skipNum = sizeof(skip) / sizeof(int);
    int bwSkip = 0;
    int fwSkip = 2;

    for(i=0; i < skipNum; i++)
    {
        if(WiiSettings.skipBackward == skip[i])
            bwSkip = i;
        if(WiiSettings.skipForward == skip[i])
            fwSkip = i;
    }

    while(menuCurrent == MENU_SETTINGS_VIDEOS && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                ScreenZoomWindow();
                break;
            case 1:
                ScreenPositionWindow();
                break;
            case 2:
                WiiSettings.frameDropping++;
                if (WiiSettings.frameDropping > 2)
                    WiiSettings.frameDropping = 0;
                break;
            case 3:
                if(WiiSettings.aspectRatio > 2.34)
                    WiiSettings.aspectRatio = -2;
                else if(WiiSettings.aspectRatio > 1.84)
                    WiiSettings.aspectRatio = 2.35;
                else if(WiiSettings.aspectRatio > 1.77)
                    WiiSettings.aspectRatio = 1.85;
                else if(WiiSettings.aspectRatio > 1.32)
                    WiiSettings.aspectRatio = 1.7778;
                else if(WiiSettings.aspectRatio > -2.01)
                    WiiSettings.aspectRatio = 1.3333;
                else
                    WiiSettings.aspectRatio = -2;
                break;
            case 4:
                WiiSettings.cacheFill += 10;
                if (WiiSettings.cacheFill > 100)
                    WiiSettings.cacheFill = 10;
                break;
            case 5:
                LanguageWindow(WiiSettings.audioLanguage);
                break;
            case 6:
                char delay[8];
                sprintf(delay, "%.2f", WiiSettings.audioDelay);
                if(OnScreenKeypad(delay, 7, true))
                {
                    if(delay[0] == 0)
                        WiiSettings.audioDelay = 0;
                    else
                        WiiSettings.audioDelay = atof(delay);
                }
                break;
            case 7:
                WiiSettings.autoResume ^= 1;
                break;
            case 8:
                //WiiSettings.autoPlayNextVideo ^= 1;
                WiiSettings.autoPlayNextVideo++;
                if (WiiSettings.autoPlayNextVideo > AUTOPLAY_CONTINUOUS)
                    WiiSettings.autoPlayNextVideo = AUTOPLAY_OFF;
                break;
            case 9:
                bwSkip++;
                if(bwSkip == skipNum) bwSkip = 0;
                WiiSettings.skipBackward = skip[bwSkip];
                break;
            case 10:
                fwSkip++;
                if(fwSkip == skipNum) fwSkip = 0;
                WiiSettings.skipForward = skip[fwSkip];
                break;
            case 11:
                OnScreenKeyboard(WiiSettings.videosFolder, MAXPATHLEN);
                CleanupPath(WiiSettings.videosFolder);
                break;
            case 12:
                WiiSettings.videoFull ^= 1;
                wiiSetVidFull();
                break;
            case 13:
                WiiSettings.audioNorm += 1;
                if (WiiSettings.audioNorm > 2)
                    WiiSettings.audioNorm = 0;
                wiiSetVolNorm();
                /* Only clear filters if they are enabled. */
                if (WiiSettings.audioNorm == 0)
                    wiiSetVolNorm0();
                break;
            case 14:
                WiiSettings.videoDf ^= 1;
                if (WiiSettings.night == 1) { // turn off night filter
                    nofade_cb();
                    WiiSettings.night = 0;
                    WiiSettings.videoDf ^= 1;
                }
                if (WiiSettings.doubleStrike == 1) // No df in 240p mode
                    WiiSettings.videoDf = 0;
                UpdateCopyFilter();
                RenderBackgroundAgain();
                break;
            case 15:
                WiiSettings.viWidth ^= 1;
                if(WiiSettings.viWidth == 1)
                    SetVIscale();
                else
                    SetVIscaleback();
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;
            sprintf (options.value[0], "%.2f%%, %.2f%%", WiiSettings.videoZoomHor*100, WiiSettings.videoZoomVert*100);
            sprintf (options.value[1], "%d, %d", WiiSettings.videoXshift, WiiSettings.videoYshift);

            switch(WiiSettings.frameDropping)
            {
                case FRAMEDROPPING_AUTO:
                    sprintf (options.value[2], "Auto"); break;
                case FRAMEDROPPING_ALWAYS:
                    sprintf (options.value[2], "Always"); break;
                case FRAMEDROPPING_DISABLED:
                    sprintf (options.value[2], "Disabled"); break;
            }

            if(WiiSettings.aspectRatio > 2.34)
                sprintf (options.value[3], "2.35:1");
            else if(WiiSettings.aspectRatio > 1.84)
                sprintf (options.value[3], "1.85:1");
            else if(WiiSettings.aspectRatio > 1.77)
                sprintf (options.value[3], "16:9");
            else if(WiiSettings.aspectRatio > 1.32)
                sprintf (options.value[3], "4:3");
            else
                sprintf (options.value[3], "Auto");

            sprintf (options.value[4], "%d%%", WiiSettings.cacheFill);
            strcpy(options.value[5], languages[GetLangIndex(WiiSettings.audioLanguage)].language);
            sprintf (options.value[6], "%.1f %s", WiiSettings.audioDelay, gettext("sec"));
            sprintf (options.value[7], "%s", WiiSettings.autoResume ? "On" : "Off");
            //sprintf (options.value[8], "%s", WiiSettings.autoPlayNextVideo ? "On" : "Off");
            switch(WiiSettings.autoPlayNextVideo)
            {
                case AUTOPLAY_OFF:
                    sprintf (options.value[8], "Off"); break;
                case AUTOPLAY_ON:
                    sprintf (options.value[8], "Through"); break;
                case AUTOPLAY_SHUFFLE:
                    sprintf (options.value[8], "Shuffle"); break;
                case AUTOPLAY_LOOP:
                    sprintf (options.value[8], "Loop"); break;
                case AUTOPLAY_CONTINUOUS:
                    sprintf (options.value[8], "Continuous"); break;
            }

            sprintf (options.value[9], "%d %s", WiiSettings.skipBackward, gettext("sec"));
            sprintf (options.value[10], "%d %s", WiiSettings.skipForward, gettext("sec"));
            snprintf(options.value[11], 60, "%s", WiiSettings.videosFolder);
            sprintf (options.value[12], "%s", WiiSettings.videoFull ? "On" : "Off");
            sprintf (options.value[13], "%d%%", WiiSettings.audioNorm);
            sprintf (options.value[14], "%s", WiiSettings.videoDf ? "On" : "Off");
            sprintf (options.value[15], "%s", WiiSettings.viWidth ? "On" : "Off");
            //sprintf (options.value[17], "%d", WiiSettings.videoDelay);

            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

static void MenuSettingsMusic()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;

    sprintf(options.name[i++], "Play Order");
    sprintf(options.name[i++], "Screensaver Art");
    sprintf(options.name[i++], "Internal Loops");
    sprintf(options.name[i++], "Music Folder");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - Music", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_MUSIC && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                WiiSettings.playOrder++;
                if(WiiSettings.playOrder > PLAY_THROUGH)
                    WiiSettings.playOrder = 0;
                break;
            case 1:
                WiiSettings.screensaverArt++;
                if(WiiSettings.screensaverArt > ART_FULL_ALT)
                    WiiSettings.screensaverArt = 0;
                break;
            case 2:
                char limit[8];
                sprintf(limit, "%04d", WiiSettings.nativeLoops);
                if(OnScreenKeypad(limit, 4, true))
                {
                    if(limit[0] == 0)
                    {
                        WiiSettings.nativeLoops = 0;
                    }
                    else
                    {
                        int bannerValue = atoi(limit);
                        WiiSettings.nativeLoops = bannerValue;
                    }
                }
                break;
            case 3:
                OnScreenKeyboard(WiiSettings.musicFolder, MAXPATHLEN);
                CleanupPath(WiiSettings.musicFolder);
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;

            switch(WiiSettings.playOrder)
            {
                case PLAY_SINGLE:       sprintf(options.value[0], "Single"); break;
                case PLAY_CONTINUOUS:   sprintf(options.value[0], "Continuous"); break;
                case PLAY_SHUFFLE:      sprintf(options.value[0], "Shuffle"); break;
                case PLAY_LOOP:         sprintf(options.value[0], "Loop"); break;
                case PLAY_THROUGH:      sprintf(options.value[0], "Through"); break;
            }
            switch(WiiSettings.screensaverArt)
            {
                case ART_NONE:      sprintf(options.value[1], "Off"); break;
                case ART_TOP:       sprintf(options.value[1], "Top"); break;
                case ART_SIDE:      sprintf(options.value[1], "Side"); break;
                case ART_FULL:      sprintf(options.value[1], "Full"); break;
                case ART_FULL_ALT:  sprintf(options.value[1], "Full Alt"); break;
            }
            sprintf(options.value[2], "%04d", WiiSettings.nativeLoops);
            snprintf(options.value[3], 60, "%s", WiiSettings.musicFolder);

            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

static void MenuSettingsDVD()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    char nulo[1] = {'\0'};
    OptionList options;

    sprintf(options.name[i++], "DVD Menu");
    sprintf(options.name[i++], "DVD Support");
    if(CONF_GetProgressiveScan() && VIDEO_HaveComponentCable())
        sprintf(options.name[i++], "Interlacing");
    else
        sprintf(options.name[i++], nulo);

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - DVD", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_DVD && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                //WiiSettings.dvdMenu ^= 1;
            /*  ++WiiSettings.dvdMenu;
                if(WiiSettings.dvdMenu > 12)
                    WiiSettings.dvdMenu = 0;
                */
                char title[4];
                sprintf(title, "%02d", WiiSettings.dvdMenu);
                if(OnScreenKeypad(title, 2, true))
                {
                    if(title[0] == 0)
                    {
                        WiiSettings.dvdMenu = 0;
                    }
                    else
                    {
                        int dvdValue = atoi(title);
                        WiiSettings.dvdMenu = dvdValue;
                    }
                }
                break;
            case 1:
                WiiSettings.dvdDisabled ^= 1;
                break;
        /*  case 2:
                ++WiiSettings.dvdSyncType;
                if(WiiSettings.dvdSyncType > 2)
                    WiiSettings.dvdSyncType = 0;
                break;*/
            case 2:
                ++WiiSettings.interlaceHandle;
                if(WiiSettings.interlaceHandle > 2)
                    WiiSettings.interlaceHandle = 0;
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;
            //sprintf(options.value[0], "%s", WiiSettings.dvdMenu ? "Show" : "Skip to Main Title");
            switch(WiiSettings.dvdMenu)
            {
                case 0: sprintf(options.value[0], "Show"); break;
                case 1: sprintf(options.value[0], "Skip to Main Title"); break;
            /*  case 2: sprintf(options.value[0], "2"); break;
                case 3: sprintf(options.value[0], "3"); break;
                case 4: sprintf(options.value[0], "4"); break;
                case 5: sprintf(options.value[0], "5"); break;
                case 6: sprintf(options.value[0], "6"); break;
                case 7: sprintf(options.value[0], "7"); break;
                case 8: sprintf(options.value[0], "8"); break;
                case 9: sprintf(options.value[0], "9"); break;
                case 10:sprintf(options.value[0], "10"); break;
                case 11:sprintf(options.value[0], "11"); break;
                case 12:sprintf(options.value[0], "12"); break; */
            }
            if(WiiSettings.dvdMenu > 1)
                sprintf(options.value[0], "%d", WiiSettings.dvdMenu);

            sprintf(options.value[1], "%s", WiiSettings.dvdDisabled ? "Disabled" : "Enabled");
        /*  switch(WiiSettings.dvdSyncType)
            {
                case 0: sprintf(options.value[2], "Mixed"); break;
                case 1: sprintf(options.value[2], "TFF"); break;
                case 2: sprintf(options.value[2], "BFF"); break;
            }*/
            switch(WiiSettings.interlaceHandle)
            {
                case 0: sprintf(options.value[2], "Original"); break;
                case 1: sprintf(options.value[2], "TV"); break;
                case 2: sprintf(options.value[2], "Blur"); break;
            }
            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);

    if(WiiSettings.dvdDisabled)
    {
        dvdBtn->setVisible(false);
        dvdBtn->setState(STATE::DISABLED);
        onlineBtn->setPosition(155, 30);
    }
    else
    {
        dvdBtn->setVisible(true);
        dvdBtn->setState(STATE::DEFAULT);
        onlineBtn->setPosition(210, 30);
    }
}

static void MenuSettingsOnlineMedia()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;
    char nulo[1] = {'\0'};

    sprintf(options.name[i++], "Cache Fill");
    if(!hide_onlinemediafolder)
        sprintf(options.name[i++], "Online Media Folder");
    else
        sprintf(options.name[i++], nulo);
    if(isYggdrasil)
        sprintf(options.name[i++], "Yggdrasil Radio");
    else
        sprintf(options.name[i++], nulo);
    if(isAnisonFM)
        sprintf(options.name[i++], "ANISON.FM");
    else
        sprintf(options.name[i++], nulo);
    sprintf(options.name[i++], "Banner Screensaver");
    sprintf(options.name[i++], "Correct the Clock Online");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - Online Media", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_ONLINEMEDIA && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                WiiSettings.onlineCacheFill += 5;

                if(WiiSettings.onlineCacheFill > 100)
                    WiiSettings.onlineCacheFill = 5;
                break;
            case 1:
                OnScreenKeyboard(WiiSettings.onlinemediaFolder, MAXPATHLEN);
                if(!IsOnlineMediaPath(WiiSettings.onlinemediaFolder))
                    CleanupPath(WiiSettings.onlinemediaFolder);
                break;
            case 2:
                ++WiiSettings.yggdrasilQuality;
                if(WiiSettings.yggdrasilQuality > 4)
                    WiiSettings.yggdrasilQuality = 0;

                //thumbs
            /*  if(WiiSettings.yggdrasilQuality < YGG_HI)
                    use_thumbs = true;
                else
                    use_thumbs = false; */

                artSettingsChanged = true;
                break;
            case 3:
                switch(WiiSettings.anisonfmQuality)
                {
                    case ANISON_TUNEIN_ONLY:
                        WiiSettings.anisonfmQuality = ANISON_TUNEIN_ANISON;
                        artSettingsChanged = true;
                        break;
                    case ANISON_TUNEIN_ANISON:
                        WiiSettings.anisonfmQuality = ANISON_JUST_ANISON;
                        artSettingsChanged = true;
                        break;
                    case ANISON_JUST_ANISON:
                        WiiSettings.anisonfmQuality = ANISON_POSTER;
                        artSettingsChanged = true;
                        break;
                    case ANISON_POSTER:
                        WiiSettings.anisonfmQuality = ANISON_POSTER_HI;
                        artSettingsChanged = true;
                        break;
                    case ANISON_POSTER_HI:
                        WiiSettings.anisonfmQuality = ANISON_TUNEIN_ONLY;
                        artSettingsChanged = true;
                        break;
                }
                // mix it up by putting 200px covers before posters.
                break;
            case 4:
                WiiSettings.onlineBanners += 1;
                if(WiiSettings.onlineBanners > 1)
                    WiiSettings.onlineBanners = 0;
                break;
            case 5:
                WiiSettings.clockOnline ^= 1;
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;

            sprintf (options.value[0], "%d%%", WiiSettings.onlineCacheFill);

            /*if(WiiSettings.youtubeFormat == 5)
                sprintf(options.value[1], "Low (400x240)");
            else if(WiiSettings.youtubeFormat == 43)
                sprintf(options.value[1], "Medium (480x360)");
            else
                sprintf(options.value[1], "High (854x480)");*/

            snprintf(options.value[1], 60, "%s", WiiSettings.onlinemediaFolder);

            switch(WiiSettings.yggdrasilQuality)
            {
                case YGG_NONE:          sprintf(options.value[2], "Tunein"); break;
                case YGG_TUNEIN:        sprintf(options.value[2], "Tunein+Yggdrasil"); break;
                case YGG_THUMB:         sprintf(options.value[2], "LQ"); break;
                case YGG_THUMB_LARGE:   sprintf(options.value[2], "HQ"); break;
                case YGG_HI:            sprintf(options.value[2], "Highest Resolution"); break;
            }
            //sprintf (options.value[2], "%d", WiiSettings.yggdrasilQuality);

            switch(WiiSettings.anisonfmQuality)
            {
                case ANISON_TUNEIN_ONLY:    sprintf(options.value[3], "Tunein"); break;
                case ANISON_TUNEIN_ANISON:  sprintf(options.value[3], "Tunein+ANISON.FM"); break;
                case ANISON_JUST_ANISON:    sprintf(options.value[3], "Cover 200px"); break;
                case ANISON_POSTER:         sprintf(options.value[3], "Poster 150px"); break;
                case ANISON_POSTER_HI:      sprintf(options.value[3], "Poster 300px"); break;
            }
            //sprintf (options.value[3], "%d", WiiSettings.anisonfmQuality);
            sprintf(options.value[4], "%s", WiiSettings.onlineBanners ? "On" : "Off");
            sprintf(options.value[5], "%s", WiiSettings.clockOnline ? "On" : "Off");
            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

static void MenuSettingsNetwork()
{
    int ret;
    int i = 0;
    OptionList options;

    // find all currently set SMB/FTP entries
    int map[MAX_OPTIONS];

    for(int j=0; j < MAX_SHARES; j++)
    {
        if(WiiSettings.smbConf[j].share[0] != 0)
        {
            options.icon[i] = ICON_SMB;
            options.value[i][0] = 0;
            map[i] = j;

            if(WiiSettings.smbConf[j].displayname[0] != 0)
                sprintf(options.name[i], "%s", WiiSettings.smbConf[j].displayname);
            else
                snprintf(options.name[i], 60, "%s", WiiSettings.smbConf[j].share);
            i++;
        }
    }
    for(int j=0; j < MAX_SHARES; j++)
    {
        if(WiiSettings.ftpConf[j].ip[0] != 0)
        {
            options.icon[i] = ICON_FTP;
            options.value[i][0] = 0;
            map[i] = j + MAX_SHARES;

            if(WiiSettings.ftpConf[j].displayname[0] != 0)
                sprintf(options.name[i], "%s", WiiSettings.ftpConf[j].displayname);
            else
                snprintf(options.name[i], 60, "%s@%s/%s", WiiSettings.ftpConf[j].user, WiiSettings.ftpConf[j].ip, WiiSettings.ftpConf[j].folder);
            i++;
        }
    }

    options.length = i;

    GuiText titleTxt("Settings - Network", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiImageData iconSMB(icon_smb_png);
    GuiImageData iconFTP(icon_ftp_png);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiText addsmbBtnTxt("Add SMB Share", 20, (PixelColor){255, 255, 255, 255});
    addsmbBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    GuiImage addsmbBtnImg(btnOutline);
    GuiImage addsmbBtnImgOver(btnOutlineOver);
    GuiButton addsmbBtn(btnOutline->getWidth(), btnOutline->getHeight());
    addsmbBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    addsmbBtn.setPosition(-130, -90);
    addsmbBtn.setLabel(&addsmbBtnTxt);
    addsmbBtn.setImage(&addsmbBtnImg);
    addsmbBtn.setImageOver(&addsmbBtnImgOver);
    addsmbBtn.setTrigger(trigA);
    addsmbBtn.setEffectGrow();

    GuiText addftpBtnTxt("Add FTP Site", 20, (PixelColor){255, 255, 255, 255});
    addftpBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    GuiImage addftpBtnImg(btnOutline);
    GuiImage addftpBtnImgOver(btnOutlineOver);
    GuiButton addftpBtn(btnOutline->getWidth(), btnOutline->getHeight());
    addftpBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    addftpBtn.setPosition(130, -90);
    addftpBtn.setLabel(&addftpBtnTxt);
    addftpBtn.setImage(&addftpBtnImg);
    addftpBtn.setImageOver(&addftpBtnImgOver);
    addftpBtn.setTrigger(trigA);
    addftpBtn.setEffectGrow();

    GuiOptionBrowser optionBrowser(screenwidth, 6, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setCol1Position(30);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    optionBrowser.triggerUpdate();

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    w.append(&addsmbBtn);
    w.append(&addftpBtn);
    if(options.length > 0)
        mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_NETWORK && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        if((ret >= 0 && map[ret] < MAX_SHARES) || addsmbBtn.getState() == STATE::CLICKED)
        {
            if(ret >= 0) netEditIndex = map[ret];
            else netEditIndex = -1;
            ChangeMenuNoHistory(MENU_SETTINGS_NETWORK_SMB);
        }
        else if((ret >= 0 && map[ret] >= MAX_SHARES) || addftpBtn.getState() == STATE::CLICKED)
        {
            if(ret >= 0) netEditIndex = map[ret] - MAX_SHARES;
            else netEditIndex = -1;
            ChangeMenuNoHistory(MENU_SETTINGS_NETWORK_FTP);
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

static void MenuSettingsNetworkSMB()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;
    wchar_t titleStr[100];
    char shareName[100];
    bool ip_failed = false; //try to use disp name for IP lookup

    sprintf(options.name[i++], "Display Name");
    sprintf(options.name[i++], "Share IP");
    sprintf(options.name[i++], "Share Name");
    sprintf(options.name[i++], "Username");
    sprintf(options.name[i++], "Password");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    if(netEditIndex < 0)
        sprintf(shareName, "New Share");
    else if(WiiSettings.smbConf[netEditIndex].displayname[0] != 0)
        sprintf(shareName, "%s", WiiSettings.smbConf[netEditIndex].displayname);
    else
        sprintf(shareName, "%s", WiiSettings.smbConf[netEditIndex].share);

    swprintf(titleStr, 100, L"%s - %s", gettext("Settings - Network"), gettext(shareName));

    GuiText titleTxt(NULL, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setWText(titleStr);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiText deleteBtnTxt("Delete", 20, (PixelColor){255, 255, 255, 255});
    GuiImage deleteBtnImg(btnOutline);
    GuiImage deleteBtnImgOver(btnOutlineOver);
    GuiButton deleteBtn(btnOutline->getWidth(), btnOutline->getHeight());
    deleteBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    deleteBtn.setPosition(0, -90);
    deleteBtn.setLabel(&deleteBtnTxt);
    deleteBtn.setImage(&deleteBtnImg);
    deleteBtn.setImageOver(&deleteBtnImgOver);
    deleteBtn.setTrigger(trigA);
    deleteBtn.setEffectGrow();

    GuiOptionBrowser optionBrowser(screenwidth, 6, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);

    if(netEditIndex < 0)
    {
        // find a share to put the data into
        for(i=0; i < MAX_SHARES; i++)
        {
            if(WiiSettings.smbConf[i].share[0] == 0)
            {
                netEditIndex = i;
                break;
            }
        }
    }
    else
    {
        w.append(&deleteBtn);
    }

    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_NETWORK_SMB && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                OnScreenKeyboard(WiiSettings.smbConf[netEditIndex].displayname, 40);
                break;

            case 1:
                if(WiiSettings.smbConf[netEditIndex].displayname[0] != 0 && wiiIP[0] != 0)
                {
                    u32 useDisp = getipbyname(WiiSettings.smbConf[netEditIndex].displayname);
                    u8 oct1 = useDisp >> 24;
                    u8 oct2 = useDisp >> 16;
                    u8 oct3 = useDisp >> 8;
                    u8 oct4 = useDisp;
                    //printf("DEV IP: 0x%X,,", useDisp);

                    if(oct1 == 0 && oct2 == 0 && oct3 == 0 && oct4 == 0) {
                        ip_failed = true;
                        WiiSettings.smbConf[netEditIndex].ip[0] = 0;
                    }

                    char dispIP[16] = {0};
                    sprintf(dispIP, "%d.%d.%d.%d", oct1, oct2, oct3, oct4);

                    strcpy(WiiSettings.smbConf[netEditIndex].ip, dispIP);
                }
                //if getting the IP from display name failed, IP will be 0.0.0.
                if(WiiSettings.smbConf[netEditIndex].ip[0] == 0 || ip_failed)
                {
                    // pre-populate IP
                    if(wiiIP[0] != 0)
                    {
                        strcpy(WiiSettings.smbConf[netEditIndex].ip, wiiIP);
                        char *dot = strrchr(WiiSettings.smbConf[netEditIndex].ip,'.');
                        if (dot != NULL) *++dot = 0; // strip last octet
                    }
                }

                OnScreenKeyboard(WiiSettings.smbConf[netEditIndex].ip, 80);
                break;

            case 2:
                OnScreenKeyboard(WiiSettings.smbConf[netEditIndex].share, 40);
                break;

            case 3:
                OnScreenKeyboard(WiiSettings.smbConf[netEditIndex].user, 20);
                break;

            case 4:
                char tmp[14] = { 0 };
                if(OnScreenKeyboard(tmp, 14))
                    strcpy(WiiSettings.smbConf[netEditIndex].pwd, tmp);
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;
            snprintf(options.value[0], 40, "%s", WiiSettings.smbConf[netEditIndex].displayname);
            snprintf(options.value[1], 40, "%s", WiiSettings.smbConf[netEditIndex].ip);
            snprintf(options.value[2], 40, "%s", WiiSettings.smbConf[netEditIndex].share);
            snprintf(options.value[3], 40, "%s", WiiSettings.smbConf[netEditIndex].user);
            sprintf(options.value[4], "********");
            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS_NETWORK);
        }
        if(deleteBtn.getState() == STATE::CLICKED)
        {
            deleteBtn.resetState();
            if (WindowPrompt("Delete Share", gettext("Are you sure that you want to delete this share?"), "OK", "Cancel"))
            {
                WiiSettings.smbConf[netEditIndex].displayname[0] = 0;
                WiiSettings.smbConf[netEditIndex].ip[0] = 0;
                WiiSettings.smbConf[netEditIndex].share[0] = 0;
                WiiSettings.smbConf[netEditIndex].user[0] = 0;
                WiiSettings.smbConf[netEditIndex].pwd[0] = 0;
                ChangeMenuNoHistory(MENU_SETTINGS_NETWORK);
            }
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
    CloseShare(netEditIndex+1);
}

static bool isnumeric(char *str)
{
    while(*str)
    {
        if(!isdigit(*str)) return false;
        str++;
    }
    return true;
}

static void MenuSettingsNetworkFTP()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;
    wchar_t titleStr[100];
    char siteName[100];

    sprintf(options.name[i++], "Display Name");
    sprintf(options.name[i++], "IP");
    sprintf(options.name[i++], "Folder");
    sprintf(options.name[i++], "Username");
    sprintf(options.name[i++], "Password");
    sprintf(options.name[i++], "Port");
    sprintf(options.name[i++], "Mode");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    if(netEditIndex < 0)
        sprintf(siteName, "New Site");
    else if(WiiSettings.ftpConf[netEditIndex].displayname[0] != 0)
        sprintf(siteName, "%s", WiiSettings.ftpConf[netEditIndex].displayname);
    else
        snprintf(siteName, 100, "%s@%s:%d/%s",
        WiiSettings.ftpConf[netEditIndex].user,
        WiiSettings.ftpConf[netEditIndex].ip,
        WiiSettings.ftpConf[netEditIndex].port,
        WiiSettings.ftpConf[netEditIndex].folder);

    swprintf(titleStr, 100, L"%s - %s", gettext("Settings - Network"), gettext(siteName));

    GuiText titleTxt(NULL, 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setWText(titleStr);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiText deleteBtnTxt("Delete", 20, (PixelColor){255, 255, 255, 255});
    GuiImage deleteBtnImg(btnOutline);
    GuiImage deleteBtnImgOver(btnOutlineOver);
    GuiButton deleteBtn(btnOutline->getWidth(), btnOutline->getHeight());
    deleteBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    deleteBtn.setPosition(0, -90);
    deleteBtn.setLabel(&deleteBtnTxt);
    deleteBtn.setImage(&deleteBtnImg);
    deleteBtn.setImageOver(&deleteBtnImgOver);
    deleteBtn.setTrigger(trigA);
    deleteBtn.setEffectGrow();

    int size = 7;

    if(netEditIndex >= 0)
        size = 6;

    GuiOptionBrowser optionBrowser(screenwidth, size, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);

    if(netEditIndex < 0)
    {
        // find a site to put the data into
        for(i=0; i < MAX_SHARES; i++)
        {
            if(WiiSettings.ftpConf[i].ip[0] == 0)
            {
                netEditIndex = i;
                break;
            }
        }
    }
    else
    {
        w.append(&deleteBtn);
    }
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_NETWORK_FTP && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                OnScreenKeyboard(WiiSettings.ftpConf[netEditIndex].displayname, 40);
                break;
            case 1:
                OnScreenKeyboard(WiiSettings.ftpConf[netEditIndex].ip, 80);
                break;
            case 2:
                OnScreenKeyboard(WiiSettings.ftpConf[netEditIndex].folder, 80);
                break;
            case 3:
                OnScreenKeyboard(WiiSettings.ftpConf[netEditIndex].user, 20);
                break;
            case 4:
                char tmp[20];
                tmp[0] = 0;
                if(OnScreenKeyboard(tmp, 20))
                    strcpy(WiiSettings.ftpConf[netEditIndex].pwd, tmp);
                break;
            case 5:
                char tmpPort[6];
                sprintf(tmpPort, "%d", WiiSettings.ftpConf[netEditIndex].port);
                if(OnScreenKeypad(tmpPort, 5))
                {
                    if(tmpPort[0] == 0)
                        ErrorPrompt("Port cannot be blank!");
                    else if(!isnumeric(tmpPort))
                        ErrorPrompt("Port is not a number!");
                    else
                    {
                        int port = atoi(tmpPort);
                        if(port < 4 || port > 49151)
                            ErrorPrompt("Port is outside the allowed range (4-49151)!");
                        else
                            WiiSettings.ftpConf[netEditIndex].port = port;
                    }
                }
                break;
            case 6:
                //WiiSettings.ftpConf[netEditIndex].passive ^= 1;
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;
            snprintf(options.value[0], 40, "%s", WiiSettings.ftpConf[netEditIndex].displayname);
            snprintf(options.value[1], 40, "%s", WiiSettings.ftpConf[netEditIndex].ip);
            snprintf(options.value[2], 40, "%s", WiiSettings.ftpConf[netEditIndex].folder);
            snprintf(options.value[3], 40, "%s", WiiSettings.ftpConf[netEditIndex].user);
            sprintf(options.value[4], "********");
            sprintf(options.value[5], "%d", WiiSettings.ftpConf[netEditIndex].port);
            sprintf(options.value[6], "%s", WiiSettings.ftpConf[netEditIndex].passive ? "Passive" : "Active");
            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS_NETWORK);
        }
        if(deleteBtn.getState() == STATE::CLICKED)
        {
            deleteBtn.resetState();
            if (WindowPrompt("Delete Site", gettext("Are you sure that you want to delete this site?"), "OK", "Cancel"))
            {
                WiiSettings.ftpConf[netEditIndex].displayname[0] = 0;
                WiiSettings.ftpConf[netEditIndex].ip[0] = 0;
                WiiSettings.ftpConf[netEditIndex].folder[0] = 0;
                WiiSettings.ftpConf[netEditIndex].user[0] = 0;
                WiiSettings.ftpConf[netEditIndex].pwd[0] = 0;
                WiiSettings.ftpConf[netEditIndex].port = 21;
                WiiSettings.ftpConf[netEditIndex].passive = 0;
                ChangeMenuNoHistory(MENU_SETTINGS_NETWORK);
            }
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
    CloseFTP(netEditIndex+1);
}

static int GetCodepageIndex()
{
    if(WiiSettings.subtitleCodepage[0] == 0)
        return 0;

    for(int i=1; i < CODEPAGE_SIZE; i++)
        if(strcmp(WiiSettings.subtitleCodepage, codepages[i].cpname) == 0)
            return i;
    return 0;
}

static void CodepageWindow()
{
    GuiWindow promptWindow(556,352);
    promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    GuiImageData dialogBox(dialogue_box_png);
    dialogBox.setStretch(556, 352, 32, 32);
    GuiImage dialogBoxImg(&dialogBox);
    dialogBoxImg.setAlpha(220);

    GuiText titleTxt("Subtitle Codepage", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    titleTxt.setPosition(0,18);

    GuiText okBtnTxt("OK", 20, (PixelColor){255, 255, 255, 255});
    GuiImage okBtnImg(btnOutline);
    GuiImage okBtnImgOver(btnOutlineOver);
    GuiButton okBtn(btnOutline->getWidth(), btnOutline->getHeight());

    okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    okBtn.setPosition(20, -25);

    okBtn.setLabel(&okBtnTxt);
    okBtn.setImage(&okBtnImg);
    okBtn.setImageOver(&okBtnImgOver);
    okBtn.setTrigger(trigA);
    okBtn.setSelectable(false);
    okBtn.setEffectGrow();

    GuiText cancelBtnTxt("Cancel", 20, (PixelColor){255, 255, 255, 255});
    GuiImage cancelBtnImg(btnOutline);
    GuiImage cancelBtnImgOver(btnOutlineOver);
    GuiButton cancelBtn(btnOutline->getWidth(), btnOutline->getHeight());
    cancelBtn.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    cancelBtn.setPosition(-20, -25);
    cancelBtn.setLabel(&cancelBtnTxt);
    cancelBtn.setImage(&cancelBtnImg);
    cancelBtn.setImageOver(&cancelBtnImgOver);
    cancelBtn.setTrigger(trigA);
    cancelBtn.setSelectable(false);
    cancelBtn.setEffectGrow();

    int i;
    OptionList options;
    sprintf(options.name[0], "Default");

    for(i=1; i < CODEPAGE_SIZE; i++)
        sprintf(options.name[i], "%s (%s)", codepages[i].cpname, codepages[i].language);

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiOptionBrowser optionBrowser(544, 6, &options);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    optionBrowser.setPosition(6, 70);
    optionBrowser.triggerUpdate();

    promptWindow.append(&dialogBoxImg);
    promptWindow.append(&titleTxt);
    promptWindow.append(&optionBrowser);
    promptWindow.append(&okBtn);
    promptWindow.append(&cancelBtn);

    SuspendGui();
    mainWindow->setState(STATE::DISABLED);
    mainWindow->append(disabled);
    mainWindow->append(&promptWindow);
    ResumeGui();

    int save = -1;

    while(save == -1)
    {
        usleep(THREAD_SLEEP);

        if(okBtn.getState() == STATE::CLICKED)
            save = 1;
        else if(cancelBtn.getState() == STATE::CLICKED)
            save = 0;
        else if(optionBrowser.getClickedOption() >= 0)
            save = 1;
    }

    if(save && optionBrowser.getSelectedOption() >= 0)
        strcpy(WiiSettings.subtitleCodepage, codepages[optionBrowser.getSelectedOption()].cpname);

    SuspendGui();
    mainWindow->remove(&promptWindow);
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);
    ResumeGui();
}

static void MenuSettingsSubtitles()
{
    int ret;
    int i = 0;
    bool firstRun = true;
    OptionList options;

    sprintf(options.name[i++], "Visibility");
    sprintf(options.name[i++], "Monospaced");
    sprintf(options.name[i++], "Delay");
    sprintf(options.name[i++], "Language");
    sprintf(options.name[i++], "Codepage");
    sprintf(options.name[i++], "Color");
    sprintf(options.name[i++], "Size");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings - Subtitles", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 7, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);

    SuspendGui();
    GuiWindow w(screenwidth, screenheight);
    w.append(&backBtn);
    mainWindow->append(&optionBrowser);
    mainWindow->append(&w);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS_SUBTITLES && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                WiiSettings.subtitleVisibility ^= 1;
                break;
            case 1:
                WiiSettings.monofont ^= 1;
                if (WiiSettings.monofont)
                    wiiUseAltFont();
                else
                    wiiMainFont();
                break;
            case 2:
                char delay[8];
                sprintf(delay, "%.2f", WiiSettings.subtitleDelay);
                if(OnScreenKeypad(delay, 7, true))
                {
                    if(delay[0] == 0)
                    {
                        WiiSettings.subtitleDelay = 0;
                    }
                    else
                    {
                        float delayValue = atof(delay);
                        if(delayValue >= -60 && delayValue <= 60)
                            WiiSettings.subtitleDelay = delayValue;
                        else
                            ErrorPrompt("Invalid subtitle delay.");
                    }
                }
                break;
            case 3:
                LanguageWindow(WiiSettings.subtitleLanguage);
                break;
            case 4:
                CodepageWindow();
                break;
            case 5:
                if(strcmp(WiiSettings.subtitleColor, "FFFFFF00") == 0) // white
                    sprintf(WiiSettings.subtitleColor, "00000000"); // black
                else if(strcmp(WiiSettings.subtitleColor, "00000000") == 0) // black
                    sprintf(WiiSettings.subtitleColor, "FFFF0000"); // yellow
                else if(strcmp(WiiSettings.subtitleColor, "FFFF0000") == 0) // yellow
                    sprintf(WiiSettings.subtitleColor, "FF000000"); // red
                else
                    sprintf(WiiSettings.subtitleColor, "FFFFFF00"); // white
                break;
            case 6:
                WiiSettings.subtitleSize += 0.5;
                if(WiiSettings.subtitleSize > 5)
                    WiiSettings.subtitleSize = 1;
                break;
        }

        if(ret >= 0 || firstRun)
        {
            firstRun = false;

            sprintf(options.value[0], "%s", WiiSettings.subtitleVisibility ? "On" : "Off");
            sprintf(options.value[1], "%s", WiiSettings.monofont ? "On" : "Off");
            sprintf(options.value[2], "%.2f %s", WiiSettings.subtitleDelay, gettext("sec"));
            strcpy(options.value[3], languages[GetLangIndex(WiiSettings.subtitleLanguage)].language);
            if(GetCodepageIndex() == 0)
                sprintf(options.value[4], "Default");
            else
                sprintf(options.value[4], "%s (%s)", codepages[GetCodepageIndex()].cpname, codepages[GetCodepageIndex()].language);

            if(strcmp(WiiSettings.subtitleColor, "FFFFFF00") == 0)
                sprintf(options.value[5], "White");
            else if(strcmp(WiiSettings.subtitleColor, "00000000") == 0)
                sprintf(options.value[5], "Black");
            else if(strcmp(WiiSettings.subtitleColor, "FFFF0000") == 0)
                sprintf(options.value[5], "Yellow");
            else
                sprintf(options.value[5], "Red");

            sprintf(options.value[6], "%.1f", WiiSettings.subtitleSize);

            optionBrowser.triggerUpdate();
        }

        if(backBtn.getState() == STATE::CLICKED)
        {
            ChangeMenuNoHistory(MENU_SETTINGS);
        }
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&w);
    mainWindow->remove(&titleTxt);
}

/****************************************************************************
 * MenuSettings
 ***************************************************************************/
static void MenuSettings()
{
    int ret;
    int i = 0;

    OptionList options;

    sprintf(options.name[i++], "Global");
    sprintf(options.name[i++], "Videos");
    sprintf(options.name[i++], "Music");
    sprintf(options.name[i++], "DVD");
    sprintf(options.name[i++], "Online Media");
    sprintf(options.name[i++], "Network");
    sprintf(options.name[i++], "Subtitles");

    options.length = i;

    for(i=0; i < options.length; i++)
    {
        options.value[i][0] = 0;
        options.icon[i] = 0;
    }

    GuiText titleTxt("Settings", 28, (PixelColor){255, 255, 255, 255});
    titleTxt.setBold(true);
    titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    titleTxt.setPosition(49, 100);

    GuiText backBtnTxt("Go back", 18, (PixelColor){255, 255, 255, 255});
    backBtnTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnTxt.setPosition(-6, 10);
    GuiImage backBtnImg(btnBottom);
    GuiImage backBtnImgOver(btnBottomOver);
    if(screenwidth > 640) {
        backBtnImg.setScaleX(1.112f);
        backBtnImgOver.setScaleX(1.112f);
    }
    GuiImage backBtnArrow(arrowRightSmall);
    backBtnArrow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    backBtnArrow.setPosition(backBtnTxt.getTextWidth()/2 + 6, 11);
    GuiButton backBtn(screenwidth, btnBottom->getHeight());
    backBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    backBtn.setPosition(0, 0);
    backBtn.setLabel(&backBtnTxt);
    backBtn.setImage(&backBtnImg);
    backBtn.setImageOver(&backBtnImgOver);
    backBtn.setIcon(&backBtnArrow);
    backBtn.setTrigger(trigA);
    backBtn.setTrigger(trigB);

    GuiOptionBrowser optionBrowser(screenwidth, 8, &options);
    optionBrowser.setPosition(0, 150);
    optionBrowser.triggerUpdate();

    SuspendGui();
    mainWindow->append(&optionBrowser);
    mainWindow->append(&backBtn);
    mainWindow->append(&titleTxt);
    ResumeGui();

    while(menuCurrent == MENU_SETTINGS && !guiShutdown)
    {
        usleep(THREAD_SLEEP);

        ret = optionBrowser.getClickedOption();

        switch (ret)
        {
            case 0:
                ChangeMenuNoHistory(MENU_SETTINGS_GLOBAL);
                break;
            case 1:
                ChangeMenuNoHistory(MENU_SETTINGS_VIDEOS);
                break;
            case 2:
                ChangeMenuNoHistory(MENU_SETTINGS_MUSIC);
                break;
            case 3:
                ChangeMenuNoHistory(MENU_SETTINGS_DVD);
                break;
            case 4:
                ChangeMenuNoHistory(MENU_SETTINGS_ONLINEMEDIA);
                break;
            case 5:
                ChangeMenuNoHistory(MENU_SETTINGS_NETWORK);
                break;
            case 6:
                ChangeMenuNoHistory(MENU_SETTINGS_SUBTITLES);
                break;
        }

        if(backBtn.getState() == STATE::CLICKED)
            ChangeMenu(menuPrevious);
    }
    SuspendGui();
    mainWindow->remove(&optionBrowser);
    mainWindow->remove(&backBtn);
    mainWindow->remove(&titleTxt);
}
extern unsigned guiDelay;

static void VideoProgressCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;

    double total = wiiGetTimeLength();
    double done = wiiGetTimePos();
    double percent = 0;
    double percent_2 = 0; // This fixes the seekbar delay when tiled rendering.

    // A live stream plays at its live edge: the bar stays full. With no
    // length, there's no place to show, so it stays empty.
    if(wiiIsLive())
        percent = 1;
    else if(total > 0)
        percent = done/total;

    if(b->getState() == STATE::CLICKED)
    {
        if(b->getStateChan() >= 0 && total > 0)
        {
            guiDelay = 4;
            percent_2 = (userInput[b->getStateChan()].wpad->ir.x - b->getLeft())/560.0;
            if(percent_2 > 1.0) percent_2 = 1.0;
            else if(percent_2 < 0) percent_2 = 0;
            done = total*percent_2;
            ShutoffRumble();
            wiiSeekPos((int)done);
        }
        b->resetState();
    }

    if(percent <= 0.02)
    {
        videobarProgressLeftImg->setVisible(false);
        videobarProgressMidImg->setTile(0);
        videobarProgressLineImg->setVisible(false);
        videobarProgressRightImg->setVisible(false);
    }
    else if(percent >= 0.99)
    {
        videobarProgressLeftImg->setVisible(true);
        videobarProgressMidImg->setTile(136);
        videobarProgressLineImg->setVisible(false);
        videobarProgressRightImg->setVisible(true);
    }
    else
    {
        int tile = 136*percent;
        videobarProgressLeftImg->setVisible(true);
        videobarProgressMidImg->setTile(tile);
        videobarProgressLineImg->setPosition(8 + tile*4, 60);
        videobarProgressLineImg->setVisible(true);
        videobarProgressRightImg->setVisible(false);
    }
    char time[50] = { 0 };
    char frames[32] = { 0 };
    char mem[32] = { 0 };
    char fps[32] = { 0 };
    wiiGetTimeDisplay(time);
    wiiGetDroppedFrames(frames);
    wiiGetMemory(mem);
    wiiGetFPS(fps);

    if(time[0] == 0)
        videobarTime->setText(NULL);
    else
        videobarTime->setText(time);

    if(WiiSettings.debug == 2)
        videobarDropped->setText(frames);
    else if (WiiSettings.debug == 3) {
        videobarDropped->setText(frames);
        videobarMemory->setText(mem);
    } else if (WiiSettings.debug == 4) {
        videobarDropped->setText(frames);
        videobarMemory->setText(mem);
        videobarFPS->setText(fps);  // Also includes width/height/samplerate/channels
    }
}

static void VideoVolumeLevelCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;

    if(b->getState() == STATE::CLICKED)
    {
        if(b->getStateChan() >= 0)
        {
            WiiSettings.volume = 100 - 100*((userInput[b->getStateChan()].wpad->ir.y-5 - b->getTop())/140.0);

            if(WiiSettings.volume > 94)
                WiiSettings.volume = 100;
            else if(WiiSettings.volume < 8)
                WiiSettings.volume = 0;

            wiiSetVolume(WiiSettings.volume);
        }
        b->resetState();
    }

    float percent = WiiSettings.volume/100.0;
    int tile = 32*percent;

    if(percent < 0.05)
    {
        videobarVolumeLevelBottomImg->setVisible(false);
        videobarVolumeLevelLineImg->setVisible(false);
        videobarVolumeLevelTopImg->setVisible(false);
    }
    else if(percent > 0.95)
    {
        videobarVolumeLevelBottomImg->setVisible(true);
        videobarVolumeLevelLineImg->setVisible(false);
        videobarVolumeLevelTopImg->setVisible(true);
        tile = 32;
    }
    else
    {
        videobarVolumeLevelBottomImg->setVisible(true);
        videobarVolumeLevelLineImg->setPosition(20, -90-tile*4);
        videobarVolumeLevelLineImg->setVisible(true);
        videobarVolumeLevelTopImg->setVisible(false);
    }
    videobarVolumeLevelMidImg->setTileVertical(tile);
    videobarVolumeLevelMidImg->setPosition(20, -90-tile*4);
}

bool VideoVolumeLevelBarVisible()
{
    return videobarVolumeLevelBtn->isVisible();
}

void ShowVideoVolumeLevelBar()
{
    videobarVolumeLevelBtn->setVisible(true);
    videobarVolumeLevelBtn->setState(STATE::DEFAULT);
}

void HideVideoVolumeLevelBar()
{
    videobarVolumeLevelBtn->setVisible(false);
    videobarVolumeLevelBtn->setState(STATE::DISABLED);
    videobarVolumeLevelTopImg->setVisible(false);
    videobarVolumeLevelMidImg->setTileVertical(0);
    videobarVolumeLevelLineImg->setVisible(false);
    videobarVolumeLevelBottomImg->setVisible(false);
}

static void VideoVolumeCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();

        // show/hide volume level bar
        if(videobarVolumeLevelBtn->isVisible())
            HideVideoVolumeLevelBar();
        else
            ShowVideoVolumeLevelBar();
    }
}

static void VideoBackwardCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();
        ShutoffRumble();
        wiiRewind();
    }
}

static void VideoPauseCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();
        ShutoffRumble();
        wiiPause();
    }
}

// does what the Home button does: leaves the video for the menu
/****************************************************************************
 * Player settings: the gear on the video bar opens a list above it with the
 * playback speed, the subtitles (a YouTube video's captions), and the audio
 * track when there's more than one. Like the rest of the bar it's updated
 * and drawn by MPlayer's thread; YouTube captions are fetched by the GUI
 * thread in MPlayerMenu.
 ***************************************************************************/

#define SET_ROWS 9      // rows on screen, the back row included
#define SET_ROW_H 30
#define SET_W 340
#define SET_LIST 40     // most choices one list holds

class SettingsPanel : public GuiWindow
{
    public:
        SettingsPanel() : GuiWindow(SET_W, SET_ROW_H) { }
        void draw()
        {
            if(!this->isVisible())
                return;
            Menu_DrawRectangle(this->getLeft(), this->getTop(), this->getWidth(),
                this->getHeight(), (GXColor){ 24, 24, 28, 230 }, 1);
            for(int i = 0; i < SET_ROWS; i++)
                if(row[i]->isVisible() && (row[i]->getState() == STATE::SELECTED || i == cursor))
                    Menu_DrawRectangle(row[i]->getLeft(), row[i]->getTop(), row[i]->getWidth(),
                        row[i]->getHeight(), (GXColor){ 255, 255, 255, 40 }, 1);
            GuiWindow::draw();
        }
        int cursor; // the row the d-pad is on, -1 when the pointer opened the panel
        GuiButton *row[SET_ROWS];
        GuiText *label[SET_ROWS];
        GuiText *value[SET_ROWS];
};

static SettingsPanel *settingsPanel = NULL;

enum { PAGE_MAIN, PAGE_SPEED, PAGE_SUBS, PAGE_AUDIO, PAGE_QUALITY };
enum { ACT_NONE = -1, ACT_SPEED = -2, ACT_SUBS = -3, ACT_AUDIO = -4, ACT_BACK = -5, ACT_MORE = -6,
    ACT_QUALITY = -7, ACT_DISCMENU = -8 };

static int setPage = PAGE_MAIN;
static int setFirst = 0;            // first choice on screen when a list is longer
static int setAction[SET_ROWS];     // ACT_*, or the choice a row picks
static char setChoice[SET_LIST][64];
static int setValue[SET_LIST];      // a speed's index, a subtitle's place, an audio id
static int setChoices = 0;
static int setCurrent = -1;         // the choice in use
static int setRows = 0;             // rows showing

static const float speeds[] = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
static const int qualities[] = { 360, 480 };
#define QUALITIES (int)(sizeof(qualities) / sizeof(qualities[0]))

// a YouTube video to start again where it was, in another quality or
// language, by the GUI thread in MPlayerMenu; -1 when there's none
static volatile double videoRestartAt = -1;

static bool PlayingYouTube()
{
    return YouTubeHeight() > 0;
}
#define SPEEDS (int)(sizeof(speeds) / sizeof(speeds[0]))

// YouTube captions: which one is shown (-1 = none), which subtitle file each
// became once fetched (-1 = not yet), and the one the GUI thread should fetch
static int ytCaptionShown = -1;
static int ytCaptionFile[YT_CAPTIONS_MAX];
static int ytCaptionSerial = -1;
static volatile int ytCaptionWanted = -1;

static void CaptionsCheck()
{
    if(ytCaptionSerial == YouTubeCaptionSerial())
        return;
    ytCaptionSerial = YouTubeCaptionSerial();
    ytCaptionShown = -1;
    ytCaptionWanted = -1;
    for(int i = 0; i < YT_CAPTIONS_MAX; i++)
        ytCaptionFile[i] = -1;
}

static int SpeedIndex()
{
    float sp = wiiGetSpeed();
    int best = 2;
    for(int i = 0; i < SPEEDS; i++)
        if(fabsf(speeds[i] - sp) < fabsf(speeds[best] - sp))
            best = i;
    return best;
}

static void SpeedName(int i, char *buf, int size)
{
    if(speeds[i] == 1.0f)
        snprintf(buf, size, "%s", gettext("Normal"));
    else
        snprintf(buf, size, "%g", speeds[i]);
}

// fills setChoice/setValue/setCurrent for a page's list
static void SettingsList(int page)
{
    setChoices = 0;
    setCurrent = -1;

    if(page == PAGE_SPEED)
    {
        for(int i = 0; i < SPEEDS; i++)
        {
            SpeedName(i, setChoice[i], 64);
            setValue[i] = i;
        }
        setChoices = SPEEDS;
        setCurrent = SpeedIndex();
    }
    else if(page == PAGE_SUBS)
    {
        snprintf(setChoice[0], 64, "%s", gettext("Off"));
        setValue[0] = -1;
        setChoices = 1;
        setCurrent = 0;

        if(YouTubeCaptionCount() > 0)
        {
            for(int i = 0; i < YouTubeCaptionCount() && setChoices < SET_LIST; i++)
            {
                snprintf(setChoice[setChoices], 64, "%s", YouTubeCaptionName(i));
                setValue[setChoices] = i;
                if(i == ytCaptionShown)
                    setCurrent = setChoices;
                setChoices++;
            }
        }
        else
        {
            static char names[SET_LIST - 1][48];
            int n = wiiSubtitles(names, SET_LIST - 1);
            int pos = wiiSubtitleTrack();
            for(int i = 0; i < n; i++)
            {
                if(names[i][0])
                    snprintf(setChoice[setChoices], 64, "%.48s", names[i]);
                else
                    snprintf(setChoice[setChoices], 64, "%s %d", gettext("Track"), i + 1);
                setValue[setChoices] = i;
                if(i == pos)
                    setCurrent = setChoices;
                setChoices++;
            }
        }
    }
    else if(page == PAGE_QUALITY)
    {
        for(int i = 0; i < QUALITIES; i++)
        {
            snprintf(setChoice[i], 64, "%dp", qualities[i]);
            setValue[i] = qualities[i];
            if(qualities[i] == YouTubeQuality())
                setCurrent = i;
        }
        setChoices = QUALITIES;
    }
    else if(page == PAGE_AUDIO && PlayingYouTube())
    {
        for(int i = 0; i < YouTubeAudioCount() && i < SET_LIST; i++)
        {
            snprintf(setChoice[i], 64, "%s", YouTubeAudioName(i)[0] ? YouTubeAudioName(i) : gettext("Original"));
            setValue[i] = i;
        }
        setChoices = YouTubeAudioCount() < SET_LIST ? YouTubeAudioCount() : SET_LIST;
        setCurrent = YouTubeAudioPlaying();
    }
    else if(page == PAGE_AUDIO)
    {
        static char names[SET_LIST][48];
        int aid[SET_LIST];
        int n = wiiAudioTracks(aid, names, SET_LIST);
        int cur = wiiAudioTrack();
        for(int i = 0; i < n; i++)
        {
            snprintf(setChoice[i], 64, "%s %.48s", gettext("Track"), names[i]);
            setValue[i] = aid[i];
            if(aid[i] == cur)
                setCurrent = i;
        }
        setChoices = n;
    }
}

static bool SubtitlesExist()
{
    static char names[1][48];
    return YouTubeCaptionCount() > 0 || wiiSubtitles(names, 1) > 0;
}

static bool AudioTracksExist()
{
    static char names[2][48];
    int aid[2];
    if(PlayingYouTube())
        return YouTubeAudioCount() > 1;
    return wiiAudioTracks(aid, names, 2) > 1;
}

static void SettingsRow(int r, const char *label, const char *value, int action, bool current)
{
    PixelColor white = (PixelColor){ 255, 255, 255, 255 };
    PixelColor blue = (PixelColor){ 110, 180, 255, 255 };
    settingsPanel->label[r]->setText(label);
    settingsPanel->label[r]->setColor(current ? blue : white);
    settingsPanel->value[r]->setText(value);
    settingsPanel->row[r]->setVisible(true);
    settingsPanel->row[r]->setState(STATE::DEFAULT);
    setAction[r] = action;
}

static void ShowSettingsPage(int page)
{
    int r = 0;
    char buf[64];

    CaptionsCheck();

    // showing a window shows and enables all it holds, so first the panel,
    // then each row as this page needs it
    settingsPanel->setVisible(true);
    settingsPanel->setState(STATE::DEFAULT);

    if(page != setPage)
        setFirst = 0;
    setPage = page;

    if(page == PAGE_MAIN)
    {
        SpeedName(SpeedIndex(), buf, sizeof(buf));
        SettingsRow(r++, "Playback speed", buf, ACT_SPEED, false);

        if(PlayingYouTube())
        {
            snprintf(buf, sizeof(buf), "%dp", YouTubeHeight()); // what plays, not what was asked for
            SettingsRow(r++, "Quality", buf, ACT_QUALITY, false);
        }

        if(SubtitlesExist())
        {
            SettingsList(PAGE_SUBS);
            SettingsRow(r++, YouTubeCaptionCount() > 0 ? "Captions" : "Subtitles",
                setChoice[setCurrent >= 0 ? setCurrent : 0], ACT_SUBS, false);
        }
        if(AudioTracksExist())
        {
            SettingsList(PAGE_AUDIO);
            SettingsRow(r++, "Audio track", setCurrent >= 0 ? setChoice[setCurrent] : "",
                ACT_AUDIO, false);
        }
        if(strncmp(loadedFile, "dvdnav://", 9) == 0)
            SettingsRow(r++, "Disc menu", NULL, ACT_DISCMENU, false);
    }
    else
    {
        static const char *titles[] = { "", "Playback speed", NULL, "Audio track", "Quality" };
        const char *title = titles[page];
        if(page == PAGE_SUBS)
            title = YouTubeCaptionCount() > 0 ? "Captions" : "Subtitles";

        snprintf(buf, sizeof(buf), "< %s", gettext(title));
        SettingsRow(r++, buf, NULL, ACT_BACK, false);

        SettingsList(page);
        if(setFirst >= setChoices)
            setFirst = 0;

        int room = SET_ROWS - 1;
        bool more = setChoices - setFirst > room;
        int shown = more ? room - 1 : setChoices - setFirst;

        for(int i = 0; i < shown; i++)
        {
            int c = setFirst + i;
            SettingsRow(r++, setChoice[c], NULL, c, c == setCurrent);
        }
        if(more)
            SettingsRow(r++, "More...", NULL, ACT_MORE, false);
    }

    for(int i = r; i < SET_ROWS; i++)
    {
        settingsPanel->row[i]->setVisible(false);
        settingsPanel->row[i]->setState(STATE::DISABLED);
        setAction[i] = ACT_NONE;
    }

    settingsPanel->setSize(SET_W, r * SET_ROW_H + 8);

    setRows = r;
    if(settingsPanel->cursor >= r)
        settingsPanel->cursor = r - 1;
}

bool VideoSettingsVisible()
{
    return settingsPanel && settingsPanel->isVisible();
}

// whether the pointer at x, y is on the open panel
bool VideoSettingsHit(int x, int y)
{
    return VideoSettingsVisible() &&
        x >= settingsPanel->getLeft() && x < settingsPanel->getLeft() + settingsPanel->getWidth() &&
        y >= settingsPanel->getTop() && y < settingsPanel->getTop() + settingsPanel->getHeight();
}

void HideVideoSettings()
{
    if(!settingsPanel)
        return;
    settingsPanel->setVisible(false);
    settingsPanel->setState(STATE::DISABLED);
    settingsPanel->cursor = -1;
}

static void SettingsPick(int c)
{
    if(setPage == PAGE_SPEED)
    {
        wiiSetProperty(MP_CMD_SPEED_SET, speeds[setValue[c]]);
    }
    else if(setPage == PAGE_QUALITY)
    {
        if(setValue[c] != YouTubeQuality())
        {
            YouTubeSetQuality(setValue[c]);
            videoRestartAt = wiiGetTimePos();
        }
    }
    else if(setPage == PAGE_AUDIO && PlayingYouTube())
    {
        if(setValue[c] != YouTubeAudioPlaying())
        {
            YouTubeSetAudio(setValue[c]);
            videoRestartAt = wiiGetTimePos();
        }
    }
    else if(setPage == PAGE_AUDIO)
    {
        wiiSetAudioTrack(setValue[c]);
        wiiSync(); // as the D-pad's audio switch does: a seek puts it back in step
    }
    else if(setPage == PAGE_SUBS && YouTubeCaptionCount() > 0)
    {
        int i = setValue[c];
        if(i < 0)
        {
            wiiSetSubtitleTrack(-1);
            ytCaptionShown = -1;
        }
        else if(ytCaptionFile[i] >= 0)
        {
            wiiShowSubtitleFile(ytCaptionFile[i]);
            ytCaptionShown = i;
        }
        else
        {
            ytCaptionShown = i;
            ytCaptionWanted = i; // MPlayerMenu fetches it
        }
    }
    else if(setPage == PAGE_SUBS)
    {
        wiiSetSubtitleTrack(setValue[c]);
    }
    HideVideoSettings();
}

// what the row picked does
static void SettingsAct(int r)
{
    int a = setAction[r];

    if(a == ACT_SPEED)
        ShowSettingsPage(PAGE_SPEED);
    else if(a == ACT_SUBS)
        ShowSettingsPage(PAGE_SUBS);
    else if(a == ACT_AUDIO)
        ShowSettingsPage(PAGE_AUDIO);
    else if(a == ACT_QUALITY)
        ShowSettingsPage(PAGE_QUALITY);
    else if(a == ACT_BACK)
        ShowSettingsPage(PAGE_MAIN);
    else if(a == ACT_MORE)
    {
        setFirst += SET_ROWS - 2;
        ShowSettingsPage(setPage);
    }
    else if(a == ACT_DISCMENU)
    {
        HideVideoSettings();
        wiiDVDNav(MP_CMD_DVDNAV_MENU);
    }
    else if(a >= 0)
        SettingsPick(a);
}

// called after the video bar's update, in MPlayer's thread
static void VideoSettingsUpdate()
{
    if(!VideoSettingsVisible())
        return;

    for(int r = 0; r < SET_ROWS; r++)
    {
        if(settingsPanel->row[r]->getState() != STATE::CLICKED)
            continue;
        settingsPanel->row[r]->resetState();

        SettingsAct(r);
        break;
    }
}

// The panel by the buttons, for a controller with no pointer. These run
// in MPlayer's thread, as the panel's update does.
bool VideoSettingsCursor()
{
    return VideoSettingsVisible() && settingsPanel->cursor >= 0;
}

void ToggleVideoSettings()
{
    if(!settingsPanel)
        return;
    if(VideoSettingsVisible())
    {
        HideVideoSettings();
        return;
    }
    HideVideoVolumeLevelBar();
    settingsPanel->cursor = 0;
    ShowSettingsPage(PAGE_MAIN);
}

void VideoSettingsMove(int dir)
{
    if(!VideoSettingsCursor() || setRows < 1)
        return;
    settingsPanel->cursor = (settingsPanel->cursor + dir + setRows) % setRows;
}

void VideoSettingsSelect()
{
    if(!VideoSettingsCursor())
        return;

    int page = setPage;
    SettingsAct(settingsPanel->cursor);

    // a list opens on its first choice, under the row that leads back
    if(VideoSettingsVisible() && setPage != page)
        settingsPanel->cursor = setPage != PAGE_MAIN && setRows > 1 ? 1 : 0;
}

// one step back: from a list to the first page, and from there shut
void VideoSettingsBack()
{
    if(!VideoSettingsVisible())
        return;
    if(setPage == PAGE_MAIN)
    {
        HideVideoSettings();
        return;
    }
    if(settingsPanel->cursor >= 0)
        settingsPanel->cursor = 0;
    ShowSettingsPage(PAGE_MAIN);
}

// the GUI thread's part: fetch the YouTube captions asked for, and show them
static void VideoSettingsFetch()
{
    int i = ytCaptionWanted;
    if(i < 0)
        return;
    ytCaptionWanted = -1;

    char file[MAXPATHLEN];
    snprintf(file, sizeof(file), "%s/captions.utf8", appPath); // ".utf8": MPlayer skips the codepage

    if(!YouTubeCaptionSave(i, file))
    {
        if(ytCaptionShown == i)
            ytCaptionShown = -1;
        return;
    }
    ytCaptionFile[i] = wiiLoadSubtitleFile(file);
}

static void VideoSettingsCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();
        if(VideoSettingsVisible())
            HideVideoSettings();
        else
        {
            HideVideoVolumeLevelBar();
            ShowSettingsPage(PAGE_MAIN);
        }
    }
}

static void VideoStopCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();
        ShutoffRumble();
        if(wiiIsPaused())
            wiiPause();
        wiiGotoGui();
    }
}

static void VideoForwardCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();
        ShutoffRumble();
        wiiFastForward();
    }
}

static void AudioProgressCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;

    double total = wiiGetTimeLength();
    double done = wiiGetTimePos();
    double percent = 0;
    double percent_2 = 0;

    if(!wiiAudioOnly())
        total = 0; // values are from a loaded video - do not show!

    if(total > 0)
        percent = done/total;

    if(b->getState() == STATE::CLICKED)
    {
        if(b->getStateChan() >= 0)
        {
/*          percent = (userInput[b->getStateChan()].wpad->ir.x - b->getLeft())/360.0;
            if(percent > 1.0) percent = 1.0;
            else if(percent < 0) percent = 0;
            done = total*percent;
            wiiSeekPos((int)done);*/

            // Figure out why above is glitchin'
            // the idea of percent_2 is to skip the progress bar
            // stuff from below and go directly to showing the current position.
            percent_2 = (userInput[b->getStateChan()].wpad->ir.x - b->getLeft())/360.0;
            if(percent_2 > 1.0) percent_2 = 1.0;
            else if(percent_2 < 0) percent_2 = 0;
            done = total*percent_2;
            wiiSeekPos((int)done);
        }
        b->resetState();
    }

    if(percent <= 0.01)
    {
        audiobarProgressLeftImg->setVisible(false);
        audiobarProgressMidImg->setTile(0);
        audiobarProgressLineImg->setVisible(false);
        audiobarProgressRightImg->setVisible(false);
    }
    else if(percent <= 0.03)
    {
        audiobarProgressLeftImg->setVisible(true);
        audiobarProgressMidImg->setTile(0);
        audiobarProgressLineImg->setPosition(8, 60);
        audiobarProgressLineImg->setVisible(true);
        audiobarProgressRightImg->setVisible(false);
    }
    else if(percent >= 0.98)
    {
        audiobarProgressLeftImg->setVisible(true);
        audiobarProgressMidImg->setTile(86);
        audiobarProgressLineImg->setVisible(false);
        audiobarProgressRightImg->setVisible(true);
    }
    else
    {
        audiobarProgressLeftImg->setVisible(true);
        int tile = 86*percent;
        audiobarProgressMidImg->setTile(tile);
        audiobarProgressLineImg->setPosition(8 + tile*4, 60);
        audiobarProgressLineImg->setVisible(true);
        audiobarProgressRightImg->setVisible(false);
    }
}

static void AudioVolumeLevelCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;

    if(b->getState() == STATE::CLICKED)
    {
        if(b->getStateChan() >= 0)
        {
            WiiSettings.volume = 100 - 100*((userInput[b->getStateChan()].wpad->ir.y-5 - b->getTop())/140.0);

            if(WiiSettings.volume > 94)
                WiiSettings.volume = 100;
            else if(WiiSettings.volume < 8)
                WiiSettings.volume = 0;

            wiiSetVolume(WiiSettings.volume);
        }
        b->resetState();
    }

    float percent = WiiSettings.volume/100.0;
    int tile = 32*percent;

    if(percent < 0.05)
    {
        audiobarVolumeLevelBottomImg->setVisible(false);
        audiobarVolumeLevelLineImg->setVisible(false);
        audiobarVolumeLevelTopImg->setVisible(false);
    }
    else if(percent > 0.95)
    {
        audiobarVolumeLevelBottomImg->setVisible(true);
        audiobarVolumeLevelLineImg->setVisible(false);
        audiobarVolumeLevelTopImg->setVisible(true);
        tile = 32;
    }
    else
    {
        audiobarVolumeLevelBottomImg->setVisible(true);
        audiobarVolumeLevelLineImg->setPosition(320, -90-tile*4);
        audiobarVolumeLevelLineImg->setVisible(true);
        audiobarVolumeLevelTopImg->setVisible(false);
    }
    audiobarVolumeLevelMidImg->setTileVertical(tile);
    audiobarVolumeLevelMidImg->setPosition(320, -90-tile*4);
}

static void ShowAudioVolumeLevelBar()
{
    audiobarVolumeLevelBtn->setVisible(true);
    audiobarVolumeLevelBtn->setState(STATE::DEFAULT);
}

static void HideAudioVolumeLevelBar()
{
    audiobarVolumeLevelBtn->setVisible(false);
    audiobarVolumeLevelBtn->setState(STATE::DISABLED);
    audiobarVolumeLevelTopImg->setVisible(false);
    audiobarVolumeLevelMidImg->setTileVertical(0);
    audiobarVolumeLevelLineImg->setVisible(false);
    audiobarVolumeLevelBottomImg->setVisible(false);
}

static void AudioVolumeCallback(void *ptr)
{
    GuiButton *b = (GuiButton *)ptr;
    if(b->getState() == STATE::CLICKED)
    {
        b->resetState();

        // show/hide volume level bar
        if(audiobarVolumeLevelBtn->isVisible())
            HideAudioVolumeLevelBar();
        else
            ShowAudioVolumeLevelBar();
    }
}

//int debug_space = 0;

static void AudioNowPlayingCallback(void *ptr)
{
    if(nowPlayingSet)
        return;

    if(!wiiAudioOnly())
    {
        if(audiobarNowPlayingBtn->isVisible())
            audiobarNowPlayingBtn->setVisible(false);
        return;
    }
    else
    {
        if((!audiobarNowPlayingBtn->isVisible() && WiiSettings.screensaverArt >= ART_FULL && !screensaverThreadHalt) ||
                menuCurrent == MENU_BROWSE_VIDEOS)
            audiobarNowPlayingBtn->setVisible(false);
        else
            audiobarNowPlayingBtn->setVisible(true);
    }

    double total = wiiGetTimeLength();


/*  ShowAreaInfo(MEM2_OTHER); // Check gui and other
                            char debug_txtmem[32];
                            sprintf(debug_txtmem, "m1(%.4f) m2(%.4f) oth(%d)",
                            ((float)((char*)SYS_GetArena1Hi()-(char*)SYS_GetArena1Lo()))/0x100000,
                            ((float)((char*)SYS_GetArena2Hi()-(char*)SYS_GetArena2Lo()))/0x100000, debug_space);
                            audiobarNowPlaying[0]->setText(debug_txtmem);
    */
    if(embedded_pic)
        thumbLoad = true;

    // Update art after 8 secs
    if(artTimer == 0)
        artTimer = gettime();
    //if((isTunein || isYggdrasil || isAnisonFM || isCVGM) && diff_sec(artTimer, gettime()) > (u32) 8) {
    if(diff_sec(artTimer, gettime()) > (u32) 8) {
        //BROWSERENTRY *loadIndex = thumbIndex;
        //streamtitle_changed = 1;
        if(isTunein || isYggdrasil || isAnisonFM || isCVGM) {
            isUpdateArt = true;
            //artTimer = 0;
        //} else if(browser.selIndex->icon == ICON_PLAY && browser.selIndex->image != NULL) {
        } else if(strstr(browser.selIndex->file, loadedFile) != NULL && browser.selIndex->image != NULL) {
            //streamtitle_changed = 1;
            //++thishow;
            //printf("how many: %d", thishow);

            if(WiiSettings.artwork && streamname[0] == 0x59 && streamname[1] == 0x67) // Yg
                        isYggdrasil = true;
                    else
                        isYggdrasil = false;
                    if(WiiSettings.artwork && browser.selIndex->tunein != NULL)
                        isTunein = true;
                    else
                        isTunein = false;
                    if(WiiSettings.artwork && streamname[0] == 0x41 && streamname[1] == 0x4E) // AN
                        isAnisonFM = true;
                    else
                        isAnisonFM = false;
                    if(WiiSettings.artwork && streamname[0] == 0x43 && streamname[1] == 0x56) // CV
                        isCVGM = true;
                    else
                        isCVGM = false;

                    // Starting point
                    if(isTunein || isAnisonFM || isYggdrasil || isCVGM) {
                    //  isUpdateArt = true;
                    //  update_art = true;
                        if(artSettingsChanged || (isYggdrasil && yggNoUpdate)) // for transactionid
                            isUpdateArt = true;
                        else
                            update_art = true;
                        artSettingsChanged = false;
                    }
        }
        //if(strncmp(loadedFile, "http:", 5) == 0) //use to limit
        artTimer = 0;
    }

    // display ICY data
    if(total <= 0.01)
    {
        if(IsHttpUrl(loadedFile))
        {
            if(streamtitle_changed)
            {
                //ShowAreaInfo(MEM2_OTHER);
                //ShowAreaInfo(MEM2_GUI);
                //char debug_txtmem[32];
                //sprintf(debug_txtmem, "%d", debug_space);
                //audiobarNowPlaying[0]->setText(debug_txtmem);

                if(streamtitle[0] != 0)
                {
                    artTimer = 0;
                    // Avoid showing art on other (not playing) entries.
                    if(strstr(browser.selIndex->file, loadedFile) != NULL && browser.selIndex->image != NULL) {

                    if(WiiSettings.artwork && streamname[0] == 0x59 && streamname[1] == 0x67) // Yg
                        isYggdrasil = true;
                    else
                        isYggdrasil = false;
                    if(WiiSettings.artwork && browser.selIndex->tunein != NULL)
                        isTunein = true;
                    else
                        isTunein = false;
                    if(WiiSettings.artwork && streamname[0] == 0x41 && streamname[1] == 0x4E) // AN
                        isAnisonFM = true;
                    else
                        isAnisonFM = false;
                    if(WiiSettings.artwork && streamname[0] == 0x43 && streamname[1] == 0x56) // CV
                        isCVGM = true;
                    else
                        isCVGM = false;

                    // Starting point
                    if(isTunein || isAnisonFM || isYggdrasil || isCVGM)
                        isUpdateArt = true;
                    }

                    char *dash = strchr(streamtitle,'-');
                    if(dash != NULL)
                    {
                        char artist[128];
                        snprintf(artist, dash-streamtitle+1, "%s", streamtitle);
                        audiobarNowPlaying[1]->setText(artist);
                        ++dash;
                        while(dash[0] == ' ') ++dash;
                        if(strlen(dash) == 0) dash = NULL;
                        audiobarNowPlaying[2]->setText(dash);
                    }
                    else
                    {
                        audiobarNowPlaying[1]->setText(streamtitle);
                        audiobarNowPlaying[2]->setText(NULL);
                    }
                }
                else
                {
                    audiobarNowPlaying[1]->setText("Internet Stream");
                    audiobarNowPlaying[2]->setText(NULL);
                }
                streamtitle_changed = 0;
            }
            if(streamname_changed)
            {
                if(streamname[0] != 0)
                    audiobarNowPlaying[3]->setText(streamname);
                else
                    audiobarNowPlaying[3]->setText(NULL);

                streamname_changed = 0;
            }
        }
        return;
    }

    if(!nowPlayingSet && total > 0)
    {
        nowPlayingSet = true;
        char *title = NULL;
        char *artist = NULL;
        char *album = NULL;
        char *year = NULL;
        int i;

        audiobarNowPlaying[2]->setText(NULL);
        audiobarNowPlaying[3]->setText(NULL);

        title=wiiGetMetaTitle();
        if(title != NULL)
        {
            for(i=strlen(title)-1; i >= 0; i--) if(title[i] == ' ') title[i] = '\0'; else break;

            if(strlen(title) > 0)
                audiobarNowPlaying[1]->setText(title);

            /*if(strlen(title) > 0)
                adjustSS = strlen(title);
            else
                adjustSS = 0;*/
        }
        if(!title || title[0] == 0)
        {
            char tmp[MAXJOLIET+1];
            char *start = strrchr(loadedFile,'/');
            if(start != NULL) // start up starting part of path
                strcpy(tmp, &start[1]);
            else
                strcpy(tmp, loadedFile);
            StripExt(tmp);
            audiobarNowPlaying[1]->setText(tmp);
        }

        artist = wiiGetMetaArtist();
        if(artist != NULL)
        {
            for(i=strlen(artist)-1; i >= 0; i--) if(artist[i] == ' ') artist[i] = '\0'; else break;

            if(strlen(artist) > 0)
                audiobarNowPlaying[2]->setText(artist);

            //show mem
        /*  char debug_txtmem[64] = {0};
            sprintf(debug_txtmem, "m1(%.4f) m2(%.4f)",
            ((float)((char*)SYS_GetArena1Hi()-(char*)SYS_GetArena1Lo()))/0x100000,
            ((float)((char*)SYS_GetArena2Hi()-(char*)SYS_GetArena2Lo()))/0x100000);
            audiobarNowPlaying[2]->setText(debug_txtmem); */
        }

        album = wiiGetMetaAlbum();
        if(album != NULL)
        {
            for(i=strlen(album)-1; i >= 0; i--) if(album[i] == ' ') album[i] = '\0'; else break;
        }

        year = wiiGetMetaYear();
        if(year != NULL)
        {
            for(i=strlen(year)-1; i >= 0; i--) if(year[i] == ' ') year[i] = '\0'; else break;
        }

        if(album && strlen(album) > 0 && year && strlen(year) > 0)
        {
            char *txt=(char*)mem2_malloc(sizeof(char)*1024, MEM2_GUI);

            if(txt)
            {
                sprintf(txt, "%s (%s)", album, year);
                audiobarNowPlaying[3]->setText(txt);
                mem2_free(txt, MEM2_GUI);
            }
        }
        else if(album && strlen(album) > 0)
        {
            audiobarNowPlaying[3]->setText(album);
        }
        else if(year && strlen(year) > 0)
        {
            audiobarNowPlaying[3]->setText(year);
        }

        if(year) free(year);
        if(album) free(album);
        if(artist) free(artist);
        if(title) free(title);
    }
}

static void SetupGui()
{
    static bool guiSetup = false;

    if(guiSetup)
        return;

    // pointers

    pointer = new GuiImageData(player1_point_png);

    // triggers

    trigA = new GuiTrigger;
    trigA->setSimpleTrigger(-1, WPAD_BUTTON_A | WPAD_CLASSIC_BUTTON_A, PAD_BUTTON_A, CTR_BUTTON_A);

    trigHeldA = new GuiTrigger;
    trigHeldA->setHeldTrigger(-1, WPAD_BUTTON_A | WPAD_CLASSIC_BUTTON_A, PAD_BUTTON_A, CTR_BUTTON_A);

    trigB = new GuiTrigger;
    trigB->setButtonOnlyTrigger(-1, WPAD_BUTTON_B | WPAD_CLASSIC_BUTTON_B, PAD_BUTTON_B, CTR_BUTTON_B);

    trigLeft = new GuiTrigger;
    trigLeft->setButtonOnlyTrigger(-1, WPAD_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_LEFT, PAD_BUTTON_LEFT, CTR_BUTTON_LEFT);

    trigRight = new GuiTrigger;
    trigRight->setButtonOnlyTrigger(-1, WPAD_BUTTON_RIGHT | WPAD_CLASSIC_BUTTON_RIGHT, PAD_BUTTON_RIGHT, CTR_BUTTON_RIGHT);

    trigUp = new GuiTrigger;
    trigUp->setButtonOnlyTrigger(-1, WPAD_BUTTON_UP | WPAD_CLASSIC_BUTTON_UP, PAD_BUTTON_UP, CTR_BUTTON_UP);

    trigDown = new GuiTrigger;
    trigDown->setButtonOnlyTrigger(-1, WPAD_BUTTON_DOWN | WPAD_CLASSIC_BUTTON_DOWN, PAD_BUTTON_DOWN, CTR_BUTTON_DOWN);

    trigPlus = new GuiTrigger;
    trigPlus->setButtonOnlyTrigger(-1, WPAD_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_PLUS, PAD_BUTTON_Y, CTR_BUTTON_Y);

    trigMinus = new GuiTrigger;
    trigMinus->setButtonOnlyTrigger(-1, WPAD_BUTTON_MINUS | WPAD_CLASSIC_BUTTON_MINUS, PAD_BUTTON_X, CTR_BUTTON_X);

    // images
    throbber = new GuiImageData(throbber_png);
    progressLeft = new GuiImageData(progressbar_left_png);
    progressMid = new GuiImageData(progressbar_mid_png);
    // The right end is the left end mirrored, and the volume bar is the
    // progress bar turned upright
    progressRight = new GuiImageData(progressbar_left_png);
    progressRight->setTurn(0, true);
    // One image holds the two ends of an empty bar, at any length
    progressEmpty = new GuiImageData(progressbar_empty_png);
    progressEmpty->setStretch(360, 16, 8);
    progressLongEmpty = new GuiImageData(progressbar_empty_png);
    progressLongEmpty->setStretch(560, 16, 8);
    progressLine = new GuiImageData(progressbar_line_png);
    volumeTop = new GuiImageData(progressbar_left_png);
    volumeTop->setTurn(1);
    volumeMid = new GuiImageData(progressbar_mid_png);
    volumeMid->setTurn(1);
    volumeBottom = new GuiImageData(progressbar_left_png);
    volumeBottom->setTurn(1, true);
    volumeEmpty = new GuiImageData(volume_empty_png);
    volumeEmpty->setStretch(16, 140, 0, 8);
    volumeLine = new GuiImageData(progressbar_line_png);
    volumeLine->setTurn(1);

    navDivider = new GuiImageData(nav_divider_png, nav_divider_png_size);
    btnBottom = new GuiImageData(button_bottom_png, button_bottom_png_size);
    btnBottom->setStretch(768, 72); // the bar is a strip, the same all the way across
    btnBottomOver = new GuiImageData(button_bottom_over_png, button_bottom_over_png_size);
    btnBottomOver->setStretch(768, 72);
    arrowRightSmall = new GuiImageData(arrow_right_small_png, arrow_right_small_png_size);
    // The dialog button's image holds its two round ends and a short middle.
    // The plain button is the highlighted one drawn darker
    btnOutline = new GuiImageData(button_over_png);
    btnOutline->setStretch(232, 44, 24);
    btnOutline->setShade(194);
    btnOutlineOver = new GuiImageData(button_over_png);
    btnOutlineOver->setStretch(232, 44, 24);

    // When using 854x screenwidth, this becomes garbled.
    disabled = new GuiImage(768,screenheight,(PixelColor){0, 0, 0, 100});
    if(screenwidth > 640)
        disabled->setScaleX(1.112f);
    actionbarLeft = new GuiImageData(actionbar_left_png);
    actionbarMid = new GuiImageData(actionbar_mid_png);
    actionbarRight = new GuiImageData(actionbar_left_png);
    actionbarRight->setTurn(0, true);
    actionbarBackward = new GuiImageData(actionbar_backward_png);
    actionbarPause = new GuiImageData(actionbar_pause_png);
    actionbarStop = new GuiImageData(actionbar_stop_png);
    actionbarSettings = new GuiImageData(actionbar_settings_png);
    actionbarPlay = new GuiImageData(actionbar_play_png);
    actionbarForward = new GuiImageData(actionbar_backward_png);
    actionbarForward->setTurn(0, true);
    actionbarRotate = new  GuiImageData(actionbar_continuous_png);
    actionbarSingle = new GuiImageData(actionbar_single_png);
    actionbarContinuous = new GuiImageData(actionbar_continuous_png);
    actionbarShuffle = new GuiImageData(actionbar_shuffle_png);
    actionbarLoop = new GuiImageData(actionbar_loop_png);
    actionbarClose = new GuiImageData(actionbar_close_png);
    actionbarPlaylist = new GuiImageData(actionbar_playlist_png);
    actionbarVolume = new GuiImageData(actionbar_volume_png);
    actionbarThrough = new GuiImageData(actionbar_single_png);
    actionbarThrough->setTurn(1);

    // video bar

    videobarLeftImg = new GuiImage(actionbarLeft);
    videobarMidImg = new GuiImage(actionbarMid);
    videobarMidImg->setPosition(40, 0);
    videobarMidImg->setTile(24); // 20x24 = 480
    videobarRightImg = new GuiImage(actionbarRight);
    videobarRightImg->setPosition(520, 0);

    videobarProgressImg = new GuiImage(progressLongEmpty);
    videobarProgressLeftImg = new GuiImage(progressLeft);
    videobarProgressLeftImg->setPosition(0, 60);
    videobarProgressLeftImg->setVisible(false);
    videobarProgressMidImg = new GuiImage(progressMid);
    videobarProgressMidImg->setPosition(8, 60);
    videobarProgressMidImg->setTile(0);
    videobarProgressLineImg = new GuiImage(progressLine);
    videobarProgressLineImg->setPosition(8, 60);
    videobarProgressRightImg = new GuiImage(progressRight);
    videobarProgressRightImg->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    videobarProgressRightImg->setPosition(0, 60);
    videobarProgressRightImg->setVisible(false);
    videobarVolumeImg = new GuiImage(actionbarVolume);
    videobarVolumeImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    videobarBackwardImg = new GuiImage(actionbarBackward);
    videobarBackwardImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    videobarPauseImg = new GuiImage(actionbarPause);
    videobarPauseImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    videobarForwardImg = new GuiImage(actionbarForward);
    videobarForwardImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    videobarStopImg = new GuiImage(actionbarStop);
    videobarStopImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

    videobarVolumeLevelImg = new GuiImage(volumeEmpty);
    videobarVolumeLevelImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    videobarVolumeLevelTopImg = new GuiImage(volumeTop);
    videobarVolumeLevelTopImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    videobarVolumeLevelTopImg->setPosition(20, -220);
    videobarVolumeLevelTopImg->setVisible(false);
    videobarVolumeLevelMidImg = new GuiImage(volumeMid);
    videobarVolumeLevelMidImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    videobarVolumeLevelMidImg->setTileVertical(0);
    videobarVolumeLevelLineImg = new GuiImage(volumeLine);
    videobarVolumeLevelLineImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    videobarVolumeLevelLineImg->setPosition(20, 0);
    videobarVolumeLevelLineImg->setVisible(false);
    videobarVolumeLevelBottomImg = new GuiImage(volumeBottom);
    videobarVolumeLevelBottomImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    videobarVolumeLevelBottomImg->setPosition(20, -90);
    videobarVolumeLevelBottomImg->setVisible(false);

    videobarVolumeTip = new GuiTooltip("Volume");
    videobarBackwardTip = new GuiTooltip("Skip Backward");
    videobarPauseTip = new GuiTooltip("Pause");
    videobarForwardTip = new GuiTooltip("Skip Forward");

    videobarProgressBtn = new GuiButton(videobarProgressImg->getWidth(), videobarProgressImg->getHeight());
    videobarProgressBtn->setImage(videobarProgressImg);
    videobarProgressBtn->setPosition(0, 60);
    videobarProgressBtn->setTrigger(trigA);
    videobarProgressBtn->setSelectable(false);
    videobarProgressBtn->setUpdateCallback(VideoProgressCallback);

    videobarVolumeLevelBtn = new GuiButton(videobarVolumeLevelImg->getWidth(), videobarVolumeLevelImg->getHeight());
    videobarVolumeLevelBtn->setImage(videobarVolumeLevelImg);
    videobarVolumeLevelBtn->setPosition(20, -90);
    videobarVolumeLevelBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    videobarVolumeLevelBtn->setTrigger(trigA);
    videobarVolumeLevelBtn->setSelectable(false);
    videobarVolumeLevelBtn->setVisible(false);
    videobarVolumeLevelBtn->setState(STATE::DISABLED);
    videobarVolumeLevelBtn->setUpdateCallback(VideoVolumeLevelCallback);

    videobarVolumeBtn = new GuiButton(40, 40);
    videobarVolumeBtn->setPosition(10, 4);
    videobarVolumeBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videobarVolumeBtn->setImage(videobarVolumeImg);
    //videobarVolumeBtn->setTooltip(videobarVolumeTip);
    videobarVolumeBtn->setTrigger(trigA);
    videobarVolumeBtn->setSelectable(false);
    videobarVolumeBtn->setUpdateCallback(VideoVolumeCallback);
    videobarVolumeBtn->setEffectGrow();

    videobarBackwardBtn = new GuiButton(40, 40);
    videobarBackwardBtn->setPosition(-120, 4);
    videobarBackwardBtn->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    videobarBackwardBtn->setImage(videobarBackwardImg);
    //videobarBackwardBtn->setTooltip(videobarBackwardTip);
    videobarBackwardBtn->setTrigger(trigA);
    videobarBackwardBtn->setSelectable(false);
    videobarBackwardBtn->setUpdateCallback(VideoBackwardCallback);
    videobarBackwardBtn->setEffectGrow();

    videobarSettingsImg = new GuiImage(actionbarSettings);
    videobarSettingsImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    videobarSettingsBtn = new GuiButton(40, 40);
    videobarSettingsBtn->setPosition(70, 4); // 60 from the volume, as the others are spaced
    videobarSettingsBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videobarSettingsBtn->setImage(videobarSettingsImg);
    videobarSettingsBtn->setTrigger(trigA);
    videobarSettingsBtn->setSelectable(false);
    videobarSettingsBtn->setUpdateCallback(VideoSettingsCallback);
    videobarSettingsBtn->setEffectGrow();

    settingsPanel = new SettingsPanel;
    settingsPanel->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    settingsPanel->setPosition(20, -84); // just above the bar
    settingsPanel->cursor = -1;
    for(int i = 0; i < SET_ROWS; i++)
    {
        settingsPanel->label[i] = new GuiText(NULL, 18, (PixelColor){255, 255, 255, 255});
        settingsPanel->label[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
        settingsPanel->label[i]->setPosition(12, 0);
        settingsPanel->label[i]->setMaxWidth(SET_W - 24);
        settingsPanel->value[i] = new GuiText(NULL, 18, (PixelColor){190, 190, 195, 255});
        settingsPanel->value[i]->setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
        settingsPanel->value[i]->setPosition(-12, 0);
        settingsPanel->value[i]->setMaxWidth(SET_W - 160); // past the longest label
        settingsPanel->row[i] = new GuiButton(SET_W, SET_ROW_H);
        settingsPanel->row[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
        settingsPanel->row[i]->setPosition(0, 4 + i * SET_ROW_H);
        settingsPanel->row[i]->setLabel(settingsPanel->label[i], 0);
        settingsPanel->row[i]->setLabel(settingsPanel->value[i], 1);
        settingsPanel->row[i]->setTrigger(trigA);
        settingsPanel->row[i]->setSelectable(false);
        settingsPanel->append(settingsPanel->row[i]);
    }
    HideVideoSettings();

    videobarStopBtn = new GuiButton(40, 40);
    videobarStopBtn->setPosition(-60, 4);
    videobarStopBtn->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    videobarStopBtn->setImage(videobarStopImg);
    videobarStopBtn->setTrigger(trigA);
    videobarStopBtn->setSelectable(false);
    videobarStopBtn->setUpdateCallback(VideoStopCallback);
    videobarStopBtn->setEffectGrow();

    videobarPauseBtn = new GuiButton(40, 40);
    videobarPauseBtn->setPosition(0, 4);
    videobarPauseBtn->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    videobarPauseBtn->setImage(videobarPauseImg);
    //videobarPauseBtn->setTooltip(videobarPauseTip);
    videobarPauseBtn->setTrigger(trigA);
    videobarPauseBtn->setSelectable(false);
    videobarPauseBtn->setUpdateCallback(VideoPauseCallback);
    videobarPauseBtn->setEffectGrow();

    videobarForwardBtn = new GuiButton(40, 40);
    videobarForwardBtn->setPosition(60, 4);
    videobarForwardBtn->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    videobarForwardBtn->setImage(videobarForwardImg);
    //videobarForwardBtn->setTooltip(videobarForwardTip);
    videobarForwardBtn->setTrigger(trigA);
    videobarForwardBtn->setSelectable(false);
    videobarForwardBtn->setUpdateCallback(VideoForwardCallback);
    videobarForwardBtn->setEffectGrow();

    videobarTime = new GuiText(NULL, 16, (PixelColor){255, 255, 255, 255});
    videobarTime->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    videobarTime->setPosition(-20, 14);

    videobarDropped = new GuiText(NULL, 16, (PixelColor){255, 255, 255, 255});
    videobarDropped->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videobarDropped->setPosition(50, 12);

    videobarMemory = new GuiText(NULL, 14, (PixelColor){255, 255, 255, 255});
    videobarMemory->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videobarMemory->setPosition(50, 0);

    videobarFPS = new GuiText(NULL, 14, (PixelColor){255, 255, 255, 255});
    videobarFPS->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videobarFPS->setPosition(50, 28);

    videobar = new GuiWindow(560, 80);

    videobar->append(videobarLeftImg);
    videobar->append(videobarMidImg);
    videobar->append(videobarRightImg);
    videobar->append(videobarProgressBtn);
    videobar->append(videobarProgressLeftImg);
    videobar->append(videobarProgressMidImg);
    videobar->append(videobarProgressLineImg);
    videobar->append(videobarProgressRightImg);
    videobar->append(videobarVolumeBtn);
    videobar->append(videobarVolumeLevelBtn);
    videobar->append(videobarVolumeLevelTopImg);
    videobar->append(videobarVolumeLevelMidImg);
    videobar->append(videobarVolumeLevelLineImg);
    videobar->append(videobarVolumeLevelBottomImg);
    videobar->append(videobarSettingsBtn);
    videobar->append(videobarStopBtn);
    videobar->append(videobarBackwardBtn);
    videobar->append(videobarPauseBtn);
    videobar->append(videobarForwardBtn);
    videobar->append(videobarTime);
    videobar->append(videobarDropped);
    videobar->append(videobarMemory);
    videobar->append(videobarFPS);
    videobar->append(settingsPanel);

    videobar->setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    videobar->setPosition(0, -30);

    // audio bar

    audiobarLeftImg = new GuiImage(actionbarLeft);
    audiobarMidImg = new GuiImage(actionbarMid);
    audiobarMidImg->setPosition(40, 0);
    audiobarMidImg->setTile(14); // 20x14 = 280
    audiobarRightImg = new GuiImage(actionbarRight);
    audiobarRightImg->setPosition(320, 0);

    audiobarProgressImg = new GuiImage(progressEmpty);
    audiobarProgressLeftImg = new GuiImage(progressLeft);
    audiobarProgressLeftImg->setPosition(0, 60);
    audiobarProgressLeftImg->setVisible(false);
    audiobarProgressMidImg = new GuiImage(progressMid);
    audiobarProgressMidImg->setPosition(8, 60);
    audiobarProgressMidImg->setTile(0);
    audiobarProgressLineImg = new GuiImage(progressLine);
    audiobarProgressLineImg->setPosition(12, 60);
    audiobarProgressLineImg->setVisible(false);
    audiobarProgressRightImg = new GuiImage(progressRight);
    audiobarProgressRightImg->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    audiobarProgressRightImg->setPosition(0, 60);
    audiobarProgressRightImg->setVisible(false);
    audiobarPlaylistImg = new GuiImage(actionbarPlaylist);
    audiobarPlaylistImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarBackwardImg = new GuiImage(actionbarBackward);
    audiobarBackwardImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarPauseImg = new GuiImage(actionbarPlay);
    audiobarPauseImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarForwardImg = new GuiImage(actionbarForward);
    audiobarForwardImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarModeImg = new GuiImage;
    audiobarModeImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarVolumeImg = new GuiImage(actionbarVolume);
    audiobarVolumeImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
    audiobarVolumeLevelImg = new GuiImage(volumeEmpty);
    audiobarVolumeLevelImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    audiobarVolumeLevelTopImg = new GuiImage(volumeTop);
    audiobarVolumeLevelTopImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    audiobarVolumeLevelTopImg->setPosition(320, -220);
    audiobarVolumeLevelTopImg->setVisible(false);
    audiobarVolumeLevelMidImg = new GuiImage(volumeMid);
    audiobarVolumeLevelMidImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    audiobarVolumeLevelMidImg->setTileVertical(0);
    audiobarVolumeLevelLineImg = new GuiImage(volumeLine);
    audiobarVolumeLevelLineImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    audiobarVolumeLevelLineImg->setPosition(320, 0);
    audiobarVolumeLevelLineImg->setVisible(false);
    audiobarVolumeLevelBottomImg = new GuiImage(volumeBottom);
    audiobarVolumeLevelBottomImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    audiobarVolumeLevelBottomImg->setPosition(320, -90);
    audiobarVolumeLevelBottomImg->setVisible(false);

    audiobarPlaylistTip = new GuiTooltip("Playlist");
    audiobarBackwardTip = new GuiTooltip("Restart");
    audiobarPauseTip = new GuiTooltip("Play");
    audiobarForwardTip = new GuiTooltip("Next");
    audiobarModeTip = new GuiTooltip("Single Play");
    audiobarVolumeTip = new GuiTooltip("Volume");

    UpdateAudiobarModeBtn();

    audiobarProgressBtn = new GuiButton(audiobarProgressImg->getWidth(), audiobarProgressImg->getHeight());
    audiobarProgressBtn->setImage(audiobarProgressImg);
    audiobarProgressBtn->setPosition(0, 60);
    audiobarProgressBtn->setTrigger(trigA);
    audiobarProgressBtn->setSelectable(false);
    audiobarProgressBtn->setState(STATE::DISABLED);
    audiobarProgressBtn->setAlpha(128);
    audiobarProgressBtn->setUpdateCallback(AudioProgressCallback);

    audiobarPlaylistBtn = new GuiButton(40, 40);
    audiobarPlaylistBtn->setPosition(10, 4);
    audiobarPlaylistBtn->setImage(audiobarPlaylistImg);
    audiobarPlaylistBtn->setTooltip(audiobarPlaylistTip);
    audiobarPlaylistBtn->setTrigger(trigA);
    audiobarPlaylistBtn->setEffectGrow();

    audiobarBackwardBtn = new GuiButton(40, 40);
    audiobarBackwardBtn->setPosition(70, 4);
    audiobarBackwardBtn->setImage(audiobarBackwardImg);
    audiobarBackwardBtn->setTooltip(audiobarBackwardTip);
    audiobarBackwardBtn->setTrigger(trigA);
    audiobarBackwardBtn->setEffectGrow();
    audiobarBackwardBtn->setState(STATE::DISABLED);
    audiobarBackwardBtn->setAlpha(128);

    audiobarPauseBtn = new GuiButton(40, 40);
    audiobarPauseBtn->setPosition(130, 4);
    audiobarPauseBtn->setImage(audiobarPauseImg);
    audiobarPauseBtn->setTooltip(audiobarPauseTip);
    audiobarPauseTip->setPosition(-1, 0);
    audiobarPauseBtn->setTrigger(trigA);
    audiobarPauseBtn->setEffectGrow();
    audiobarPauseBtn->setState(STATE::DISABLED);
    audiobarPauseBtn->setAlpha(128);

    audiobarForwardBtn = new GuiButton(40, 40);
    audiobarForwardBtn->setPosition(190, 4);
    audiobarForwardBtn->setImage(audiobarForwardImg);
    audiobarForwardBtn->setTooltip(audiobarForwardTip);
    audiobarForwardTip->setPosition(-1, 0);
    audiobarForwardBtn->setTrigger(trigA);
    audiobarForwardBtn->setEffectGrow();
    audiobarForwardBtn->setState(STATE::DISABLED);
    audiobarForwardBtn->setAlpha(128);

    audiobarModeBtn = new GuiButton(40, 40);
    audiobarModeBtn->setPosition(250, 4);
    audiobarModeBtn->setImage(audiobarModeImg);
    audiobarModeBtn->setTooltip(audiobarModeTip);
    audiobarModeTip->setPosition(-1, 0);
    audiobarModeBtn->setTrigger(trigA);
    audiobarModeBtn->setEffectGrow();

    audiobarVolumeLevelBtn = new GuiButton(audiobarVolumeLevelImg->getWidth(), audiobarVolumeLevelImg->getHeight());
    audiobarVolumeLevelBtn->setImage(audiobarVolumeLevelImg);
    audiobarVolumeLevelBtn->setPosition(320, -90);
    audiobarVolumeLevelBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
    audiobarVolumeLevelBtn->setTrigger(trigA);
    audiobarVolumeLevelBtn->setSelectable(false);
    audiobarVolumeLevelBtn->setVisible(false);
    audiobarVolumeLevelBtn->setState(STATE::DISABLED);
    audiobarVolumeLevelBtn->setUpdateCallback(AudioVolumeLevelCallback);

    audiobarVolumeBtn = new GuiButton(40, 40);
    audiobarVolumeBtn->setPosition(310, 4);
    audiobarVolumeBtn->setImage(audiobarVolumeImg);
    audiobarVolumeBtn->setTooltip(audiobarVolumeTip);
    audiobarVolumeTip->setPosition(-1, 0);
    audiobarVolumeBtn->setTrigger(trigA);
    audiobarVolumeBtn->setUpdateCallback(AudioVolumeCallback);
    audiobarVolumeBtn->setEffectGrow();

    audiobarNowPlaying[0] = new GuiText("now playing", 16, (PixelColor){160, 160, 160, 255});
    audiobarNowPlaying[0]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    audiobarNowPlaying[0]->setPosition(10, 0);

    for(int i=1; i < 4; i++)
    {
        audiobarNowPlaying[i] = new GuiText(NULL, 16, (PixelColor){255, 255, 255, 255});
        audiobarNowPlaying[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
        audiobarNowPlaying[i]->setPosition(10, 20*i);
        audiobarNowPlaying[i]->setMaxWidth(screenwidth-460);
    }

    audiobarNowPlayingBtn = new GuiButton(screenwidth-460, 80);
    audiobarNowPlayingBtn->setLabel(audiobarNowPlaying[0], 0);
    audiobarNowPlayingBtn->setLabel(audiobarNowPlaying[1], 1);
    audiobarNowPlayingBtn->setLabel(audiobarNowPlaying[2], 2);
    audiobarNowPlayingBtn->setLabel(audiobarNowPlaying[3], 3);
    audiobarNowPlayingBtn->setSelectable(false);
    audiobarNowPlayingBtn->setClickable(false);
    audiobarNowPlayingBtn->setUpdateCallback(AudioNowPlayingCallback);
    audiobarNowPlayingBtn->setVisible(false);

    audiobar2 = new GuiWindow(360, 80);
    audiobar2->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);

    audiobar2->append(audiobarLeftImg);
    audiobar2->append(audiobarMidImg);
    audiobar2->append(audiobarRightImg);
    audiobar2->append(audiobarProgressBtn);
    audiobar2->append(audiobarProgressLeftImg);
    audiobar2->append(audiobarProgressMidImg);
    audiobar2->append(audiobarProgressLineImg);
    audiobar2->append(audiobarProgressRightImg);
    audiobar2->append(audiobarPlaylistBtn);
    audiobar2->append(audiobarBackwardBtn);
    audiobar2->append(audiobarPauseBtn);
    audiobar2->append(audiobarForwardBtn);
    audiobar2->append(audiobarModeBtn);
    audiobar2->append(audiobarVolumeBtn);
    audiobar2->append(audiobarVolumeLevelBtn);
    audiobar2->append(audiobarVolumeLevelTopImg);
    audiobar2->append(audiobarVolumeLevelMidImg);
    audiobar2->append(audiobarVolumeLevelLineImg);
    audiobar2->append(audiobarVolumeLevelBottomImg);

    audiobar = new GuiWindow(screenwidth-90, 80);
    audiobar->setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
    audiobar->setPosition(0, -30);
    audiobar->append(audiobar2);

    audiobar->append(audiobarNowPlayingBtn);

    statusText = new GuiText(NULL, 24, (PixelColor){255, 255, 255, 255});
    statusText->setVisible(false);

    // setup menu window
    menuWindow = new GuiWindow(screenwidth, screenheight);

    bgImg = new ThemeBackground(bg_sparkle_png);
    bgImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    bgImg->setAlpha(200);

    navDividerImg = new GuiImage (navDivider);
    navDividerImg->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    if(screenwidth > 640)
        navDividerImg->setScaleX(1.112f);
    navDividerImg->setPosition(0, 85);

    //for dolphin
    //sprintf(curTheme, "%s", "red");

    themeFromArgument = curTheme[0] != 0;
    ChangeTheme();

    menuWindow->append(bgImg);
    menuWindow->append(navDividerImg);

    logoBtnTip = new GuiTooltip ("Credits");
    logo = new GuiImageData (logo_png);
    logoBtnImg = new GuiImage (logo);
    logoBtn = new GuiButton(logo->getWidth(), logo->getHeight());
    logoBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    logoBtn->setPosition(-47, 40);
//  logoBtnTip->setPosition(-8, -28);
    logoBtn->setImage(logoBtnImg);
    logoBtn->setTrigger(trigA);
    logoBtn->setSelectable(false);
//  logoBtn->setTooltip(logoBtnTip);
    logoBtn->setUpdateCallback(DisplayCredits);
    menuWindow->append(logoBtn);

    navHighlight = new GuiImageData (nav_highlight_png);

    // The logo lights up as the tabs beside it do: it grows under the
    // pointer, and their glow shows under it, stretched to its width
    logoBtnHighlightImg = new GuiImage(navHighlight);
    logoBtnHighlightImg->setStretch(logo->getWidth() + 36, navHighlight->getHeight(), 30);
    logoBtnHighlightImg->setPosition(-18, logo->getHeight() - 18);
    logoBtnHighlightImg->setAlpha(128);
    logoBtn->setIconOver(logoBtnHighlightImg);
    logoBtn->setEffectGrow();
    videosOn = new GuiImageData (nav_videos_on_png);
    musicOn = new GuiImageData (nav_music_on_png);
    dvdOn = new GuiImageData (nav_dvd_on_png);
    onlineOn = new GuiImageData (nav_onlinemedia_on_png);
    settingsOn = new GuiImageData (nav_settings_on_png);

    videosBtnTip = new GuiTooltip ("Videos");
    videosBtnImg = new GuiImage(videosOn);
    videosBtnImg->setAlpha(NAV_PLAIN_ALPHA);
    videosBtnOnImg = new GuiImage(videosOn);
    videosBtnOverImg = new GuiImage (videosOn);
    videosBtnOverImg->setAlpha(NAV_OVER_ALPHA);
    videosBtnHighlightImg = new GuiImage (navHighlight);
    videosBtnHighlightImg->setPosition(-20, 30);
    videosBtnHighlightImg->setAlpha(128);
    videosBtn = new GuiButton(videosBtnImg->getWidth(), videosBtnImg->getHeight());
    videosBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    videosBtn->setPosition(45, 30);
    videosBtnTip->setPosition(2, 0); //fixes misalignment in anamorphic mode
    videosBtn->setTooltip(videosBtnTip);
    videosBtn->setImage(videosBtnImg);
    videosBtn->setImageOver(videosBtnOverImg);
    videosBtn->setIconOver(videosBtnHighlightImg);
    videosBtn->setTrigger(trigA);
    videosBtn->setSelectable(false);
    videosBtn->setEffectGrow();
    videosBtn->setUpdateCallback(ChangeMenuVideos);

    musicBtnTip = new GuiTooltip ("Music");
    musicBtnImg = new GuiImage(musicOn);
    musicBtnImg->setAlpha(NAV_PLAIN_ALPHA);
    musicBtnOnImg = new GuiImage(musicOn);
    musicBtnOverImg = new GuiImage (musicOn);
    musicBtnOverImg->setAlpha(NAV_OVER_ALPHA);
    musicBtnHighlightImg = new GuiImage (navHighlight);
    musicBtnHighlightImg->setPosition(-20, 30);
    musicBtnHighlightImg->setAlpha(128);
    musicBtn = new GuiButton(musicBtnImg->getWidth(), musicBtnImg->getHeight());
    musicBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    musicBtn->setPosition(100, 30);
    musicBtn->setTooltip(musicBtnTip);
    musicBtn->setImage(musicBtnImg);
    musicBtn->setImageOver(musicBtnOverImg);
    musicBtn->setIconOver(musicBtnHighlightImg);
    musicBtn->setTrigger(trigA);
    musicBtn->setSelectable(false);
    musicBtn->setEffectGrow();
    musicBtn->setUpdateCallback(ChangeMenuMusic);

    dvdBtnTip = new GuiTooltip ("DVD");
    dvdBtnImg = new GuiImage(dvdOn);
    dvdBtnImg->setAlpha(NAV_PLAIN_ALPHA);
    dvdBtnOnImg = new GuiImage(dvdOn);
    dvdBtnOverImg = new GuiImage (dvdOn);
    dvdBtnOverImg->setAlpha(NAV_OVER_ALPHA);
    dvdBtnHighlightImg = new GuiImage (navHighlight);
    dvdBtnHighlightImg->setPosition(-20, 30);
    dvdBtnHighlightImg->setAlpha(128);
    dvdBtn = new GuiButton(dvdBtnImg->getWidth(), dvdBtnImg->getHeight());
    dvdBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    dvdBtn->setPosition(155, 30);
    dvdBtn->setTooltip(dvdBtnTip);
    dvdBtn->setImage(dvdBtnImg);
    dvdBtn->setImageOver(dvdBtnOverImg);
    dvdBtn->setIconOver(dvdBtnHighlightImg);
    dvdBtn->setTrigger(trigA);
    dvdBtn->setSelectable(false);
    dvdBtn->setEffectGrow();
    dvdBtn->setUpdateCallback(ChangeMenuDVD);

    onlineBtnTip = new GuiTooltip ("Online Media");
    onlineBtnImg = new GuiImage(onlineOn);
    onlineBtnImg->setAlpha(NAV_PLAIN_ALPHA);
    onlineBtnOnImg = new GuiImage(onlineOn);
    onlineBtnOverImg = new GuiImage (onlineOn);
    onlineBtnOverImg->setAlpha(NAV_OVER_ALPHA);
    onlineBtnHighlightImg = new GuiImage (navHighlight);
    onlineBtnHighlightImg->setPosition(-20, 30);
    onlineBtnHighlightImg->setAlpha(128);
    onlineBtn = new GuiButton(onlineBtnImg->getWidth(), onlineBtnImg->getHeight());
    onlineBtn->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
    onlineBtn->setPosition(210, 30);
    onlineBtnTip->setPosition(1, 0); //fixes misalignment in anamorphic mode
    if(screenwidth > 640)
        onlineBtnTip->setPosition(4, 0); //same
    onlineBtn->setTooltip(onlineBtnTip);
    onlineBtn->setImage(onlineBtnImg);
    onlineBtn->setImageOver(onlineBtnOverImg);
    onlineBtn->setIconOver(onlineBtnHighlightImg);
    onlineBtn->setTrigger(trigA);
    onlineBtn->setSelectable(false);
    onlineBtn->setEffectGrow();
    onlineBtn->setUpdateCallback(ChangeMenuOnline);

    settingsBtnTip = new GuiTooltip ("Settings");
    settingsBtnImg = new GuiImage(settingsOn);
    settingsBtnImg->setAlpha(NAV_PLAIN_ALPHA);
    settingsBtnOnImg = new GuiImage(settingsOn);
    settingsBtnOverImg = new GuiImage (settingsOn);
    settingsBtnOverImg->setAlpha(NAV_OVER_ALPHA);
    settingsBtnHighlightImg = new GuiImage (navHighlight);
    settingsBtnHighlightImg->setPosition(-20, 30);
    settingsBtnHighlightImg->setAlpha(128);
    settingsBtn = new GuiButton(settingsBtnImg->getWidth(), settingsBtnImg->getHeight());
    settingsBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    settingsBtn->setPosition(-215, 30);
    settingsBtnTip->setPosition(-17, 0); //fixes misalignment in anamorphic mode
    settingsBtn->setImage(settingsBtnImg);
    settingsBtn->setImageOver(settingsBtnOverImg);
    settingsBtn->setIconOver(settingsBtnHighlightImg);
    settingsBtn->setTooltip(settingsBtnTip);
    settingsBtn->setTrigger(trigA);
    settingsBtn->setSelectable(false);
    settingsBtn->setEffectGrow();
    settingsBtn->setUpdateCallback(ChangeMenuSettings);

    menuWindow->append(videosBtn);
    menuWindow->append(musicBtn);
    menuWindow->append(dvdBtn);
    menuWindow->append(onlineBtn);
    menuWindow->append(settingsBtn);

    // setup MPlayer window
    mplayerWindow = new GuiWindow(screenwidth, screenheight);
    mplayerWindow->append(videobar);
    mplayerWindow->append(statusText);

    guiSetup = true;
}

static void StartGuiThreads()
{
    showProgress = 0;
    guiHalt = 1;
    progressThreadHalt = 1;
    screensaverThreadHalt = 1;
    creditsThreadHalt = 1;

    LWP_CreateThread (&guithread, GuiThread, NULL, guistack, GSTACK, 60);
    LWP_CreateThread (&progressthread, ProgressThread, NULL, progressstack, GUITH_STACK, 60);
    LWP_CreateThread (&screensaverthread, ScreensaverThread, NULL, screensaverstack, GUITH_STACK, 60);
    LWP_CreateThread (&creditsthread, CreditsThread, NULL, creditsstack, GUITH_STACK, 60);
}

static void StopGuiThreads()
{
    showProgress = 0;
    progressThreadHalt = 2;

    if(progressthread != LWP_THREAD_NULL)
    {
        if(LWP_ThreadIsSuspended(progressthread))
            LWP_ResumeThread (progressthread);

        // wait for thread to finish
        LWP_JoinThread(progressthread, NULL);
        progressthread = LWP_THREAD_NULL;
    }

    screensaverThreadHalt = 2;

    if(screensaverthread != LWP_THREAD_NULL)
    {
        while(!LWP_ThreadIsSuspended(screensaverthread))
            usleep(THREAD_SLEEP);

        LWP_ResumeThread (screensaverthread);

        // wait for thread to finish
        LWP_JoinThread(screensaverthread, NULL);
        screensaverthread = LWP_THREAD_NULL;
    }

    creditsThreadHalt = 2;

    if(creditsthread != LWP_THREAD_NULL)
    {
        while(!LWP_ThreadIsSuspended(creditsthread))
            usleep(THREAD_SLEEP);

        LWP_ResumeThread (creditsthread);

        // wait for thread to finish
        LWP_JoinThread(creditsthread, NULL);
        creditsthread = LWP_THREAD_NULL;
    }

    guiHalt = 2;

    if(guithread != LWP_THREAD_NULL)
    {
        if(LWP_ThreadIsSuspended(guithread))
            LWP_ResumeThread (guithread);

        // wait for thread to finish
        LWP_JoinThread(guithread, NULL);
        guithread = LWP_THREAD_NULL;
    }
}

/****************************************************************************
 * Menu
 ***************************************************************************/

void WiiMenu()
{
    static bool firstboot = true;
    menuMode = 0; // switch to normal GUI mode
    guiShutdown = false;
    FrameTimer = 1;

    SetupGui(); // only once

    // Blacken the screen if we autoboot a file
    if(firstboot)
    {
        if(loadedFile[0] != 0)
        {
            VIDEO_SetBlack(TRUE);
        }
    }

    mainWindow = menuWindow;
    mainWindow->remove(disabled);
    mainWindow->setState(STATE::DEFAULT);

    // back from a video, the list puts the highlight on its file again
    selectLoadedFile = wiiIsPlaying() && !wiiAudioOnly();

    // A stopped video is not kept loaded, as the menus need its memory.
    if(!wiiAudioOnly())
        StopLoadedFile(true);

    StartGuiThreads();
    EnableRumble();

    usleep(2000);
    // Load settings (only happens once)
    if(!LoadSettings())
    {
        if(!SaveSettings(NOTSILENT))
        {
            ExitRequested = true;
            return;
        }
    }

    if(menuCurrent == -1)
    {
        menuCurrent = WiiSettings.startArea;
        menuPrevious = WiiSettings.startArea;
        menuUndo = WiiSettings.startArea;
    }

    if(!themeFromArgument && WiiSettings.theme != 0)
        ApplyThemeSetting();

    UpdateMenuImages(-1, menuCurrent);

    if(WiiSettings.dvdDisabled)
    {
        dvdBtn->setVisible(false);
        dvdBtn->setState(STATE::DISABLED);
        onlineBtn->setPosition(155, 30);
    }

    // Init MPlayer path and vars (only happens once)
    if(!InitMPlayer())
    {
        ExitRequested = true;
        return;
    }

    // Try to autoboot the file sent by the plugin
    if(firstboot)
    {
        firstboot = false;

        if(loadedFile[0] != 0)
        {
            guiShutdown = true;
            sleep(2); // USB mount delay

            LoadNewFile();

            SuspendParseThread();
            SuspendGui();
        }
        VIDEO_SetBlack(FALSE);
    }

    usleep(500);
    ResumeGui();

    ResumeDeviceThread();
    ResumeParseThread();

    usleep(500);

    static bool checkIOS = true;

    if(checkIOS)
    {
        u32 ios = IOS_GetVersion();

        if(!SupportedIOS(ios))
            ErrorPrompt("The current IOS is unsupported. Functionality and/or stability may be adversely affected.");
        //else if(!SaneIOS(ios))
            //ErrorPrompt("The current IOS has been altered (fake-signed). Functionality and/or stability may be adversely affected.");
    }

    checkIOS = false;

    while(!guiShutdown)
    {
        // Settings lies over the tab it was opened from, and ends nothing
        if(CurrentTab() != MENU_SETTINGS && CurrentTab() != playbackTab)
        {
            if(playbackTab != -1)
                StopLoadedFile();
            playbackTab = CurrentTab();
        }

        switch (menuCurrent)
        {
            case MENU_BROWSE_VIDEOS:
            case MENU_BROWSE_MUSIC:
            case MENU_BROWSE_ONLINEMEDIA:
                MenuBrowse(menuCurrent);
                break;
            case MENU_DVD:
                MenuDVD();
                break;
            case MENU_SETTINGS:
                MenuSettings();
                break;
            case MENU_SETTINGS_GLOBAL:
                MenuSettingsGlobal();
                break;
            case MENU_SETTINGS_VIDEOS:
                MenuSettingsVideos();
                break;
            case MENU_SETTINGS_MUSIC:
                MenuSettingsMusic();
                break;
            case MENU_SETTINGS_ONLINEMEDIA:
                MenuSettingsOnlineMedia();
                break;
            case MENU_SETTINGS_DVD:
                MenuSettingsDVD();
                break;
            case MENU_SETTINGS_NETWORK:
                MenuSettingsNetwork();
                break;
            case MENU_SETTINGS_NETWORK_SMB:
                MenuSettingsNetworkSMB();
                break;
            case MENU_SETTINGS_NETWORK_FTP:
                MenuSettingsNetworkFTP();
                break;
            case MENU_SETTINGS_SUBTITLES:
                MenuSettingsSubtitles();
                break;
            default: // unrecognized menu
                MenuBrowse(MENU_BROWSE_VIDEOS);
                break;
        }

        // leaving settings area
        if(menuPrevious >= MENU_SETTINGS && menuCurrent < MENU_SETTINGS)
        {
            ResumeGui();
            if(WiiSettings.saveExit == 0)
                SaveSettings(NOTSILENT);
            SuspendGui();
        }

        usleep(THREAD_SLEEP);
    }

    StopGuiThreads();
    DisableRumble();
    mainWindow = NULL;
    StopDeviceThread();
    StopParseThread();

    if(ExitRequested)
        SaveSettings(SILENT);
}

bool BufferingStatusSet()
{
    return statusText->isVisible();
}

void SetBufferingStatus(int s)
{
    if(s == 0)
    {
        statusText->setVisible(false);
        return;
    }

    statusText->setVisible(true);
    wchar_t txt[50];
    swprintf(txt, 50, L"%s (%02d%%)", gettext("Buffering"), s);
    statusText->setWText(txt);
}

/****************************************************************************
 * MPlayer Menu
 ***************************************************************************/
/****************************************************************************
 * PausedVideoDim
 *
 * Dims the screen once a video has sat paused, with nothing on the first
 * controller pressed or moved, for the screensaver delay, when Burn-in
 * Reduction is on. The menus' screensaver doesn't run over a video. The
 * player calls this each time it draws.
 ***************************************************************************/
static bool pausedDimmed = false;

static void PausedVideoUndim()
{
    if(pausedDimmed)
        *HW_VIDIM &= ~1 << 7; // clears the dimming bits, as the menus do
    pausedDimmed = false;
}

void PausedVideoDim()
{
    static u64 still = 0; // when the controller last moved
    static u32 btns, pbtns, cbtns;
    static int irx, iry, ax, ay, az, sx, sy;

    // anything pressed, the pointer moved, the remote picked up, or a stick pushed
    WPADData *w = userInput[0].wpad;
    bool moved = false;
    if(w)
    {
        int x = w->ir.valid ? (int)w->ir.x : -100, y = w->ir.valid ? (int)w->ir.y : -100;
        moved = w->btns_h != btns || abs(x - irx) > 4 || abs(y - iry) > 4 ||
            abs(w->accel.x - ax) > 20 || abs(w->accel.y - ay) > 20 || abs(w->accel.z - az) > 20;
        btns = w->btns_h;
        irx = x;
        iry = y;
        ax = w->accel.x;
        ay = w->accel.y;
        az = w->accel.z;
    }
    moved = moved || userInput[0].pad.btns_h != pbtns || userInput[0].cpad.data.held != cbtns ||
        abs(userInput[0].pad.stickX - sx) > 36 || abs(userInput[0].pad.stickY - sy) > 36;
    pbtns = userInput[0].pad.btns_h;
    cbtns = userInput[0].cpad.data.held;
    sx = userInput[0].pad.stickX;
    sy = userInput[0].pad.stickY;

    if(!wiiIsPaused() || WiiSettings.screenDim != 1 || moved || still == 0)
    {
        still = gettime();
        PausedVideoUndim();
    }
    else if(!pausedDimmed && diff_sec(still, gettime()) >= (u32)WiiSettings.screensaverDelay)
    {
        *HW_VIDIM |= 1 << 7; // dim, as the menus' screensaver does
        *HW_VIDIM |= 1 << 4;
        *HW_VIDIM |= 1 << 1;
        pausedDimmed = true;
    }
}

// the video bar as a file starts
static void VideoBarForFile()
{
    HideVideoVolumeLevelBar();
    HideVideoSettings();

    if(IsHttpUrl(loadedFile))
    {
        videobar->remove(videobarBackwardBtn);
        videobar->remove(videobarForwardBtn);
        videoSkips = false;
    }
    else
    {
        videobar->append(videobarBackwardBtn);
        videobar->append(videobarForwardBtn);
        videoSkips = true;
    }

    videobarPauseImg->setImage(actionbarPause);
    videobarPauseTip->setText("Pause");
}

// a YouTube video in another quality or language, from where it was
static void VideoRestart()
{
    double pos = videoRestartAt;
    videoRestartAt = -1;
    if(pos < 0)
        return;

    float speed = wiiGetSpeed(); // a new file starts at normal speed

    wiiSetStartPos(pos);
    LoadMPlayerFile();
    VideoBarForFile();

    if(speed != 1.0f)
        wiiSetProperty(MP_CMD_SPEED_SET, speed);
}

void MPlayerMenu()
{
    guiShutdown = false;
    mainWindow = mplayerWindow;

    mainWindow->setVisible(false);
    mainWindow->setState(STATE::DISABLED);

    VideoBarForFile();

    menuMode = 1; // switch to MPlayer GUI mode
    EnableRumble();

    videoRestartAt = -1;

    for(int tick = 0; controlledbygui == 0; tick++)
    {
        VideoSettingsFetch();
        VideoRestart();
        usleep(100000);
        if(tick % 5)
            continue;
        CheckSleepTimer();

        if(isInserted[WIIMC_DEVICE_DVD] && dvdLastUsed && wiiIsPaused() &&
            diff_sec(dvdLastUsed, gettime()) > 60)
        {
            DI_StopMotor();
            dvdLastUsed = 0;
            ISO9660_Unmount("dvd:");
        }
    }

    PausedVideoUndim(); // the player stopped drawing while the screen was dim
    DisableRumble();
    mainWindow = NULL;
}
