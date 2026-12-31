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
#include "libgui/Gui.h"
#include "menu.h"
#include "wiimc.h"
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
u32 FrameTimer = 0;
bool drawGui = false;
u8 night = 22;
bool fade_boot = false;
bool fade_not = false;

bool delayrender = true; //fixes bottom screen garbage when loaded by channel.
//bool menu_black = false;
bool tiledBlack = false;
unsigned timerBlack = 12;
extern bool wiiTiledRender;
extern bool ssIsActive;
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
}

/****************************************************************************
 * StartMenuVideo / StartPlaybackVideo
 *
 * Passes the display between the menus and the player. The menus keep the
 * mode the player or the settings left.
 ***************************************************************************/
void StartMenuVideo()
{
    Video()->getMediaVideo()->stopVideo();
    Video()->adoptVideoMode(vmode);
    Video()->startMenuVideo();
    ResetVideo_Menu();
}

void StartPlaybackVideo()
{
    Video()->getMediaVideo()->resetVideo();
    SetCopyFilterForMenu(false);
}

/****************************************************************************
 * StopGX
 *
 * Stops GX (when exiting)
 ***************************************************************************/
void StopGX()
{
    if(!platform->getVideo())
        return; // exiting before the video was set up

    GX_AbortFrame();
    GX_Flush();

    VIDEO_SetBlack(TRUE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    VIDEO_WaitVSync();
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

void fadein_copyfilter()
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

void fadeout_copyfilter()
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
 * Menu_Render
 *
 * Renders everything current sent to GX, and flushes video
 ***************************************************************************/
void Menu_Render()
{
    //This fixes some noticeable garbage flicker when a video ends.
    if(tiledBlack) {
        VIDEO_SetBlack(TRUE);
        --timerBlack;
        if(!AutobootExit && timerBlack == 0)
            VIDEO_SetBlack(FALSE);
        if(timerBlack == 0)
            tiledBlack = false;
    }

    Video()->renderMenu();

    if (fade_boot)
        fadeout_copyfilter();
    else if (fade_not)
        fadein_copyfilter();
    ++FrameTimer;

    if(delayrender && FrameTimer > 4) {
        if(!AutobootExit)
            VIDEO_SetBlack(FALSE);
        delayrender = false;
    }
}

/****************************************************************************
 * Menu_RenderTiled
 *
 * Renders a frame wider than the EFB, as two halves side by side. draw() is
 * called once for each.
 ***************************************************************************/
void Menu_RenderTiled(void (*draw)(int), int arg)
{
    u8 *buffer = (u8 *)Video()->getBackBuffer();

    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);

    int half_wh = vmode->fbWidth / 2;
    bool pad_wh = (half_wh / 8) % 2;
    int corr_wh = half_wh + (8 * pad_wh);

    for (int x = 0; x < 2; x++)
    {
        int hor_offset = (half_wh - (8 * pad_wh)) * x;

        GX_SetScissor(hor_offset, 0, corr_wh + ((8 * pad_wh) * x), vmode->efbHeight);
        GX_SetScissorBoxOffset(hor_offset, 0);
        GX_SetDispCopySrc(0, 0, corr_wh, vmode->efbHeight);

        draw(arg);

        GX_CopyDisp(buffer + (half_wh * VI_DISPLAY_PIX_SZ) * x, GX_TRUE);
    }

    GX_DrawDone();
    Video()->swapBuffers();
    VIDEO_WaitForFlush();
}

void Menu_ClearBuffers()
{
    Video()->clearBuffers();
}

/****************************************************************************
 * Menu_DrawImg
 *
 * Draws the specified image on screen using GX
 ***************************************************************************/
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

GXColor Menu_Premultiply(GXColor c)
{
    c.r = (c.r * c.a + 127) / 255;
    c.g = (c.g * c.a + 127) / 255;
    c.b = (c.b * c.a + 127) / 255;
    return c;
}

void Menu_DrawImg(f32 xpos, f32 ypos, u16 width, u16 height, u8 data[],
    f32 degrees, f32 scaleX, f32 scaleY, u8 alpha, u8 format, u8 shade)
{
    if(data == NULL)
        return;

    // The colour is already multiplied by alpha, so a darker image takes
    // less of the colour and the same alpha
    const u8 light = (alpha * shade + 127) / 255;

    // if width/height are not multiples of 4, assume that we correctly
    // padded the texture and also pad the dimensions
    if(width%4) width += (4-width%4);
    if(height%4) height += (4-height%4);

    GXTexObj texObj;

    //u8 mipmap = GX_FALSE;
    //if(width == 600 && height == 600)
    //  mipmap = GX_TRUE;

    GX_InitTexObj(&texObj, data, width, height, format, GX_CLAMP, GX_CLAMP, GX_FALSE);

    // An image drawn at its own size takes each pixel from one texel. With
    // smoothing each pixel also takes a little from the texels beside it and
    // is rounded down, which wears away detail one step tall, such as the
    // background's dither.
    if(scaleX == 1 && scaleY == 1 && degrees == 0 && screenwidth == vmode->fbWidth)
        GX_InitTexObjFilterMode(&texObj, GX_NEAR, GX_NEAR);

    GX_LoadTexObj(&texObj, GX_TEXMAP0);
    GX_InvalidateTexAll();

    GX_SetTevOp (GX_TEVSTAGE0, GX_MODULATE);
    GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);
    Menu_BlendPremultiplied();

    Mtx m,m1,m2, mv;
    width  >>= 1;
    height >>= 1;

    guMtxIdentity (m1);
    guMtxScaleApply(m1,m1,scaleX,scaleY,1.0);
    guVector axis = (guVector) {0 , 0, 1 };
    guMtxRotAxisDeg (m2, &axis, degrees);
    guMtxConcat(m2,m1,m);

    guMtxTransApply(m,m, xpos+width,ypos+height,0);
    guMtxConcat (GXmodelView2D, m, mv);
    GX_LoadPosMtxImm (mv, GX_PNMTX0);

    GX_Begin(GX_QUADS, GX_VTXFMT0,4);
    GX_Position3f32(-width, -height,  0);
    GX_Color4u8(light,light,light,alpha);
    GX_TexCoord2f32(0, 0);

    GX_Position3f32(width, -height,  0);
    GX_Color4u8(light,light,light,alpha);
    GX_TexCoord2f32(1, 0);

    GX_Position3f32(width, height,  0);
    GX_Color4u8(light,light,light,alpha);
    GX_TexCoord2f32(1, 1);

    GX_Position3f32(-width, height,  0);
    GX_Color4u8(light,light,light,alpha);
    GX_TexCoord2f32(0, 1);
    GX_End();

    GX_LoadPosMtxImm (GXmodelView2D, GX_PNMTX0);

    GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
    GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
    Menu_BlendStraight();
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
        // Each pixel takes one texel whole, as Menu_DrawImg does at an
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

/****************************************************************************
 * StretchCuts
 *
 * Splits one side of a stretched image into its two ends and its middle.
 * Fills in where each part starts and stops on screen and in the texture,
 * and returns how many parts there are.
 ***************************************************************************/
static int StretchCuts(int size, int texSize, int edge, f32 pos[3][2], f32 tex[3][2])
{
    const int mid = texSize - 2*edge;
    const int span = size - 2*edge;
    const f32 texel = 1.0f / texSize;
    int n = 0;

    if(edge > 0)
    {
        pos[n][0] = 0;
        pos[n][1] = edge;
        tex[n][0] = 0;
        tex[n][1] = edge * texel;
        ++n;
    }
    if(mid > 0 && span > 0)
    {
        // The first and last pixels of the middle take the first and last
        // texels of the middle whole, so the ends do not blend into it
        const f32 step = span > 1 ? (f32)(mid - 1) / (span - 1) : 0;
        pos[n][0] = edge;
        pos[n][1] = size - edge;
        tex[n][0] = (edge + 0.5f - 0.5f*step) * texel;
        tex[n][1] = (texSize - edge - 0.5f + 0.5f*step) * texel;
        ++n;
    }
    if(edge > 0)
    {
        pos[n][0] = size - edge;
        pos[n][1] = size;
        tex[n][0] = (texSize - edge) * texel;
        tex[n][1] = 1;
        ++n;
    }
    return n;
}

/****************************************************************************
 * Menu_DrawImgStretched
 *
 * Draws a small image over a larger area. edgeX columns at the left and
 * right and edgeY rows at the top and bottom keep their size, and the
 * middle stretches over the rest. The texture's sides must be multiples
 * of 4.
 ***************************************************************************/
void Menu_DrawImgStretched(f32 xpos, f32 ypos, u16 width, u16 height, u8 data[],
    u16 texWidth, u16 texHeight, u16 edgeX, u16 edgeY,
    f32 scaleX, f32 scaleY, u8 alpha, u8 format, u8 shade)
{
    if(data == NULL)
        return;

    const u8 light = (alpha * shade + 127) / 255;

    f32 px[3][2], py[3][2], s[3][2], t[3][2];
    const int nx = StretchCuts(width, texWidth, edgeX, px, s);
    const int ny = StretchCuts(height, texHeight, edgeY, py, t);

    if(nx == 0 || ny == 0)
        return;

    GXTexObj texObj;

    GX_InitTexObj(&texObj, data, texWidth, texHeight, format, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_LoadTexObj(&texObj, GX_TEXMAP0);
    GX_InvalidateTexAll();

    GX_SetTevOp (GX_TEVSTAGE0, GX_MODULATE);
    GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);
    Menu_BlendPremultiplied();

    // Scale around the centre, as Menu_DrawImg does
    const f32 halfWidth = width * 0.5f;
    const f32 halfHeight = height * 0.5f;
    Mtx m, mv;

    guMtxIdentity (m);
    guMtxScaleApply(m,m,scaleX,scaleY,1.0);
    guMtxTransApply(m,m, xpos+halfWidth,ypos+halfHeight,0);
    guMtxConcat (GXmodelView2D, m, mv);
    GX_LoadPosMtxImm (mv, GX_PNMTX0);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4*nx*ny);
    for(int j=0; j < ny; ++j)
    {
        for(int i=0; i < nx; ++i)
        {
            GX_Position3f32(px[i][0]-halfWidth, py[j][0]-halfHeight, 0);
            GX_Color4u8(light,light,light,alpha);
            GX_TexCoord2f32(s[i][0], t[j][0]);

            GX_Position3f32(px[i][1]-halfWidth, py[j][0]-halfHeight, 0);
            GX_Color4u8(light,light,light,alpha);
            GX_TexCoord2f32(s[i][1], t[j][0]);

            GX_Position3f32(px[i][1]-halfWidth, py[j][1]-halfHeight, 0);
            GX_Color4u8(light,light,light,alpha);
            GX_TexCoord2f32(s[i][1], t[j][1]);

            GX_Position3f32(px[i][0]-halfWidth, py[j][1]-halfHeight, 0);
            GX_Color4u8(light,light,light,alpha);
            GX_TexCoord2f32(s[i][0], t[j][1]);
        }
    }
    GX_End();

    GX_LoadPosMtxImm (GXmodelView2D, GX_PNMTX0);

    GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
    GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
    Menu_BlendStraight();
}

/****************************************************************************
 * Menu_DrawRectangle
 *
 * Draws a rectangle at the specified coordinates using GX
 ***************************************************************************/
void Menu_DrawRectangle(f32 x, f32 y, f32 width, f32 height, GXColor color, u8 filled)
{
    long n = 4;
    f32 x2 = x+width;
    f32 y2 = y+height;
    guVector v[] = {{x,y,0.0f}, {x2,y,0.0f}, {x2,y2,0.0f}, {x,y2,0.0f}, {x,y,0.0f}};
    u8 fmt = GX_TRIANGLEFAN;

    if(!filled)
    {
        fmt = GX_LINESTRIP;
        n = 5;
    }

    color = Menu_Premultiply(color);
    Menu_BlendPremultiplied();
    GX_Begin(fmt, GX_VTXFMT0, n);
    for(long i=0; i<n; ++i)
    {
        GX_Position3f32(v[i].x, v[i].y,  v[i].z);
        GX_Color4u8(color.r, color.g, color.b, color.a);
    }
    GX_End();
    Menu_BlendStraight();
}

bool safe_gc;
extern bool point_on;

int DrawMPlayerGui()
{
    UpdatePads(true);
    PausedVideoDim();
    if(safe_gc) { // GC controller reads 1 input as 2 inputs when using tiled rendering
        MPlayerInput();
        return 0;
    } else if (!wiiTiledRender)
        MPlayerInput();
    else if(point_on)
        MPlayerInput();

    if(!drawGui && wiiIsPaused())
        return 1;

    if(!drawGui)
        return 0;

    ResetVideo_Menu(); // reconfigure GX for GUI
    DoMPlayerGuiDraw(); // draw GUI
    return 1;
}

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
