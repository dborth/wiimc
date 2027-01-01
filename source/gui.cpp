/****************************************************************************
 * WiiMC
 *
 * gui.cpp
 * What the application adds around libgui
 ***************************************************************************/

#include "gui.h"
#include "utils/jmemsrc.h"

bool guiUpMoved = false;
bool guiUpAtTop = false;
bool guiHideSelection = false;

void InitImageDecoder()
{
    GuiImageData::setDecodeScratch(gui_memalign(32, GUI_DECODE_SCRATCH_SIZE), GUI_DECODE_SCRATCH_SIZE);
}

void FreeFont()
{
    delete fontSystem;
    fontSystem = NULL;
}

bool InitFont(const u8 *font, u32 size)
{
    FreeFont();
    fontSystem = new GuiTextRenderer(font, size, platform->getVideo()->getGlyphRenderer(),
        platform->getVideo()->getTextScaleX(), platform->getVideo()->getTextScaleY());
    return true;
}

bool GuiPointerOn(InputController *c)
{
    static u64 seen = 0;

    if(c->getPadData().validPointer)
    {
        seen = gettime();
        return true;
    }
    return seen && diff_usec(seen, gettime()) < 500000;
}

GuiImageData *LoadPicture(const u8 *data, int size, int fitW, int fitH)
{
    if(!data || size < 8)
        return NULL;

    if(data[0] == 0xFF && data[1] == 0xD8)
    {
        int w = 0, h = 0;
        u8 *texture = DecodeJPEG(data, size, &w, &h, NULL, GX_TF_RGBA8, fitW, fitH);

        if(!texture)
            return NULL;

        return new GuiImageData(texture, w, h);
    }

    if(data[0] != 0x89 || data[1] != 'P' || data[2] != 'N' || data[3] != 'G')
        return NULL;

    GuiImageData *image = new GuiImageData(data, fitW, fitH);

    if(!image->getTexture())
    {
        delete image;
        return NULL;
    }
    return image;
}
