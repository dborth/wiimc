/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * video.h
 * Video routines
 ***************************************************************************/

#ifndef _VIDEO_H_
#define _VIDEO_H_

#include <ogcsys.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_TEX_WIDTH 854
#define MAX_TEX_HEIGHT 480

#define MAX_WIDTH 1280
#define MAX_HEIGHT 1024

void InitVideo();
void InitVideo2();
void StopGX();
void SetDf();
void SetDfOff();
void ResetVideo_Menu();
void StartMenuVideo();
void StartPlaybackVideo();
void UpdateCopyFilter();
bool MenuFlickerFilter(); // whether the menus are copied to the TV picture with the flicker filter
int MenuCopyLight(); // how much of the picture that copy keeps, of 64
void SetCopyFilterForMenu(bool menu);
void Menu_Render();
void Menu_RenderTiled(void (*draw)(int), int arg);
void Menu_ClearBuffers();
void Menu_DrawImg(f32 xpos, f32 ypos, u16 width, u16 height, u8 data[], f32 degrees, f32 scaleX, f32 scaleY, u8 alphaF, u8 format, u8 shade);
void Menu_DrawImgStretched(f32 xpos, f32 ypos, u16 width, u16 height, u8 data[],
    u16 texWidth, u16 texHeight, u16 edgeX, u16 edgeY,
    f32 scaleX, f32 scaleY, u8 alpha, u8 format, u8 shade);
void Menu_DrawLayers(f32 xpos, f32 ypos, u16 width, u16 height,
    u8 red[], u8 green[], u8 blue[], f32 scaleX, f32 scaleY, u8 alpha, u8 builtAlpha);
void Menu_DrawRectangle(f32 x, f32 y, f32 width, f32 height, GXColor color, u8 filled);
void Menu_BlendPremultiplied();
void Menu_BlendStraight();
GXColor Menu_Premultiply(GXColor color);
int DrawMPlayerGui();
void SetMplTiled();
void SetMplTiledOff();
void SetInterlaceOff();
void SetInterlace();

extern GXRModeObj *vmode;
extern int screenheight;
extern int screenwidth;
extern u32 FrameTimer;
extern bool drawGui;
extern u8 night;

#ifdef __cplusplus
}
#endif

#endif
