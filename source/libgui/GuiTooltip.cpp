/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiTooltip.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "Gui.h"

static GuiImageData *tooltipLeft = NULL;
static GuiImageData *tooltipTile = NULL;
static GuiImageData *tooltipRight = NULL;

/**
 * Constructor for the GuiTooltip class.
 */
GuiTooltip::GuiTooltip(const char *t)
{
    if(tooltipLeft == NULL)
    {
        tooltipLeft = new GuiImageData(tooltip_left_png);
        tooltipTile = new GuiImageData(tooltip_tile_png);
        tooltipRight = new GuiImageData(tooltip_left_png);
        tooltipRight->setTurn(0, true);
    }

    leftImage.setImage(tooltipLeft);
    tileImage.setImage(tooltipTile);
    rightImage.setImage(tooltipRight);

    height = leftImage.getHeight();

    text = NULL;
    if(t)
        setText(t);

    leftImage.setParent(this);
    tileImage.setParent(this);
    rightImage.setParent(this);
    text->setParent(this);

    time1 = 0;
    time2 = 0;
}

/*
 * Destructor for the GuiTooltip class.
 */
GuiTooltip::~GuiTooltip()
{
    if(text)
        delete text;
}

// overloaded new operator
void *GuiTooltip::operator new(size_t size)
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
void GuiTooltip::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiTooltip::operator new[](size_t size)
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
void GuiTooltip::operator delete[](void *p)
{
    gui_free(p);
}

float GuiTooltip::getScale()
{
    return (xscale * scaleDyn);
}

/* !Sets the text of the GuiTooltip element
 * !\param t Text
 */
void GuiTooltip::setText(const char * t)
{
    if(text)
    {
        delete text;
        text = NULL;
    }

    if(!t)
        return;

    text = new GuiText(t, 16, (PixelColor){0, 0, 0, 255});
    text->setParent(this);

    int tile = ((float)text->getTextWidth() / (float)tileImage.getWidth()) + 1;

    if(tile < 0)
        tile = 0;

    tileImage.setPosition(leftImage.getWidth(), 0);
    tileImage.setTile(tile);
    rightImage.setPosition(leftImage.getWidth() + tile * tileImage.getWidth(), 0);
    width = leftImage.getWidth() + tile * tileImage.getWidth() + rightImage.getWidth();
}

void GuiTooltip::resetText()
{
    if(text)
        text->resetText();

    int tile = ((float)text->getTextWidth() / (float)tileImage.getWidth()) + 1;

    if(tile < 0)
        tile = 0;

    tileImage.setTile(tile);
    rightImage.setPosition(leftImage.getWidth() + tile * tileImage.getWidth(), 0);
    width = leftImage.getWidth() + tile * tileImage.getWidth() + rightImage.getWidth();
}

/*
 * Draws the tooltip
 */
void GuiTooltip::drawTooltip()
{
    if(!text || !this->isVisible() || !parentElement)
        return;

    if(parentElement->getState() == STATE::SELECTED)
    {
        if (time2 == 0)
        {
            time(&time1);
            time2 = time1;
        }
        if(time1 != 0)
            time(&time1);

        if(time1 == 0 || difftime(time1, time2) >= 1.0)
        {
            if(time1 != 0)
                setEffect(EFFECT::FADE, 20);
            time1 = 0;
            goto draw;
        }
    }
    else
    {
        if(time2 != 0 && time1 == 0)
            setEffect(EFFECT::FADE, -20);
        time2 = 0;
    }

    if(getEffect())
    {
        draw:
        leftImage.draw();
        tileImage.draw();
        rightImage.draw();
        text->draw();
    }

    this->updateEffects();
}
