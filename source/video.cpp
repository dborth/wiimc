/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * video.cpp
 * Video routines
 ***************************************************************************/

#include <gccore.h>
#include <ogcsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wiiuse/wpad.h>

#include "input.h"
#include "gui.h"
#include "menu.h"
#include "wiimc.h"
#include "mplayersupport.h"
#include "utils/mem2_manager.h"
#include "settings.h"

#include "utils/vi_encoder.h"
#include "drivers/ogc/wii/WiiPlatform.h"

extern bool AutobootExit; //if autobooting a video, ignore delay.

extern "C" {

static Mtx GXmodelView2D;

GXRModeObj *vmode; // the video mode in use
int screenheight = 480;
int screenwidth = 640;
bool drawGui = false;
u8 night = 22;
bool fade_boot = false;
bool fade_not = false;

// the screen is blank until this many menu frames are drawn, which keeps
// garbage off it when a channel loads the app
static int bootFrames = 4;

// set as tiled video ends: the screen stays blank for this many menu frames,
// which hides the garbage of the mode change
static unsigned timerBlack = 0;

// set by the player to ask for one clean frame and then the menus
int copyScreen = 0;
extern int pause_gui;

extern bool wiiTiledRender;
extern int sync_interlace;

static bool menuOnScreen = false;

/****************************************************************************
 * UpdateCopyFilter
 *
 * Picks the filter for the copy to the TV picture. The flicker filter
 * blends each line with the two around it. An interlaced TV shows every
 * other line in turn, so a detail one line high, such as a button's edge,
 * flickers or cannot be seen without it. The menus get it on such a TV.
 * A video gets it when the Deflicker setting asks for it.
 ***************************************************************************/
bool MenuFlickerFilter()
{
    bool interlaced = (vmode->viTVMode & 3) == VI_INTERLACE;
    return WiiSettings.videoDf == 1 || (interlaced && WiiSettings.night == 0);
}

// How much of the picture the copy keeps, of 64. The Night Filter dims it.
int MenuCopyLight()
{
    return (WiiSettings.night == 0 || MenuFlickerFilter()) ? 64 : 42;
}

void UpdateCopyFilter()
{
    if(WiiSettings.videoDf == 1 || (menuOnScreen && MenuFlickerFilter()))
        SetDf();
    else
        SetDfOff();
}

void SetCopyFilterForMenu(bool menu)
{
    menuOnScreen = menu;
    UpdateCopyFilter();
}

static OgcVideoDriver *Video()
{
    return static_cast<OgcVideoDriver *>(platform->getVideo());
}

static void PushMediaVideoSettings()
{
    MediaVideoSettings settings;
    settings.interlaceHandle = WiiSettings.interlaceHandle;
    settings.doubleStrike = WiiSettings.doubleStrike == 1;
    settings.force576p = WiiSettings.force576p == 1;
    settings.tiledRender = WiiSettings.tiledRender != 0;
    settings.wideViWidth = WiiSettings.viWidth != 0;
    Video()->getMediaVideo()->setSettings(settings);
}

void ResetVideo_Menu()
{
    Mtx44 p;

    SetCopyFilterForMenu(true);

    GX_SetNumChans(1);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);

    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

    // setup the vertex descriptor
    // tells the flipper to expect direct data
    GX_ClearVtxDesc();
    GX_InvVtxCache ();
    GX_InvalidateTexAll();

    GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc (GX_VA_CLR0, GX_DIRECT);

    GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetZMode (GX_FALSE, GX_LEQUAL, GX_TRUE);

    guMtxIdentity(GXmodelView2D);
    guMtxTransApply (GXmodelView2D, GXmodelView2D, 0.0F, 0.0F, -50.0F);
    GX_LoadPosMtxImm(GXmodelView2D,GX_PNMTX0);

    guOrtho(p,0,screenheight,0,screenwidth,0,300);
    GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
    GX_SetViewport(1.0f/24.0f,1.0f/24.0f,vmode->fbWidth,vmode->efbHeight,0,1);
    Menu_BlendStraight();

    // the player may have used the text's vertex format
    static_cast<OgcGlyphRenderer *>(Video()->getGlyphRenderer())->setVertexFormat(GX_VTXFMT1);
}

/****************************************************************************
 * StartMenuVideo / StartPlaybackVideo
 *
 * Passes the display between the menus and the player. The menus keep the
 * mode the player or the settings left.
 ***************************************************************************/
void StartMenuVideo()
{
    GX_SetCurrentGXThread(); // back from the player's thread

    Video()->getMediaVideo()->stopVideo();

    // a tiled video doesn't always switch back from its 720-wide mode
    bool tiled = vmode->fbWidth == 720;
    if(tiled)
        vmode->fbWidth = 640;

    Video()->adoptVideoMode(vmode);
    Video()->startMenuVideo();

    if(tiled)
    {
        GX_SetScissorBoxOffset(0, 0);
        if(WiiSettings.viWidth == 1)
            SetVIscale();
        else
            SetVIscaleback();
    }
    ResetVideo_Menu();
}

void StartPlaybackVideo()
{
    PushMediaVideoSettings();
    Video()->getMediaVideo()->resetVideo();
    SetCopyFilterForMenu(false);
}

void nightfade_cb()
{
    fade_boot = true;
    fade_not = false;
}

void nofade_cb()
{
    fade_not = true;
    fade_boot = false;
}

static void fadein_copyfilter()
{
    night++;
    if (night > 21 && fade_not) {
        night = 22;
        fade_not = false;
    }

    u8 sharp[7] = {0, 0, 21, night, 21, 0, 0};
    u8* vfilter = sharp;

    GX_SetCopyFilter(vmode->aa,vmode->sample_pattern,GX_TRUE,vfilter);

    if (!fade_not)
        UpdateCopyFilter(); // the fade is over

    GX_Flush();

    VIDEO_Configure(vmode);
    VIDEO_Flush();
}

static void fadeout_copyfilter()
{
    night--;
    if (night < 1 && fade_boot) {
        night = 0;
        fade_boot = false;
    }

    u8 sharp[7] = {0, 0, 21, night, 21, 0, 0};
    u8* vfilter = sharp;

    GX_SetCopyFilter(vmode->aa,vmode->sample_pattern,GX_TRUE,vfilter);
    GX_Flush();

    VIDEO_Configure(vmode);
    VIDEO_Flush();
}

/****************************************************************************
 * UpdateMenuVideo
 *
 * Called once per GUI frame, after it is rendered: steps the Night Filter
 * fade, and unblanks the screen after boot and after a tiled video.
 ***************************************************************************/
void UpdateMenuVideo()
{
    if(fade_boot)
        fadeout_copyfilter();
    else if(fade_not)
        fadein_copyfilter();

    if(bootFrames > 0 && --bootFrames == 0 && !AutobootExit)
        VIDEO_SetBlack(FALSE);

    if(timerBlack > 0 && --timerBlack == 0 && !AutobootExit)
        VIDEO_SetBlack(FALSE);

    // preferences only change while the menus are up
    PushMediaVideoSettings();
}

/****************************************************************************
 * The menu's textures hold colour already multiplied by alpha, so filtering
 * never mixes in the colour of a transparent neighbour. The video picture
 * keeps the plain blend, so every menu draw switches and switches back.
 ***************************************************************************/
void Menu_BlendPremultiplied()
{
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

void Menu_BlendStraight()
{
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

/****************************************************************************
 * Menu_DrawLayers
 *
 * Draws a colour image kept as three grey I8 layers, one each for red,
 * green, and blue. The layers hold their colour already multiplied by
 * builtAlpha, as the menu's other images do, so at that alpha the graphics
 * chip only puts them together and rounds nothing. Another alpha (in a
 * fade) scales them.
 ***************************************************************************/
void Menu_DrawLayers(f32 xpos, f32 ypos, u16 width, u16 height,
    u8 red[], u8 green[], u8 blue[], f32 scaleX, f32 scaleY, u8 alpha, u8 builtAlpha)
{
    if(red == NULL || green == NULL || blue == NULL || builtAlpha == 0)
        return;

    u8 *layers[3] = { red, green, blue };
    static const GXColor masks[3] = { {255, 0, 0, 0}, {0, 255, 0, 0}, {0, 0, 255, 0} };
    for(int i = 0; i < 3; i++)
    {
        GXTexObj texObj;
        GX_InitTexObj(&texObj, layers[i], width, height, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        // Each pixel takes one texel whole, as the menu's images do at an
        // image's own size. The image is made to be drawn pixel for pixel.
        GX_InitTexObjFilterMode(&texObj, GX_NEAR, GX_NEAR);
        GX_LoadTexObj(&texObj, GX_TEXMAP0 + i);

        // colour = previous + layer x its colour's mask
        const u8 stage = GX_TEVSTAGE0 + i;
        GX_SetTevOrder(stage, GX_TEXCOORD0, GX_TEXMAP0 + i, GX_COLOR0A0);
        GX_SetTevKColor(GX_KCOLOR0 + i, masks[i]);
        GX_SetTevKColorSel(stage, GX_TEV_KCSEL_K0 + i);
        GX_SetTevColorIn(stage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, i == 0 ? GX_CC_ZERO : GX_CC_CPREV);
        GX_SetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GX_SetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
        GX_SetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
    GX_InvalidateTexAll();

    // colour = the layers x the vertex colour (255 at builtAlpha), alpha = the vertex's
    GX_SetTevOrder(GX_TEVSTAGE3, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
    GX_SetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GX_SetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GX_SetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GX_SetNumTevStages(4);

    GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);
    Menu_BlendPremultiplied();

    int light = (255 * alpha + builtAlpha / 2) / builtAlpha;
    if(light > 255)
        light = 255;

    Mtx m, mv;
    const f32 halfW = width * 0.5f, halfH = height * 0.5f;
    guMtxIdentity(m);
    guMtxScaleApply(m, m, scaleX, scaleY, 1.0);
    guMtxTransApply(m, m, xpos + halfW, ypos + halfH, 0);
    guMtxConcat(GXmodelView2D, m, mv);
    GX_LoadPosMtxImm(mv, GX_PNMTX0);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    GX_Position3f32(-halfW, -halfH, 0);
    GX_Color4u8(light, light, light, alpha);
    GX_TexCoord2f32(0, 0);
    GX_Position3f32(halfW, -halfH, 0);
    GX_Color4u8(light, light, light, alpha);
    GX_TexCoord2f32(1, 0);
    GX_Position3f32(halfW, halfH, 0);
    GX_Color4u8(light, light, light, alpha);
    GX_TexCoord2f32(1, 1);
    GX_Position3f32(-halfW, halfH, 0);
    GX_Color4u8(light, light, light, alpha);
    GX_TexCoord2f32(0, 1);
    GX_End();

    GX_LoadPosMtxImm(GXmodelView2D, GX_PNMTX0);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_1);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
    Menu_BlendStraight();
}

}

/****************************************************************************
 * PlayerVideoClient
 *
 * The player's controls, and the app's other business, while video plays
 ***************************************************************************/
extern bool point_on;

class PlayerVideoClient : public MediaVideoClient
{
    public:
        bool drawOverlay(bool tiled) override
        {
            ReadInput();

            // a tiled frame's halves read it only while the pointer shows: a
            // GameCube controller would register each press twice
            if(!tiled || point_on)
                MPlayerInput();

            if(!drawGui)
                return wiiIsPaused();

            ResetVideo_Menu(); // reconfigure GX for GUI
            DoMPlayerGuiDraw(); // draw GUI
            return true;
        }

        void beginTiledFrame() override
        {
            if(point_on)
                return;

            ReadInput();
            MPlayerInput();
        }

        bool menuRequested() override { return copyScreen == 1; }
        bool stopRequested() override { return controlledbygui == 2; }

        void handOver(bool redraw) override
        {
            copyScreen = 0;
            if(redraw)
            {
                wiiPause();
                wiiPause();
            }
            pause_gui = 1;
        }

        void setDeflicker(bool on) override
        {
            if(on)
                SetDf();
            else
                SetDfOff();
        }

        void restoreCopyFilter() override { UpdateCopyFilter(); }

        void blankMenuFrames(unsigned frames) override { timerBlack = frames; }

    private:
        static void ReadInput()
        {
            UpdatePads(true);
            PausedVideoDim();
        }
};

static PlayerVideoClient playerVideoClient;

extern "C" {

void SetDf()
{
    if (vmode == &TVNtsc240Ds || vmode == &TVEurgb60Hz240Ds) {
        return;
    }

    u8 deflicker[7] = {8, 8, 10, 12, 10, 8, 8};
    u8* vfilter = deflicker;

    GX_SetCopyFilter(vmode->aa,vmode->sample_pattern,GX_TRUE,vfilter);
    GX_Flush();
}

void SetDfOff()
{
    u8 sharp[7] = {0, 0, 21, night, 21, 0, 0};
    u8* vfilter = sharp;

    GX_SetCopyFilter(vmode->aa,vmode->sample_pattern,GX_TRUE,vfilter);
    GX_Flush();
}

/****************************************************************************
 * InitVideo
 *
 * Blanks the screen while the app starts.
 ***************************************************************************/
void
InitVideo ()
{
    VIDEO_Init();
    VIDEO_SetBlack(TRUE);
    VIDEO_Flush();
}

/****************************************************************************
 * InitVideo2
 *
 * Starts the video driver. Call once USB and the network have their memory.
 ***************************************************************************/
void
InitVideo2 ()
{
    static_cast<WiiPlatform *>(platform)->initVideo();
    Video()->getMediaVideo()->setClient(&playerVideoClient);

    vmode = Video()->getVideoMode();
    screenwidth = Video()->getScreenWidth();
    screenheight = Video()->getScreenHeight();

    // stays black until the first few menu frames are drawn
    VIDEO_SetBlack(TRUE);
    VIDEO_Flush();

    // TODO: Should this be a setting?
    VIDEO_SetTrapFilter(1);
}

}
