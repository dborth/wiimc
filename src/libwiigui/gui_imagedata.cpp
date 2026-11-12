/****************************************************************************
 * libwiigui
 *
 * Tantric 2009-2012
 *
 * gui_imagedata.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "../utils/pngu.h"
#include "../utils/jmemsrc.h"
#include "gui.h"

/**
 * Constructor for the GuiImageData class.
 */
GuiImageData::GuiImageData(const u8 * i)
{
    data = NULL;
    width = 0;
    height = 0;
    stretchWidth = 0;
    stretchHeight = 0;
    edgeX = 0;
    edgeY = 0;
    turns = 0;
    mirror = false;
    shade = 255;
    format = GX_TF_RGBA8;
    greyAllowed = true;
    fitW = 0;
    fitH = 0;

    if(i)
        LoadPNG(i);
}

GuiImageData::GuiImageData(const u8 * i, int s, u8 f, int fw, int fh)
{
    data = NULL;
    width = 0;
    height = 0;
    stretchWidth = 0;
    stretchHeight = 0;
    edgeX = 0;
    edgeY = 0;
    turns = 0;
    mirror = false;
    shade = 255;
    format = f;
    greyAllowed = false;
    fitW = fw;
    fitH = fh;

    if(!i || s < 8)
        return;

    if (i[0] == 0xFF && i[1] == 0xD8)
        LoadJPEG(i, s);
    else if (i[0] == 0x89 && i[1] == 'P' && i[2] == 'N' && i[3] == 'G')
        LoadPNG(i);
}

/**
 * Destructor for the GuiImageData class.
 */
GuiImageData::~GuiImageData()
{
    if(data)
    {
        gui_free(data);
        data = NULL;
    }
}

// overloaded new operator
void *GuiImageData::operator new(size_t size)
{
    void *p = gui_malloc(size);

    if (!p)
    {
        bad_alloc ba;
        throw ba;
    }
    return p;
}

// overloaded delete operator
void GuiImageData::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiImageData::operator new[](size_t size)
{
    void *p = gui_malloc(size);

    if (!p)
    {
        bad_alloc ba;
        throw ba;
    }
    return p;
}

// overloaded delete operator for arrays
void GuiImageData::operator delete[](void *p)
{
    gui_free(p);
}

void GuiImageData::SetData(u8 * i)
{
    data = i;
}

void GuiImageData::SetImage(const u8 * i, int s)
{
    if(!i)
        return;

    width = 0;
    height = 0;

    if (i[0] == 0xFF && i[1] == 0xD8)
        LoadJPEG(i, s);
    else if (i[0] == 0x89 && i[1] == 'P' && i[2] == 'N' && i[3] == 'G')
        LoadPNG(i);
}

void GuiImageData::LoadPNG(const u8 *i)
{
    // A format picked from the image may differ from the one the old memory
    // was sized for
    if(data && greyAllowed)
    {
        gui_free(data);
        data = NULL;
    }

    u8 f = GX_TF_RGBA8;
    data = DecodePNG(i, &width, &height, data, greyAllowed ? &f : NULL);
    format = f;
}

void GuiImageData::LoadJPEG(const u8 *i, int s)
{
    // A JPEG has no see-through parts, so it may take RGB565
    if(format != GX_TF_RGB565)
        format = GX_TF_RGBA8;
    data = DecodeJPEG(i, s, &width, &height, data, format, fitW, fitH);
}

u8 * GuiImageData::GetImage()
{
    return data;
}

void GuiImageData::SetStretch(int w, int h, int ex, int ey)
{
    stretchWidth = w;
    stretchHeight = h;
    edgeX = ex;
    edgeY = ey;
}

void GuiImageData::SetTurn(int quarterTurns, bool mirrored)
{
    turns = quarterTurns & 3;
    mirror = mirrored;
}

int GuiImageData::GetWidth()
{
    if(stretchWidth > 0)
        return stretchWidth;
    return (turns & 1) ? height : width;
}

int GuiImageData::GetHeight()
{
    if(stretchWidth > 0)
        return stretchHeight;
    return (turns & 1) ? width : height;
}

int GuiImageData::GetTurns()
{
    return turns;
}

bool GuiImageData::GetMirror()
{
    return mirror;
}

void GuiImageData::SetShade(u8 s)
{
    shade = s;
}

u8 GuiImageData::GetShade()
{
    return shade;
}

int GuiImageData::GetTextureWidth()
{
    return width;
}

int GuiImageData::GetTextureHeight()
{
    return height;
}

int GuiImageData::GetEdgeX()
{
    return stretchWidth > 0 ? edgeX : -1;
}

int GuiImageData::GetEdgeY()
{
    return stretchWidth > 0 ? edgeY : -1;
}

u8 GuiImageData::GetFormat()
{
    return format;
}
