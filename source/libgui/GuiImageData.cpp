/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiImageData.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "../utils/pngu.h"
#include "../utils/jmemsrc.h"
#include "Gui.h"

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
        loadPNG(i);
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
        loadJPEG(i, s);
    else if (i[0] == 0x89 && i[1] == 'P' && i[2] == 'N' && i[3] == 'G')
        loadPNG(i);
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

void GuiImageData::setData(u8 * i)
{
    data = i;
}

void GuiImageData::setImage(const u8 * i, int s)
{
    if(!i)
        return;

    width = 0;
    height = 0;

    if (i[0] == 0xFF && i[1] == 0xD8)
        loadJPEG(i, s);
    else if (i[0] == 0x89 && i[1] == 'P' && i[2] == 'N' && i[3] == 'G')
        loadPNG(i);
}

void GuiImageData::loadPNG(const u8 *i)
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

void GuiImageData::loadJPEG(const u8 *i, int s)
{
    // A JPEG has no see-through parts, so it may take RGB565
    if(format != GX_TF_RGB565)
        format = GX_TF_RGBA8;
    data = DecodeJPEG(i, s, &width, &height, data, format, fitW, fitH);
}

u8 * GuiImageData::getImage()
{
    return data;
}

void GuiImageData::setStretch(int w, int h, int ex, int ey)
{
    stretchWidth = w;
    stretchHeight = h;
    edgeX = ex;
    edgeY = ey;
}

void GuiImageData::setTurn(int quarterTurns, bool mirrored)
{
    turns = quarterTurns & 3;
    mirror = mirrored;
}

int GuiImageData::getWidth()
{
    if(stretchWidth > 0)
        return stretchWidth;
    return (turns & 1) ? height : width;
}

int GuiImageData::getHeight()
{
    if(stretchWidth > 0)
        return stretchHeight;
    return (turns & 1) ? width : height;
}

int GuiImageData::getTurns()
{
    return turns;
}

bool GuiImageData::getMirror()
{
    return mirror;
}

void GuiImageData::setShade(u8 s)
{
    shade = s;
}

u8 GuiImageData::getShade()
{
    return shade;
}

int GuiImageData::getTextureWidth()
{
    return width;
}

int GuiImageData::getTextureHeight()
{
    return height;
}

int GuiImageData::getEdgeX()
{
    return stretchWidth > 0 ? edgeX : -1;
}

int GuiImageData::getEdgeY()
{
    return stretchWidth > 0 ? edgeY : -1;
}

u8 GuiImageData::getFormat()
{
    return format;
}
