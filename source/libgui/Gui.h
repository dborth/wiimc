/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * Gui.h
 *
 * Include this one header to get every core UI class. Widgets built on them
 * are in widgets/GuiWidgets.h
 ***************************************************************************/

#pragma once

#include <gccore.h>
#include "../drivers/Mesh.h"
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <exception>
#include <wchar.h>
#include <math.h>
#include <wiiuse/wpad.h>
#include <ogc/lwp_watchdog.h>

#include "../utils/FreeTypeGX.h"
#include "../video.h"
#include "../filelist.h"
#include "../input.h"
#include "../menu.h"
#include "../utils/3ds.h"

//#define gui_malloc malloc
//#define gui_free free
//#define gui_memalign memalign
//#define gui_strdup  strdup

#include "../utils/mem2_manager.h"
#define gui_malloc(x) mem2_malloc(x,MEM2_GUI)
#define gui_memalign(x,y) mem2_memalign(x,y,MEM2_GUI)
#define gui_free(x) mem2_free(x,MEM2_GUI)
#define gui_strdup(x) mem2_strdup(x,MEM2_GUI)

using namespace std;

extern FreeTypeGX *fontSystem[];
extern FreeTypeGX *fontSystemBold[];

// Up was pressed this frame: whether a list or window moved its highlight, and
// whether one was already at its top. Up at the top of a screen reaches the tab bar.
extern bool guiUpMoved;
extern bool guiUpAtTop;

// The highlight is somewhere outside the lists, so they show none of their
// own. Only one thing on the screen is highlighted at a time.
extern bool guiHideSelection;

// Whether the pointer is in use. Its signal drops out for a moment now and
// then, so it still counts until half a second has passed without it.
class GuiTrigger;
bool GuiPointerOn(GuiTrigger *t);

//!For handing a GUI colour to GX, until the video driver draws the GUI
inline GXColor ToGXColor(const PixelColor & c)
{
    return (GXColor){c.r, c.g, c.b, c.a};
}

enum class ALIGN_H
{
    LEFT,
    RIGHT,
    CENTRE
};

enum class ALIGN_V
{
    TOP,
    BOTTOM,
    MIDDLE
};

enum class STATE
{
    DEFAULT,
    SELECTED,
    CLICKED,
    HELD,
    DISABLED
};

enum class SCROLL
{
    NONE,
    HORIZONTAL
};

#include "GuiSound.h"
#include "GuiTrigger.h"
#include "GuiElement.h"
#include "GuiWindow.h"
#include "GuiImageData.h"
#include "GuiImage.h"
#include "GuiText.h"
#include "GuiTooltip.h"
#include "GuiButton.h"
