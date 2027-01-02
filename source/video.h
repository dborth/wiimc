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

void InitVideo();
void InitVideo2();
void ResetVideo_Menu();
void StartMenuVideo();
void StartPlaybackVideo();
void UpdateMenuVideo();
void Menu_DrawLayers(f32 xpos, f32 ypos, u16 width, u16 height,
    u8 red[], u8 green[], u8 blue[], f32 scaleX, f32 scaleY, u8 alpha, u8 builtAlpha);
void Menu_BlendPremultiplied();
void Menu_BlendStraight();
void SetMplTiled();
void SetMplTiledOff();
void SetInterlaceOff();
void SetInterlace();

extern bool drawGui;

#ifdef __cplusplus
}
#endif

#endif
