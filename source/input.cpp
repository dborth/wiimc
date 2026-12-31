/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * input.cpp
 * Wii/GameCube controller management
 ***************************************************************************/

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ogcsys.h>
#include <unistd.h>
#include <wiiuse/wpad.h>
#include <ogc/lwp_watchdog.h>
#include <wiikeyboard/wsksymdef.h>

// before libgui: InputController has members named like its SCROLL_DELAY_* macros
#include "drivers/InputController.h"
#include "drivers/ogc/wii/WiiPlatform.h"
#include "wiimc.h"
#include "menu.h"
#include "video.h"
#include "input.h"
#include "settings.h"
#include "libgui/Gui.h"
#include "input/input.h"
#include "osdep/gx_supp.h"
#include "utils/3ds.h"

#define VOL_DELAY               30000
#define VOLDISP_MAX             500000

#define RESIZE_INITIAL_DELAY    500000 // to allow more precise adjustment
#define RESIZE_DELAY            5000

static bool rumbleDisabled = false;
static int osdLevel = 0;
static int volprev = 0, volnow = 0;
static int resizeprev = 0, resizeinitial = 0;

extern bool want3DS;

GuiTrigger userInput[4];

// the Wii Remote records the menus see: libogc's, plus the GamePad's buttons
static WPADData padState[4];

static const u32 DPAD = INPUT_BTN_UP | INPUT_BTN_DOWN | INPUT_BTN_LEFT | INPUT_BTN_RIGHT;

/****************************************************************************
 * USB keyboard
 *
 * Outside a text box the keyboard acts as GameCube controller 1: the arrows
 * are the d-pad, Enter and Space are A, Esc and Backspace are B, Tab is R
 * (Shift+Tab is L), and + and - are Y and X. While a video plays, Esc and
 * Backspace leave it like Start and Tab shows its info like B.
 ***************************************************************************/

static bool kbdTyping = false;
static KeyEvent kbdQueue[32];
static int kbdHead = 0, kbdTail = 0;
static u32 kbdHeldGui[256], kbdHeldPlay[256]; // by HID usage, as pressed
static u32 kbdDownGui = 0, kbdDownPlay = 0;
static u32 kbdDown = 0, kbdHeld = 0; // INPUT_* buttons, for the screen being updated

static void KeyboardButtons(const KeyEvent &ev, u32 &gui, u32 &play)
{
    bool shift = ev.modifiers & (KEYMOD_LSHIFT | KEYMOD_RSHIFT);
    gui = play = 0;

    switch(ev.symbol)
    {
        case KS_Up: case KS_KP_Up:          gui = play = INPUT_BTN_UP; break;
        case KS_Down: case KS_KP_Down:      gui = play = INPUT_BTN_DOWN; break;
        case KS_Left: case KS_KP_Left:      gui = play = INPUT_BTN_LEFT; break;
        case KS_Right: case KS_KP_Right:    gui = play = INPUT_BTN_RIGHT; break;
        case KS_Return: case KS_KP_Enter:
        case KS_space:                      gui = play = INPUT_BTN_A; break;
        case KS_Escape: case KS_BackSpace:  gui = play = INPUT_BTN_B; break;
        case KS_Tab:                        gui = play = shift ? INPUT_TRIGGER_L : INPUT_TRIGGER_R; break;
        case KS_plus: case KS_equal:
        case KS_KP_Add:                     gui = play = INPUT_BTN_Y; break;
        case KS_minus: case KS_KP_Subtract: gui = play = INPUT_BTN_X; break;
    }
}

static void ReadKeyboard()
{
    static bool wasConnected = false;
    KeyboardDriver *keyboard = platform->getKeyboard();
    KeyEvent ev;

    kbdDownGui = kbdDownPlay = 0;

    while(keyboard->poll(ev))
    {
        u8 key = ev.hidUsage & 0xff;

        if(!ev.pressed)
        {
            // by key: Shift can change the symbol before the key comes up
            kbdHeldGui[key] = kbdHeldPlay[key] = 0;
            continue;
        }

        if(kbdTyping)
        {
            if(((kbdTail + 1) & 31) != kbdHead)
            {
                kbdQueue[kbdTail] = ev;
                kbdTail = (kbdTail + 1) & 31;
            }
            continue;
        }

        if(ev.modifiers & (KEYMOD_LCTRL | KEYMOD_RCTRL | KEYMOD_LALT | KEYMOD_RALT))
            continue;

        u32 gui, play;
        KeyboardButtons(ev, gui, play);
        kbdHeldGui[key] = gui;
        kbdHeldPlay[key] = play;
        kbdDownGui |= gui;
        kbdDownPlay |= play;
    }

    // unplugged: nothing is held any more
    if(wasConnected && !keyboard->isConnected())
    {
        memset(kbdHeldGui, 0, sizeof(kbdHeldGui));
        memset(kbdHeldPlay, 0, sizeof(kbdHeldPlay));
    }
    wasConnected = keyboard->isConnected();
}

static u32 KeyboardHeld(const u32 *held)
{
    u32 b = 0;

    for(int i = 0; i < 256; i++)
        b |= held[i];

    return b;
}

// a text box takes the keys while it's open
void KeyboardTyping(bool on)
{
    kbdTyping = on;
    kbdHead = kbdTail = 0;
    memset(kbdHeldGui, 0, sizeof(kbdHeldGui));
    memset(kbdHeldPlay, 0, sizeof(kbdHeldPlay));
}

bool KeyboardGetKey(KeyEvent *ev)
{
    if(kbdHead == kbdTail)
        return false;

    *ev = kbdQueue[kbdHead];
    kbdHead = (kbdHead + 1) & 31;
    return true;
}

/****************************************************************************
 * UpdatePads
 *
 * Polls the controllers, and fills userInput[] for the widgets. That adapter
 * goes when the widgets take an InputController.
 ***************************************************************************/
static u16 ToPadButtons(u32 b)
{
    static const struct { u32 in; u16 pad; } map[] = {
        { INPUT_BTN_A, PAD_BUTTON_A }, { INPUT_BTN_B, PAD_BUTTON_B },
        { INPUT_BTN_X, PAD_BUTTON_X }, { INPUT_BTN_Y, PAD_BUTTON_Y },
        { INPUT_BTN_UP, PAD_BUTTON_UP }, { INPUT_BTN_DOWN, PAD_BUTTON_DOWN },
        { INPUT_BTN_LEFT, PAD_BUTTON_LEFT }, { INPUT_BTN_RIGHT, PAD_BUTTON_RIGHT },
        { INPUT_BTN_PLUS, PAD_BUTTON_START }, { INPUT_TRIGGER_L, PAD_TRIGGER_L },
        { INPUT_TRIGGER_R, PAD_TRIGGER_R }, { INPUT_TRIGGER_ZR, PAD_TRIGGER_Z }
    };
    u16 out = 0;

    for(unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if(b & map[i].in) out |= map[i].pad;

    return out;
}

// back to the -128..127 the widgets expect
static s8 ToStick(float v)
{
    int i = (int)(v * 128.0f);
    return i > 127 ? 127 : i;
}

// the GamePad acts as a Classic Controller in the menus
static u32 ToClassicButtons(u32 b)
{
    static const struct { u32 in, classic; } map[] = {
        { INPUT_BTN_A, WPAD_CLASSIC_BUTTON_A }, { INPUT_BTN_B, WPAD_CLASSIC_BUTTON_B },
        { INPUT_BTN_X, WPAD_CLASSIC_BUTTON_X }, { INPUT_BTN_Y, WPAD_CLASSIC_BUTTON_Y },
        { INPUT_BTN_UP, WPAD_CLASSIC_BUTTON_UP }, { INPUT_BTN_DOWN, WPAD_CLASSIC_BUTTON_DOWN },
        { INPUT_BTN_LEFT, WPAD_CLASSIC_BUTTON_LEFT }, { INPUT_BTN_RIGHT, WPAD_CLASSIC_BUTTON_RIGHT },
        { INPUT_BTN_PLUS, WPAD_CLASSIC_BUTTON_PLUS }, { INPUT_BTN_MINUS, WPAD_CLASSIC_BUTTON_MINUS },
        { INPUT_BTN_HOME, WPAD_CLASSIC_BUTTON_HOME }
    };
    u32 out = 0;

    for(unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if(b & map[i].in) out |= map[i].classic;

    return out;
}

void UpdatePads(bool playing)
{
    platform->getInput()->update();
    ReadKeyboard();

    MouseEvent mouse;
    while(platform->getMouse()->poll(mouse)); // unused, but its queue only grows

    if(want3DS)
        CTRScanPads();
    userInput[0].cpad.data.down = ctr.data.down;
    userInput[0].cpad.data.held = ctr.data.held;
    userInput[0].cpad.data.stick.x = ctr.data.stick.x;
    userInput[0].cpad.data.stick.y = ctr.data.stick.y;

    kbdDown = playing ? kbdDownPlay : kbdDownGui;
    kbdHeld = KeyboardHeld(playing ? kbdHeldPlay : kbdHeldGui);

    for(int i=3; i >= 0; i--)
    {
        const InputPadData &in = controller[i]->getPadData();
        PADData &pad = userInput[i].pad;
        u32 down = in.hw_buttons_d[INPUT_HW_GAMECUBE];
        u32 held = in.hw_buttons_h[INPUT_HW_GAMECUBE];

        if(i == 0)
        {
            down |= kbdDown;
            held |= kbdHeld;
        }

        pad.btns_d = ToPadButtons(down);
        pad.btns_h = ToPadButtons(held);
        pad.stickX = ToStick(in.hw_stickX[INPUT_HW_GAMECUBE]);
        pad.stickY = ToStick(in.hw_stickY[INPUT_HW_GAMECUBE]);

        WPADData &w = padState[i];
        w = *WPAD_Data(i);

        if(in.hw_connected[INPUT_HW_DRC])
        {
            u32 drcDown = ToClassicButtons(in.hw_buttons_d[INPUT_HW_DRC]);
            w.btns_d |= drcDown;
            w.btns_h |= ToClassicButtons(in.hw_buttons_h[INPUT_HW_DRC]);
            w.btns_u |= ToClassicButtons(in.hw_buttons_r[INPUT_HW_DRC]);

            if(drcDown && !w.data_present)
                w.data_present = 1; // counts as activity for the screensaver

            s8 x = ToStick(in.hw_stickX[INPUT_HW_DRC]);
            s8 y = ToStick(in.hw_stickY[INPUT_HW_DRC]);
            if(abs(x) > abs(pad.stickX)) pad.stickX = x;
            if(abs(y) > abs(pad.stickY)) pad.stickY = y;
        }
        userInput[i].wpad = &w;
    }
}

/****************************************************************************
 * SetupPads
 *
 * Sets up userInput triggers for use
 ***************************************************************************/
void SetupPads()
{
    // here because WiiMC has brought up USB by now
    static_cast<WiiPlatform *>(platform)->initUsbInput();

    WPAD_SetIdleTimeout(60);
    WPAD_SetVRes(WPAD_CHAN_ALL, screenwidth, screenheight);

    for(int i=0; i < 4; i++)
    {
        userInput[i].chan = i;
        userInput[i].wpad = &padState[i];
    }
}

/****************************************************************************
 * Rumble
 ***************************************************************************/
void ShutoffRumble()
{
    platform->getInput()->stopAllRumble();
}

void DisableRumble()
{
    rumbleDisabled = true;
    ShutoffRumble();
}

void EnableRumble()
{
    rumbleDisabled = false;
}

// a short tick; the driver times it, and checks the console's own setting
void RequestRumble(int i)
{
    if(WiiSettings.rumble && !rumbleDisabled)
        platform->getInput()->setRumble(i, true);
}

/****************************************************************************
 * MPlayerInput
 ***************************************************************************/

void MPlayerResize(float fZoomHorIncr, float fZoomVertIncr)
{
    WiiSettings.videoZoomHor += fZoomHorIncr;
    WiiSettings.videoZoomVert += fZoomVertIncr;
    GX_SetScreenPos(WiiSettings.videoXshift, WiiSettings.videoYshift,
        CONF_GetAspectRatio() == CONF_ASPECT_4_3 ? WiiSettings.videoFull ? WiiSettings.videoZoomHor * 1.335
            : WiiSettings.videoZoomHor : WiiSettings.videoZoomHor, WiiSettings.videoZoomVert);
}

bool point_on;

// GC rumble, cool idea to use subtitles to add rumble to movies
#if 0
bool timerRumbleEnable = false;
bool rumbleRandEnable = false;
unsigned timerRumble = 0;
#endif

u8 cur_chan = 0;

// A controller's buttons as the Wii Remote button that does the same thing in
// the player. A Classic Controller's and the GamePad's: X as 1, Y as 2, and ZR
// as B held.
static u32 ClassicAsRemote(u32 b)
{
    u32 out = b & (INPUT_BTN_A | INPUT_BTN_PLUS | INPUT_BTN_MINUS | INPUT_BTN_HOME | DPAD);
    if(b & INPUT_BTN_X) out |= INPUT_BTN_1;
    if(b & INPUT_BTN_Y) out |= INPUT_BTN_2;
    if(b & INPUT_TRIGGER_ZR) out |= INPUT_BTN_B;
    return out;
}

// GameCube controller and keyboard: B is not included, as here B means held
static u32 GameCubeAsRemote(u32 b)
{
    u32 out = b & (INPUT_BTN_A | DPAD);
    if(b & INPUT_BTN_PLUS) out |= INPUT_BTN_HOME; // Start
    if(b & INPUT_TRIGGER_L) out |= INPUT_BTN_1;
    if(b & INPUT_TRIGGER_R) out |= INPUT_BTN_2;
    if(b & INPUT_BTN_Y) out |= INPUT_BTN_PLUS;
    if(b & INPUT_BTN_X) out |= INPUT_BTN_MINUS;
    if(b & INPUT_TRIGGER_ZR) out |= INPUT_BTN_B; // Z
    return out;
}

static u32 ClassicButtons(const u32 *hw)
{
    return hw[INPUT_HW_CLASSIC] | hw[INPUT_HW_WUPC] | hw[INPUT_HW_DRC];
}

void MPlayerInput()
{
    bool ir = false;
    bool inDVDMenu = wiiInDVDMenu();
    static bool volumeUpdated = false;

    const InputPadData &pad = controller[0]->getPadData();

    if(pad.validPointer) {
        ir = true;
        point_on = true;
    } else
        point_on = false;

    // The A button is used to switch between port 1 and 2, menu enables all
    u32 gcDown1 = pad.hw_buttons_d[INPUT_HW_GAMECUBE] | kbdDown;
    if(cur_chan == 0 && controller[1]->getPadData().hw_buttons_d[INPUT_HW_GAMECUBE] == INPUT_BTN_A)
        cur_chan = 1;
    else if(cur_chan == 1 && gcDown1 == INPUT_BTN_A)
        cur_chan = 0;

    u32 gcDown = controller[cur_chan]->getPadData().hw_buttons_d[INPUT_HW_GAMECUBE];
    u32 gcHeld = controller[cur_chan]->getPadData().hw_buttons_h[INPUT_HW_GAMECUBE];

    if(cur_chan == 0)
    {
        gcDown |= kbdDown;
        gcHeld |= kbdHeld;
    }

    // Wii Remote 1 and what stands in for it (wd, wh), then every controller
    const u32 wd = pad.hw_buttons_d[INPUT_HW_WIIMOTE] | ClassicAsRemote(ClassicButtons(pad.hw_buttons_d));
    const u32 wh = pad.hw_buttons_h[INPUT_HW_WIIMOTE] | ClassicAsRemote(ClassicButtons(pad.hw_buttons_h));
    const u32 down = wd | GameCubeAsRemote(gcDown);
    const u32 held = wh | GameCubeAsRemote(gcHeld);

    // B goes back, as in the menus. The Wii Remote's B is also held with
    // the d-pad to size the picture, so it goes back when it's let go
    // without the d-pad having been used.
    static bool bHeldAlone = false;
    bool back = (ClassicButtons(pad.hw_buttons_d) | gcDown) & INPUT_BTN_B;

    if(pad.hw_buttons_d[INPUT_HW_WIIMOTE] & INPUT_BTN_B)
        bHeldAlone = true;
    if(wh & DPAD)
        bHeldAlone = false;
    if(pad.hw_buttons_r[INPUT_HW_WIIMOTE] & INPUT_BTN_B && bHeldAlone)
    {
        bHeldAlone = false;
        back = true;
    }
    if(userInput[0].cpad.data.down & CTR_BUTTON_B)
        back = true;

    bool home = down & INPUT_BTN_HOME || userInput[0].cpad.data.down & CTR_BUTTON_START;

    if(back && VideoSettingsVisible())
    {
        VideoSettingsBack();
        back = false;
    }

    // 1 shows or hides the bar, and 2 the player settings
    if(down & INPUT_BTN_1 || userInput[0].cpad.data.down & CTR_BUTTON_L) {
        osdLevel ^= 1;
    } else if(!inDVDMenu && (down & INPUT_BTN_2 ||
            userInput[0].cpad.data.down & CTR_BUTTON_R)) {
        ToggleVideoSettings();
    } else if(AutobootExit && (home || back)) {
        VIDEO_SetBlack (TRUE);
        ExitRequested = true;
    } else if(ExitRequested || home || back) {
        if(wiiIsPaused())
            wiiPause();
        wiiGotoGui();
    }

    if(VideoSettingsCursor())
    {
        // the player settings were opened by a button: the d-pad is theirs
        // one row for each press, and more only once Up or Down has been
        // held a while, as a remote does
        static int wayBefore = 0;
        static u64 holdStart = 0, lastStep = 0;
        int way = held & INPUT_BTN_UP || userInput[0].cpad.data.held & CTR_BUTTON_UP ? -1 :
            held & INPUT_BTN_DOWN || userInput[0].cpad.data.held & CTR_BUTTON_DOWN ? 1 : 0;
        u64 now = gettime();
        bool step = false;
        if(way != wayBefore)
        {
            step = way != 0;
            holdStart = lastStep = now;
        }
        else if(way && diff_usec(holdStart, now) > SCROLL_DELAY_INITIAL && diff_usec(lastStep, now) > SCROLL_DELAY_LOOP)
        {
            step = true;
            lastStep = now;
        }
        wayBefore = way;

        if(step)
            VideoSettingsMove(way);
        else if(way)
            ; // held, waiting
        else if(down & INPUT_BTN_LEFT || userInput[0].cpad.data.down & CTR_BUTTON_LEFT)
            VideoSettingsBack();
        else if(down & INPUT_BTN_RIGHT || userInput[0].cpad.data.down & CTR_BUTTON_RIGHT)
            VideoSettingsSelect();
        else if(down & INPUT_BTN_A || userInput[0].cpad.data.down & CTR_BUTTON_A)
        {
            // with the pointer on the screen, A is a click: on a row, or
            // anywhere else to shut the panel
            if(!pad.validPointer)
                VideoSettingsSelect();
            else if(!VideoSettingsHit(pad.cursor_x, pad.cursor_y))
                HideVideoSettings();
        }
    }
    else if(!inDVDMenu)
    {
        if(down & INPUT_BTN_A || userInput[0].cpad.data.down & CTR_BUTTON_A)
        {
            // Hack to allow people to unpause while the OSD GUI is visible by
            // pointing above the button bar and pressing A. We also need to be outside
            // the boundaries of the volume bar area, when it is visible
            int x = pad.cursor_x;
            int y = pad.cursor_y;

            int xoffset = 20;

            if(screenwidth > 640)
                xoffset = 90;

            // with the player settings open, A above the bar closes them,
            // and A on them is theirs
            if(drawGui && VideoSettingsVisible())
            {
                if(y < 360 && !VideoSettingsHit(x, y))
                    HideVideoSettings();
            }
            else if(!drawGui || (y < 360 &&
                (!VideoVolumeLevelBarVisible() || !(x > xoffset && x < xoffset+100 && y > 180))))
            {
                wiiPause();
            }
        }
        else if(held & INPUT_BTN_PLUS ||
            userInput[0].cpad.data.held & CTR_BUTTON_Y)
        {
            volnow = gettime();

            if(diff_usec(volprev, volnow) > VOL_DELAY)
            {
                volprev = volnow;
                WiiSettings.volume++;
                if(WiiSettings.volume > 100) WiiSettings.volume = 100;
                wiiSetVolume(WiiSettings.volume);
                volumeUpdated = true;
                ShowVideoVolumeLevelBar();
            }
        }
        else if(held & INPUT_BTN_MINUS ||
            userInput[0].cpad.data.held & CTR_BUTTON_X)
        {
            volnow = gettime();

            if(diff_usec(volprev, volnow) > VOL_DELAY)
            {
                volprev = volnow;
                WiiSettings.volume--;
                if(WiiSettings.volume < 0) WiiSettings.volume = 0;
                wiiSetVolume(WiiSettings.volume);
                volumeUpdated = true;
                ShowVideoVolumeLevelBar();
            }
        }
        else if (held & INPUT_BTN_B)
        {
            unsigned int delay = (resizeinitial == 1) ? RESIZE_INITIAL_DELAY : RESIZE_DELAY;
            int resizenow = gettime();

            if(held & INPUT_BTN_RIGHT)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(+0.003F, 0.00F);
                }
            }
            else if(held & INPUT_BTN_LEFT)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(-0.003F, 0.00F);
                }
            }
            else if(held & INPUT_BTN_UP)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(0.00F, +0.003F);
                }
            }
            else if(held & INPUT_BTN_DOWN)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(0.00F, -0.003F);
                }
            }

            if(wd & DPAD)
            {
                resizeinitial = 0;
            }
        }
        else if(down & INPUT_BTN_RIGHT ||
        userInput[0].cpad.data.down & CTR_BUTTON_RIGHT)
        {
            wiiFastForward();
        }
        else if(down & INPUT_BTN_LEFT ||
            userInput[0].cpad.data.down & CTR_BUTTON_LEFT)
        {
            wiiRewind();
        }
        else if(down & INPUT_BTN_UP ||
            userInput[0].cpad.data.down & CTR_BUTTON_UP)
        {
            if(!wiiIsPaused())
                wiiSetProperty(MP_CMD_SUB_SELECT, 0);
        }
        else if(down & INPUT_BTN_DOWN ||
            userInput[0].cpad.data.down & CTR_BUTTON_DOWN)
        {
            // with one audio track there's nothing to switch to, and the
            // seek below would only jump the video back
            static char names[2][48];
            int aid[2];
            if(!wiiIsPaused() && wiiAudioTracks(aid, names, 2) > 1) {
                wiiSetProperty(MP_CMD_SWITCH_AUDIO, 0);
                /* When changing audio tracks there is a small de-sync */
                /* So we seek to re-sync */
                wiiSync();
            }
        }
#if 0
        else if(down & PAD_TRIGGER_R)
        {
            // DVD Angle support, removed because of no practical use.
        //  if(!wiiIsPaused()) {
        //      wiiSetProperty(MP_CMD_SWITCH_ANGLE, 0);
        //  }

            timerRumbleEnable ^= 1;
            if(rumbleRandEnable != 0)
                timerRumbleEnable = false;
        }
        else if(down & PAD_TRIGGER_L)
        {
            rumbleRandEnable ^= 1;
            if(timerRumbleEnable != 0)
                rumbleRandEnable = false;
        }
#endif
    }
    else
    {
        if(pad.validPointer)
            wiiUpdatePointer((int)pad.cursor_x, (int)pad.cursor_y);

        if(down & INPUT_BTN_A)
        {
            if(pad.validPointer)
                wiiDVDNav(MP_CMD_DVDNAV_MOUSECLICK);
            else
                wiiDVDNav(MP_CMD_DVDNAV_SELECT);
        }
        else if (held & INPUT_BTN_B)
        {
            unsigned int delay = (resizeinitial == 1) ? RESIZE_INITIAL_DELAY : RESIZE_DELAY;
            int resizenow = gettime();

            if(held & INPUT_BTN_RIGHT)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(+0.003F, 0.00F);
                }
            }
            else if(held & INPUT_BTN_LEFT)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(-0.003F, 0.00F);
                }
            }
            else if(held & INPUT_BTN_UP)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(0.00F, +0.003F);
                }
            }
            else if(held & INPUT_BTN_DOWN)
            {
                if(diff_usec(resizeprev, resizenow) > delay)
                {
                    resizeinitial++;
                    resizeprev = resizenow;
                    MPlayerResize(0.00F, -0.003F);
                }
            }

            if(wd & DPAD)
            {
                resizeinitial = 0;
            }
        }
        else if(down & INPUT_BTN_UP)
        {
            wiiDVDNav(MP_CMD_DVDNAV_UP);
        }
        else if(down & INPUT_BTN_DOWN)
        {
            wiiDVDNav(MP_CMD_DVDNAV_DOWN);
        }
        else if(down & INPUT_BTN_RIGHT)
        {
            wiiDVDNav(MP_CMD_DVDNAV_RIGHT);
        }
        else if(down & INPUT_BTN_LEFT)
        {
            wiiDVDNav(MP_CMD_DVDNAV_LEFT);
        }
    }

    if(volumeUpdated)
    {
        volnow = gettime();

        if(volnow > volprev && diff_usec(volprev, volnow) > VOLDISP_MAX)
            volumeUpdated = false;
        else
            ir = true; // trigger display
    }

    if(ir || BufferingStatusSet() || osdLevel || VideoSettingsCursor())
    {
        drawGui = true;
    }
    else if(drawGui)
    {
        drawGui = false;
        HideVideoVolumeLevelBar();
        HideVideoSettings();
        ShutoffRumble();

    //  rumbleRandEnable = false;
    //  timerRumbleEnable = false;
    }

    //rumble in video
#if 0
    if(rumbleRandEnable) {
        if(timerRumble == 0)
            timerRumble = rand() % (70 + 1 - 1) + 1;

        --timerRumble;
        if(timerRumble < 8) {
            PAD_ControlMotor(0, PAD_MOTOR_RUMBLE);
            PAD_ControlMotor(1, PAD_MOTOR_RUMBLE);
        } else {
            PAD_ControlMotor(0, PAD_MOTOR_STOP);
            PAD_ControlMotor(1, PAD_MOTOR_STOP);
        }
    }
    else if(timerRumbleEnable) {
        if(timerRumble == 0)
            timerRumble = 12;

        --timerRumble;
        if(timerRumble < 4) {
            PAD_ControlMotor(0, PAD_MOTOR_RUMBLE);
            PAD_ControlMotor(1, PAD_MOTOR_RUMBLE);
        } else {
            PAD_ControlMotor(0, PAD_MOTOR_STOP);
            PAD_ControlMotor(1, PAD_MOTOR_STOP);
        }
    }
#endif
}
