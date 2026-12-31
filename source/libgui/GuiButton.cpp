/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiButton.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "Gui.h"
/**
 * Constructor for the GuiButton class.
 */

GuiButton::GuiButton(int w, int h)
{
    width = w;
    height = h;
    image = NULL;
    imageOver = NULL;
    imageHold = NULL;
    imageClick = NULL;
    icon = NULL;
    iconOver = NULL;
    iconHold = NULL;
    iconClick = NULL;

    for(int i=0; i < 4; i++)
    {
        label[i] = NULL;
        labelOver[i] = NULL;
        labelHold[i] = NULL;
        labelClick[i] = NULL;
    }

    soundOver = NULL;
    soundHold = NULL;
    soundClick = NULL;
    tooltip = NULL;
    selectable = true;
    holdable = false;
    clickable = true;
}

/**
 * Destructor for the GuiButton class.
 */
GuiButton::~GuiButton()
{
}

// overloaded new operator
void *GuiButton::operator new(size_t size)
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
void GuiButton::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiButton::operator new[](size_t size)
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
void GuiButton::operator delete[](void *p)
{
    gui_free(p);
}

void GuiButton::setImage(GuiImage* img)
{
    image = img;
    if(img) img->setParent(this);
}
void GuiButton::setImageOver(GuiImage* img)
{
    imageOver = img;
    if(img) img->setParent(this);
}
void GuiButton::setImageHold(GuiImage* img)
{
    imageHold = img;
    if(img) img->setParent(this);
}
void GuiButton::setImageClick(GuiImage* img)
{
    imageClick = img;
    if(img) img->setParent(this);
}
void GuiButton::setIcon(GuiImage* img)
{
    icon = img;
    if(img) img->setParent(this);
}
void GuiButton::setIconOver(GuiImage* img)
{
    iconOver = img;
    if(img) img->setParent(this);
}
void GuiButton::setIconHold(GuiImage* img)
{
    iconHold = img;
    if(img) img->setParent(this);
}
void GuiButton::setIconClick(GuiImage* img)
{
    iconClick = img;
    if(img) img->setParent(this);
}
void GuiButton::setLabel(GuiText* txt, int n)
{
    label[n] = txt;
    if(txt) txt->setParent(this);
}
void GuiButton::setLabelOver(GuiText* txt, int n)
{
    labelOver[n] = txt;
    if(txt) txt->setParent(this);
}
void GuiButton::setLabelHold(GuiText* txt, int n)
{
    labelHold[n] = txt;
    if(txt) txt->setParent(this);
}
void GuiButton::setLabelClick(GuiText* txt, int n)
{
    labelClick[n] = txt;
    if(txt) txt->setParent(this);
}
void GuiButton::setSoundOver(GuiSound * snd)
{
    soundOver = snd;
}
void GuiButton::setSoundHold(GuiSound * snd)
{
    soundHold = snd;
}
void GuiButton::setSoundClick(GuiSound * snd)
{
    soundClick = snd;
}
void GuiButton::setTooltip(GuiTooltip* t)
{
    tooltip = t;
    if(t)
        tooltip->setParent(this);
}

/**
 * Draw the button on screen
 */
void GuiButton::draw()
{
    if(!this->isVisible())
        return;

    if(state == STATE_SELECTED || state == STATE_HELD)
    {
        if(imageOver)
            imageOver->draw();
        else if(image) // draw image
            image->draw();

        if(iconOver)
            iconOver->draw();
        else if(icon) // draw icon
            icon->draw();

        // draw text
        for(int i=0; i < 4; i++)
        {
            if(labelOver[i])
                labelOver[i]->draw();
            else if(label[i])
                label[i]->draw();
        }
    }
    else
    {
        if(image) // draw image
            image->draw();
        if(icon) // draw icon
            icon->draw();

        // draw text
        for(int i=0; i < 4; i++)
        {
            if(label[i])
                label[i]->draw();
        }
    }
    this->updateEffects();
}

void GuiButton::drawTooltip()
{
    if(tooltip)
        tooltip->drawTooltip();
}

void GuiButton::resetText()
{
    for(int i=0; i<4; i++)
    {
        if(label[i])
            label[i]->resetText();
        if(labelOver[i])
            labelOver[i]->resetText();
    }
    if(tooltip)
        tooltip->resetText();
}

void GuiButton::update(GuiTrigger * t)
{
    if(state == STATE_CLICKED || state == STATE_DISABLED || !t)
        return;
    else if(parentElement && parentElement->getState() == STATE_DISABLED)
        return;

    // cursor
    if(this->isClickable() || this->isHoldable())
    {
        if(t->wpad->ir.valid && this->isInside(t->wpad->ir.x, t->wpad->ir.y))
        {
            if(state == STATE_DEFAULT) // we weren't on the button before!
            {
                this->setState(STATE_SELECTED, t->chan);

                if(this->isRumble())
                    RequestRumble(t->chan);

                //if(soundOver)
                //  soundOver->play();

                if(effectsOver && !effects)
                {
                    // initiate effects
                    effects = effectsOver;
                    effectAmount = effectAmountOver;
                    effectTarget = effectTargetOver;
                }
            }
        }
        else if(state == STATE_SELECTED &&
            ((stateChan == t->chan && stateChan != -1) ||
            (stateChan == -1 && t->wpad->ir.valid)))
        {
            // the pointer wins: while it's on screen, a D-pad highlight it
            // isn't over goes too, so only one button is ever lit
            this->resetState();
        }
    }

    if(state == STATE_DEFAULT && effectsOver > 0 && effectTarget == effectTargetOver && effectAmount == effectAmountOver)
    {
        // initiate effects (in reverse)
        effects = effectsOver;
        effectAmount = -effectAmountOver;
        effectTarget = 100;
    }
    else if((state == STATE_SELECTED || state == STATE_HELD) && effectsOver > 0 &&
        (effects == 0 || effects == effectsOver) &&
        !(effectTarget == effectTargetOver && effectAmount == effectAmountOver))
    {
        // A highlight from the d-pad grows the button as the pointer does
        effects = effectsOver;
        effectAmount = effectAmountOver;
        effectTarget = effectTargetOver;
    }

    // button triggers
    if(this->isClickable())
    {
        s32 wm_btns, wm_btns_trig, cc_btns, cc_btns_trig;
        for(int i=0; i<2; i++)
        {
            if(trigger[i] && (trigger[i]->chan == -1 || trigger[i]->chan == t->chan))
            {
                // higher 16 bits only (wiimote)
                wm_btns = t->wpad->btns_d << 16;
                wm_btns_trig = trigger[i]->wpad->btns_d << 16;

                // lower 16 bits only (classic controller)
                cc_btns = t->wpad->btns_d >> 16;
                cc_btns_trig = trigger[i]->wpad->btns_d >> 16;

                if(
                    (t->wpad->btns_d > 0 &&
                    (wm_btns == wm_btns_trig ||
                    (cc_btns == cc_btns_trig && t->wpad->exp.type == EXP_CLASSIC))) ||
                    (t->pad.btns_d == trigger[i]->pad.btns_d && t->pad.btns_d > 0) ||
                    (t->cpad.data.down == trigger[i]->cpad.data.down && t->cpad.data.down > 0))
                {
                    if(t->chan == stateChan || stateChan == -1)
                    {
                        if(state == STATE_SELECTED)
                        {
                            if(!t->wpad->ir.valid ||    this->isInside(t->wpad->ir.x, t->wpad->ir.y))
                            {
                                this->setState(STATE_CLICKED, t->chan);

                                //if(soundClick)
                                //  soundClick->play();
                            }
                        }
                        else if(trigger[i]->type == TRIGGER_BUTTON_ONLY)
                        {
                            this->setState(STATE_CLICKED, t->chan);
                        }
                        else if(trigger[i]->type == TRIGGER_BUTTON_ONLY_IN_FOCUS &&
                                parentElement->isFocused())
                        {
                            this->setState(STATE_CLICKED, t->chan);
                        }
                    }
                }
            }
        }
    }

    if(this->isHoldable())
    {
        bool held = false;
        s32 wm_btns, wm_btns_h, wm_btns_trig, cc_btns, cc_btns_h, cc_btns_trig;

        for(int i=0; i<2; i++)
        {
            if(trigger[i] && (trigger[i]->chan == -1 || trigger[i]->chan == t->chan))
            {
                // higher 16 bits only (wiimote)
                wm_btns = t->wpad->btns_d << 16;
                wm_btns_h = t->wpad->btns_h << 16;
                wm_btns_trig = trigger[i]->wpad->btns_h << 16;

                // lower 16 bits only (classic controller)
                cc_btns = t->wpad->btns_d >> 16;
                cc_btns_h = t->wpad->btns_h >> 16;
                cc_btns_trig = trigger[i]->wpad->btns_h >> 16;

                if(
                    (t->wpad->btns_d > 0 &&
                    (wm_btns == wm_btns_trig ||
                    (cc_btns == cc_btns_trig && t->wpad->exp.type == EXP_CLASSIC))) ||
                    (t->pad.btns_d == trigger[i]->pad.btns_h && t->pad.btns_d > 0) ||
                    (t->cpad.data.down == trigger[i]->cpad.data.held && t->cpad.data.held > 0))
                {
                    if(trigger[i]->type == TRIGGER_HELD && state == STATE_SELECTED &&
                        (t->chan == stateChan || stateChan == -1))
                        this->setState(STATE_CLICKED, t->chan);
                }

                if(
                    (t->wpad->btns_h > 0 &&
                    (wm_btns_h == wm_btns_trig ||
                    (cc_btns_h == cc_btns_trig && t->wpad->exp.type == EXP_CLASSIC))) ||
                    (t->pad.btns_h == trigger[i]->pad.btns_h && t->pad.btns_h > 0) ||
                    (t->cpad.data.held == trigger[i]->cpad.data.held && t->cpad.data.held > 0))
                {
                    if(trigger[i]->type == TRIGGER_HELD)
                        held = true;
                }

                if(!held && state == STATE_HELD && stateChan == t->chan)
                {
                    this->resetState();
                }
                else if(held && state == STATE_CLICKED && stateChan == t->chan)
                {
                    this->setState(STATE_HELD, t->chan);
                }
            }
        }
    }

    if(updateCB)
        updateCB(this);
}
