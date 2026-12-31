/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiImage.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "Gui.h"

static u64 timeprev;
static u64 now;

/**
 * Constructor for the GuiImage class.
 */
GuiImage::GuiImage()
{
    image = NULL;
    width = 0;
    height = 0;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    imageangle = 0;
    tile = -1;
    tileVertical = -1;
    stripe = 0;
    imgType = IMAGE::DATA;
    format = GX_TF_RGBA8;
}

GuiImage::GuiImage(GuiImageData * img)
{
    image = NULL;
    width = 0;
    height = 0;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    if(img)
    {
        image = img->getImage();
        width = img->getWidth();
        height = img->getHeight();
        format = img->getFormat();
        texWidth = img->getTextureWidth();
        texHeight = img->getTextureHeight();
        edgeX = img->getEdgeX();
        edgeY = img->getEdgeY();
        turns = img->getTurns();
        mirror = img->getMirror();
        shade = img->getShade();
    }
    imageangle = 0;
    tile = -1;
    tileVertical = -1;
    stripe = 0;
    imgType = IMAGE::DATA;
}

GuiImage::GuiImage(u8 * img, int w, int h)
{
    if(img) DCFlushRange(img, w*h*4);
    image = img;
    width = w;
    height = h;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    imageangle = 0;
    tile = -1;
    tileVertical = -1;
    stripe = 0;
    imgType = IMAGE::TEXTURE;
    format = GX_TF_RGBA8;
}

GuiImage::GuiImage(int w, int h, PixelColor c)
{
    image = (u8 *)gui_memalign (32, w * h << 2);
    width = w;
    height = h;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    imageangle = 0;
    tile = -1;
    tileVertical = -1;
    stripe = 0;
    imgType = IMAGE::COLOR;
    format = GX_TF_RGBA8;

    if(!image)
        return;

    int x, y;
    GXColor premultiplied = Menu_Premultiply(ToGXColor(c));
    c = (PixelColor){premultiplied.r, premultiplied.g, premultiplied.b, premultiplied.a};

    for(y=0; y < h; ++y)
    {
        for(x=0; x < w; ++x)
        {
            this->setPixel(x, y, c);
        }
    }
    int len = w * h << 2;
    if(len%32) len += (32-len%32);
    DCFlushRange(image, len);
}

/**
 * Destructor for the GuiImage class.
 */
GuiImage::~GuiImage()
{
    if(imgType == IMAGE::COLOR && image)
        gui_free(image);
}

// overloaded new operator
void *GuiImage::operator new(size_t size)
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
void GuiImage::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiImage::operator new[](size_t size)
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
void GuiImage::operator delete[](void *p)
{
    gui_free(p);
}

u8 * GuiImage::getImage()
{
    return image;
}

void GuiImage::setImage(GuiImageData * img)
{
    image = NULL;
    width = 0;
    height = 0;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    if(img)
    {
        image = img->getImage();
        width = img->getWidth();
        height = img->getHeight();
        format = img->getFormat();
        texWidth = img->getTextureWidth();
        texHeight = img->getTextureHeight();
        edgeX = img->getEdgeX();
        edgeY = img->getEdgeY();
        turns = img->getTurns();
        mirror = img->getMirror();
        shade = img->getShade();
    }
    imgType = IMAGE::DATA;
}

void GuiImage::setImage(u8 * img, int w, int h)
{
    image = NULL;
    width = 0;
    height = 0;
    edgeX = -1;
    turns = 0;
    mirror = false;
    shade = 255;
    if(img)
    {
        DCFlushRange(img, w*h*4);
        image = img;
        width = w;
        height = h;
        imgType = IMAGE::TEXTURE;
        format = GX_TF_RGBA8;
    }
}

void GuiImage::setAngle(float a)
{
    imageangle = a;
}

void GuiImage::setTile(int t)
{
    tile = t;
}

void GuiImage::setTileVertical(int t)
{
    tileVertical = t;
}

void GuiImage::setStretch(int w, int h, int ex, int ey)
{
    width = w;
    height = h;
    edgeX = ex;
    edgeY = ey;
}

PixelColor GuiImage::getPixel(int x, int y)
{
    if(!image || this->getWidth() <= 0 || x < 0 || y < 0)
        return (PixelColor){0, 0, 0, 0};

    u32 offset = (((y >> 2)<<4)*this->getWidth()) + ((x >> 2)<<6) + (((y%4 << 2) + x%4 ) << 1);
    PixelColor color;
    color.a = *(image+offset);
    color.r = *(image+offset+1);
    color.g = *(image+offset+32);
    color.b = *(image+offset+33);
    return color;
}

void GuiImage::setPixel(int x, int y, PixelColor color)
{
    if(!image || this->getWidth() <= 0 || x < 0 || y < 0)
        return;

    u32 offset = (((y >> 2)<<4)*this->getWidth()) + ((x >> 2)<<6) + (((y%4 << 2) + x%4 ) << 1);
    *(image+offset) = color.a;
    *(image+offset+1) = color.r;
    *(image+offset+32) = color.g;
    *(image+offset+33) = color.b;
}

void GuiImage::setStripe(int s)
{
    stripe = s;
}

void GuiImage::colorStripe(int shift)
{
    PixelColor color;
    int x, y=0;
    int alt = 0;

    int thisHeight =  this->getHeight();
    int thisWidth =  this->getWidth();

    for(; y < thisHeight; ++y)
    {
        if(y % 3 == 0)
            alt ^= 1;

        if(alt)
        {
            for(x=0; x < thisWidth; ++x)
            {
                color = getPixel(x, y);

                if(color.r < 255-shift)
                    color.r += shift;
                else
                    color.r = 255;
                if(color.g < 255-shift)
                    color.g += shift;
                else
                    color.g = 255;
                if(color.b < 255-shift)
                    color.b += shift;
                else
                    color.b = 255;

                color.a = 255;
                setPixel(x, y, color);
            }
        }
        else
        {
            for(x=0; x < thisWidth; ++x)
            {
                color = getPixel(x, y);

                if(color.r > shift)
                    color.r -= shift;
                else
                    color.r = 0;
                if(color.g > shift)
                    color.g -= shift;
                else
                    color.g = 0;
                if(color.b > shift)
                    color.b -= shift;
                else
                    color.b = 0;

                color.a = 255;
                setPixel(x, y, color);
            }
        }
    }
}

/**
 * Draw the button on screen
 */
void GuiImage::draw()
{
    if(!image || width == 0 || height == 0 || !this->isVisible() || tile == 0)
        return;

    float currScaleX = this->getScaleX();
    float currScaleY = this->getScaleY();
    int currLeft = this->getLeft();
    int currTop = this->getTop();
    int alpha = this->getAlpha();

    // A mirrored or turned image is drawn around the centre of the space it
    // takes on screen. After a quarter turn the texture's sides and scales
    // run the other way.
    int drawLeft = currLeft, drawTop = currTop;
    int drawWidth = width, drawHeight = height;
    float drawScaleX = currScaleX, drawScaleY = currScaleY;

    if(turns & 1)
    {
        drawWidth = height;
        drawHeight = width;
        drawLeft += (width - height) / 2;
        drawTop += (height - width) / 2;
        drawScaleX = currScaleY;
        drawScaleY = currScaleX;
    }
    if(mirror)
        drawScaleX = -drawScaleX;

    float angle = imageangle + 90.0f * turns;

    if(edgeX >= 0)
    {
        Menu_DrawImgStretched(currLeft, currTop, width, height, image, texWidth, texHeight, edgeX, edgeY, currScaleX, currScaleY, alpha, format, shade);
    }
    else if(tile >= 0)
    {
        for(int i=0; i<tile; ++i)
        {
            Menu_DrawImg(drawLeft+width*i, drawTop, drawWidth, drawHeight, image, angle, drawScaleX, drawScaleY, alpha, format, shade);
        }
    }
    else if(tileVertical >= 0)
    {
        for(int i=0; i<tileVertical; ++i)
        {
            Menu_DrawImg(drawLeft, drawTop+height*i, drawWidth, drawHeight, image, angle, drawScaleX, drawScaleY, alpha, format, shade);
        }
    }
    else
    {
        Menu_DrawImg(drawLeft, drawTop, drawWidth, drawHeight, image, angle, drawScaleX, drawScaleY, alpha, format, shade);
    }

    if(stripe > 0)
    {
        int thisHeight = this->getHeight();
        int thisWidth = this->getWidth();
        for(int y=0; y < thisHeight; y+=6)
            Menu_DrawRectangle(currLeft,currTop+y,thisWidth,3,(GXColor){0, 0, 0, stripe},1);
    }
    this->updateEffects();

    if(effects & EFFECT::ROTATE)
    {
        if(effectAmount == 0)
        {
            effects = 0;
            imageangle = 0;
            return;
        }

        now = gettime();

        if(diff_usec(timeprev, now) > (u32)(effectAmount*1000))
        {
            timeprev = now;

            imageangle+=45.0f;
            if(imageangle >= 360.0f)
                imageangle = 0;
        }
    }
}
