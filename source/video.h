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

void SetMplTiled();
void SetMplTiledOff();
void SetInterlaceOff();
void SetInterlace();

extern bool drawGui;

#ifdef __cplusplus
}

class MediaVideoClient;
extern MediaVideoClient *const playerVideo; //!< the app's part in video playback
#endif

#endif
