/****************************************************************************
 * WiiMC
 *
 * gui.h
 * libgui, and what the application adds around it
 ***************************************************************************/

#ifndef _WIIMC_GUI_H_
#define _WIIMC_GUI_H_

#include <gccore.h>
#include <malloc.h>
#include <ogc/lwp_watchdog.h>

#include "libgui/Gui.h"
#include "video.h"
#include "filelist.h"
#include "input.h"
#include "menu.h"
#include "utils/mem2_manager.h"

using namespace std;

// large buffers of the menus, and the space PNG files are decoded in
#define gui_malloc(x) mem2_malloc(x,MEM2_GUI)
#define gui_memalign(x,y) mem2_memalign(x,y,MEM2_GUI)
#define gui_free(x) mem2_free(x,MEM2_GUI)

#define GUI_DECODE_SCRATCH_SIZE (4*1024*1024)

// between the file browsers and the tab bar
extern bool guiUpMoved; // Up moved the highlight
extern bool guiUpAtTop; // Up was pressed with nothing above
extern bool guiHideSelection; // the highlight is on the tabs

void InitImageDecoder();

// replaces the font of every GuiText; the buffer must outlive it
bool InitFont(const u8 *font, u32 size);
void FreeFont();

// true while a pointer is on the screen, and for a moment after
bool GuiPointerOn(InputController *c);

// a picture from a PNG or JPEG file, shrunk to about fit fitW x fitH;
// NULL if it can't be read
GuiImageData *LoadPicture(const u8 *data, int size, int fitW = MAX_TEX_WIDTH, int fitH = MAX_TEX_HEIGHT);

#endif
