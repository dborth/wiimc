/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiText.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "Gui.h"
#include "../utils/gettext.h"

static PixelColor presetColor = (PixelColor){255, 255, 255, 255};
static int currentSize = 0;
static int presetSize = 0;
static int presetMaxWidth = 0;
static ALIGN_H presetAlignmentHor = ALIGN_H::LEFT;
static ALIGN_V presetAlignmentVert = ALIGN_V::TOP;
static u16 presetStyle = 0;

#define TEXT_SCROLL_DELAY           8
#define TEXT_SCROLL_INITIAL_DELAY   6


/**
 * Constructor for the GuiText class.
 */
GuiText::GuiText(const char * t, int s, PixelColor c)
{
    origText = NULL;
    text = NULL;
    size = s;
    color = c;
    alpha = c.a;
    style = FTGX_JUSTIFY_CENTER | FTGX_ALIGN_MIDDLE;
    bold = false;
    maxWidth = 0;
    wrap = false;
    textDynNum = 0;
    textScroll = SCROLL::NONE;
    textScrollPos = 0;
    textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;
    textScrollDelay = TEXT_SCROLL_DELAY;

    alignmentHor = ALIGN_H::CENTRE;
    alignmentVert = ALIGN_V::MIDDLE;

    if(t)
    {
        origText = gui_strdup(t);
        text = this->toWchar(gettext(t));
    }

    for(int i=0; i < 20; i++)
        textDyn[i] = NULL;
}

/**
 * Constructor for the GuiText class, uses presets
 */
GuiText::GuiText(const char * t)
{
    origText = NULL;
    text = NULL;
    size = presetSize;
    color = presetColor;
    alpha = presetColor.a;
    style = presetStyle;
    bold = false;
    maxWidth = presetMaxWidth;
    wrap = false;
    textDynNum = 0;
    textScroll = SCROLL::NONE;
    textScrollPos = 0;
    textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;
    textScrollDelay = TEXT_SCROLL_DELAY;

    alignmentHor = presetAlignmentHor;
    alignmentVert = presetAlignmentVert;

    if(t)
    {
        origText = gui_strdup(t);
        text = this->toWchar(gettext(t));
    }

    for(int i=0; i < 20; i++)
        textDyn[i] = NULL;
}

/**
 * Destructor for the GuiText class.
 */
GuiText::~GuiText()
{
    if(origText)
        gui_free(origText);
    if(text)
        delete[] text;

    for(int i=0; i < textDynNum; i++)
        if(textDyn[i])
            delete[] textDyn[i];
}

// overloaded new operator
void *GuiText::operator new(size_t size)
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
void GuiText::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiText::operator new[](size_t size)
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
void GuiText::operator delete[](void *p)
{
    gui_free(p);
}

wchar_t* GuiText::toWchar(const char* t)
{
    wchar_t *str = new wchar_t[strlen(t) + 1];

    if(!str)
        return NULL;

    int bt = mbstowcs(str, t, strlen(t));
    if (bt > 0)
    {
        str[bt] = (wchar_t)'\0';
        return str;
    }

    wchar_t *temp = str;
    while((*temp++ = *t++));
    return str;
}

void GuiText::setText(const char * t)
{
    if(t && origText && strcmp(t, origText) == 0)
        return;

    if(origText)
        gui_free(origText);
    if(text)
        delete[] text;

    for(int i=0; i < textDynNum; i++)
        if(textDyn[i])
            delete[] textDyn[i];

    origText = NULL;
    text = NULL;
    textDynNum = 0;
    textScrollPos = 0;
    textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;

    if(t)
    {
        origText = gui_strdup(t);
        text = this->toWchar(gettext(t));
    }
}

void GuiText::setWText(wchar_t * t)
{
    if(origText)
        gui_free(origText);
    if(text)
        delete[] text;

    for(int i=0; i < textDynNum; i++)
        if(textDyn[i])
            delete[] textDyn[i];

    origText = NULL;
    text = NULL;
    textDynNum = 0;
    textScrollPos = 0;
    textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;

    if(t)
    {
        text = new wchar_t[wcslen(t) + 1];
        wcscpy(text, t);
    }
}

int GuiText::getLength()
{
    if(!text)
        return 0;

    return wcslen(text);
}

void GuiText::setPresets(int sz, PixelColor c, int w, u16 s, ALIGN_H h, ALIGN_V v)
{
    presetSize = sz;
    presetColor = c;
    presetStyle = s;
    presetMaxWidth = w;
    presetAlignmentHor = h;
    presetAlignmentVert = v;
}

void GuiText::setFontSize(int s)
{
    size = s;
}

void GuiText::setMaxWidth(int width)
{
    maxWidth = width;

    for(int i=0; i < textDynNum; i++)
    {
        if(textDyn[i])
        {
            delete[] textDyn[i];
            textDyn[i] = NULL;
        }
    }

    textDynNum = 0;
}

int GuiText::getTextWidth()
{
    if(!text)
        return 0;

    if(currentSize != size)
    {
        ChangeFontSize(size);
        currentSize = size;
    }
    return font(size)->getWidth(text);
}

void GuiText::setWrap(bool w, int width)
{
    wrap = w;
    maxWidth = width;

    for(int i=0; i < textDynNum; i++)
    {
        if(textDyn[i])
        {
            delete[] textDyn[i];
            textDyn[i] = NULL;
        }
    }

    textDynNum = 0;
}

void GuiText::setScroll(SCROLL s)
{
    if(textScroll == s)
        return;

    for(int i=0; i < textDynNum; i++)
    {
        if(textDyn[i])
        {
            delete[] textDyn[i];
            textDyn[i] = NULL;
        }
    }

    textDynNum = 0;

    textScroll = s;
    textScrollPos = 0;
    textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;
    textScrollDelay = TEXT_SCROLL_DELAY;
}

void GuiText::setColor(PixelColor c)
{
    color = c;
    alpha = c.a;
}

void GuiText::setStyle(u16 s)
{
    style = s;
}

void GuiText::setBold(bool b)
{
    bold = b;
}

FreeTypeGX *GuiText::font(int s)
{
    FreeTypeGX **fonts = bold ? fontSystemBold : fontSystem;

    if(!fonts[s])
        fonts[s] = new FreeTypeGX(s, bold);

    return fonts[s];
}

void GuiText::setAlignment(ALIGN_H hor, ALIGN_V vert)
{
    style = 0;

    switch(hor)
    {
        case ALIGN_H::LEFT:
            style |= FTGX_JUSTIFY_LEFT;
            break;
        case ALIGN_H::RIGHT:
            style |= FTGX_JUSTIFY_RIGHT;
            break;
        default:
            style |= FTGX_JUSTIFY_CENTER;
            break;
    }
    switch(vert)
    {
        case ALIGN_V::TOP:
            style |= FTGX_ALIGN_TOP;
            break;
        case ALIGN_V::BOTTOM:
            style |= FTGX_ALIGN_BOTTOM;
            break;
        default:
            style |= FTGX_ALIGN_MIDDLE;
            break;
    }

    alignmentHor = hor;
    alignmentVert = vert;
}

void GuiText::resetText()
{
    if(!origText)
        return;
    if(text)
        delete[] text;

    text = this->toWchar(gettext(origText));

    for(int i=0; i < textDynNum; i++)
    {
        if(textDyn[i])
        {
            delete[] textDyn[i];
            textDyn[i] = NULL;
        }
    }

    textDynNum = 0;
    currentSize = 0;
}

/**
 * Draw the text on screen
 */
void GuiText::draw()
{
    if(!text)
        return;

    if(!this->isVisible())
        return;

    PixelColor c = color;
    c.a = this->getAlpha();

    int newSize = size*this->getScale();

    if(newSize > MAX_FONT_SIZE)
        newSize = MAX_FONT_SIZE;

    if(newSize != currentSize)
    {
        ChangeFontSize(newSize);
        currentSize = newSize;
    }

    if(maxWidth == 0)
    {
        font(currentSize)->drawText(this->getLeft(), this->getTop(), text, ToGXColor(c), style);
        this->updateEffects();
        return;
    }

    u32 textlen = wcslen(text);

    if(textlen == 0)
        return;

    if(wrap)
    {
        if(textDynNum == 0)
        {
            u32 n = 0, ch = 0;
            int linenum = 0;
            int lastSpace = -1;
            int lastSpaceIndex = -1;

            while(ch < textlen && linenum < 20)
            {
                if(n == 0)
                    textDyn[linenum] = new wchar_t[textlen + 1];

                if(!textDyn[linenum])
                    return;

                textDyn[linenum][n] = text[ch];
                textDyn[linenum][n+1] = 0;

                if(text[ch] == ' ' || ch == textlen-1)
                {
                    if(font(currentSize)->getWidth(textDyn[linenum]) > maxWidth)
                    {
                        if(lastSpace >= 0)
                        {
                            textDyn[linenum][lastSpaceIndex] = 0; // discard space, and everything after
                            ch = lastSpace; // go backwards to the last space
                            lastSpace = -1; // we have used this space
                            lastSpaceIndex = -1;
                        }
                        ++linenum;
                        n = -1;
                    }
                    else if(ch == textlen-1)
                    {
                        ++linenum;
                    }
                }
                if(text[ch] == ' ' && n >= 0)
                {
                    lastSpace = ch;
                    lastSpaceIndex = n;
                }
                ++ch;
                ++n;
            }
            textDynNum = linenum;
        }

        int lineheight = newSize + 6;
        int voffset = 0;

        if(alignmentVert == ALIGN_V::MIDDLE)
            voffset = (lineheight >> 1) * (1-textDynNum);

        int left = this->getLeft();
        int top  = this->getTop() + voffset;

        for(int i=0; i < textDynNum; ++i)
            font(currentSize)->drawText(left, top+i*lineheight, textDyn[i], ToGXColor(c), style);
    }
    else
    {
        if(textDynNum == 0)
        {
            textDyn[0] = new wchar_t[textlen + 1];
            wcscpy(textDyn[0], text);

            if(!textDyn[0])
                return;

            textDynNum = 1;

            int len = textlen;

            while(len > 0 && font(currentSize)->getWidth(textDyn[0]) > maxWidth)
                textDyn[0][--len] = 0;
        }

        if(textScroll == SCROLL::HORIZONTAL)
        {
            if(font(currentSize)->getWidth(text) > maxWidth && (FrameTimer % textScrollDelay == 0))
            {
                if(textScrollInitialDelay)
                {
                    --textScrollInitialDelay;
                }
                else
                {
                    ++textScrollPos;
                    if((u32)textScrollPos > textlen-1)
                    {
                        textScrollPos = 0;
                        textScrollInitialDelay = TEXT_SCROLL_INITIAL_DELAY;
                    }

                    wcscpy(textDyn[0], &text[textScrollPos]);
                    u32 dynlen = wcslen(textDyn[0]);

                    if(dynlen+2 < textlen)
                    {
                        textDyn[0][dynlen] = ' ';
                        textDyn[0][dynlen+1] = ' ';
                        textDyn[0][dynlen+2] = 0;
                        dynlen += 2;
                    }

                    if(font(currentSize)->getWidth(textDyn[0]) > maxWidth)
                    {
                        while(dynlen > 0 && font(currentSize)->getWidth(textDyn[0]) > maxWidth)
                            textDyn[0][--dynlen] = 0;
                    }
                    else
                    {
                        int i = 0;

                        while(font(currentSize)->getWidth(textDyn[0]) < maxWidth && dynlen+1 < textlen)
                        {
                            textDyn[0][dynlen] = text[i++];
                            textDyn[0][++dynlen] = 0;
                        }

                        if(font(currentSize)->getWidth(textDyn[0]) > maxWidth)
                            textDyn[0][dynlen-2] = 0;
                        else
                            textDyn[0][dynlen-1] = 0;
                    }
                }
            }
        }
        font(currentSize)->drawText(this->getLeft(), this->getTop(), textDyn[0], ToGXColor(c), style);
    }
    this->updateEffects();
}
