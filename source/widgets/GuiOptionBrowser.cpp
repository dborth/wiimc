/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiOptionBrowser.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "GuiWidgets.h"
#include "filebrowser.h"

/**
 * Constructor for the GuiOptionBrowser class.
 */
GuiOptionBrowser::GuiOptionBrowser(int w, int s, OptionList * l)
{
    width = w;
    height = s*32;
    size = s;
    options = l;
    selectable = true;
    listOffset = this->findMenuItem(-1, 1);
    listChanged = false;
    selectedItem = 0;
    focus = 0; // allow focus

    trigA = new GuiTrigger;
    trigA->setSimpleTrigger(-1, INPUT_BTN_A);


    iconSMB = new GuiImageData(icon_smb_png);
    iconFTP = new GuiImageData(icon_ftp_png);

    scrollbarTrack = new GuiShape;
    SetScrollTrack(*scrollbarTrack, height);
    scrollbarTrack->setParent(this);
    scrollbarTrack->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    scrollbarTrack->setPosition(-46, 36);

    // A plain arrow is the highlighted one, dimmed
    arrowDownImg = new GuiDrawn(GuiDrawn::ARROW_DOWN);
    arrowDownImg->setAlpha(ARROW_PLAIN_ALPHA);
    arrowDownOverImg = new GuiDrawn(GuiDrawn::ARROW_DOWN);
    arrowUpImg = new GuiDrawn(GuiDrawn::ARROW_UP);
    arrowUpImg->setAlpha(ARROW_PLAIN_ALPHA);
    arrowUpOverImg = new GuiDrawn(GuiDrawn::ARROW_UP);

    arrowUpBtn = new GuiButton(arrowUpImg->getWidth(), arrowUpImg->getHeight());
    arrowUpBtn->setParent(this);
    arrowUpBtn->setImage(arrowUpImg);
    arrowUpBtn->setImageOver(arrowUpOverImg);
    arrowUpBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    arrowUpBtn->setPosition(-45, 4);
    arrowUpBtn->setSelectable(false);
    arrowUpBtn->setTrigger(trigA);

    arrowDownBtn = new GuiButton(arrowDownImg->getWidth(), arrowDownImg->getHeight());
    arrowDownBtn->setParent(this);
    arrowDownBtn->setImage(arrowDownImg);
    arrowDownBtn->setImageOver(arrowDownOverImg);
    arrowDownBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    arrowDownBtn->setPosition(-45, -8);
    arrowDownBtn->setSelectable(false);
    arrowDownBtn->setTrigger(trigA);

    if(options->length <= size) // we don't need a scrollbar
    {
        scrollbarTrack->setVisible(false);
        arrowUpBtn->setVisible(false);
        arrowUpBtn->setState(STATE::DISABLED);
        arrowDownBtn->setVisible(false);
        arrowDownBtn->setState(STATE::DISABLED);
    }

    for(int i=0; i<size; i++)
    {
        optionTxt[i] = new GuiText(NULL, 18, (PixelColor){255, 255, 255, 0xff});
        optionTxt[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
        optionTxt[i]->setPosition(4,-2);

        optionVal[i] = new GuiText(NULL, 18, (PixelColor){255, 255, 255, 0xff});
        optionVal[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
        optionVal[i]->setPosition(340,-2);
        optionVal[i]->setMaxWidth(platform->getVideo()->getScreenWidth()-340-90);

        optionBg[i] = new GuiDrawn(GuiDrawn::ROW, w);
        optionBg[i]->setPosition(-45, 0);

        optionBgOver[i] = new GuiDrawn(GuiDrawn::ROW_LIT, w);
        optionBgOver[i]->setPosition(-45, -2);

        optionIcon[i] = new GuiImage;
        optionIcon[i]->setPosition(0, -2);

        optionBtn[i] = new GuiButton(w-122, 32);
        optionBtn[i]->setParent(this);
        optionBtn[i]->setLabel(optionTxt[i], 0);
        optionBtn[i]->setLabel(optionVal[i], 1);
        optionBtn[i]->setImage(optionBg[i]);
        optionBtn[i]->setImageOver(optionBgOver[i]);
        optionBtn[i]->setIcon(optionIcon[i]);
        optionBtn[i]->setPosition(45,32*i);
        optionBtn[i]->setTrigger(trigA);

        optionBtn[i]->setVisible(false);
        optionBtn[i]->setState(STATE::DISABLED);
    }
}

/**
 * Destructor for the GuiOptionBrowser class.
 */
GuiOptionBrowser::~GuiOptionBrowser()
{

    delete arrowUpBtn;
    delete arrowDownBtn;

    delete scrollbarTrack;
    delete arrowDownImg;
    delete arrowDownOverImg;
    delete arrowUpImg;
    delete arrowUpOverImg;

    delete iconSMB;
    delete iconFTP;

    delete trigA;

    for(int i=0; i<size; i++)
    {
        delete optionTxt[i];
        delete optionVal[i];
        delete optionBg[i];
        delete optionBgOver[i];
        delete optionIcon[i];
        delete optionBtn[i];
    }
}

// overloaded new operator
void *GuiOptionBrowser::operator new(size_t size)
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
void GuiOptionBrowser::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiOptionBrowser::operator new[](size_t size)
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
void GuiOptionBrowser::operator delete[](void *p)
{
    gui_free(p);
}

void GuiOptionBrowser::setCol1Position(int x)
{
    for(int i=0; i<size; i++)
        optionTxt[i]->setPosition(x,-2);
}

void GuiOptionBrowser::setCol2Position(int x)
{
    for(int i=0; i<size; i++)
    {
        optionVal[i]->setPosition(x,-2);
        optionVal[i]->setMaxWidth(platform->getVideo()->getScreenWidth()-x-90);
    }
}

void GuiOptionBrowser::resetState()
{
    if(state != STATE::DISABLED)
    {
        state = STATE::DEFAULT;
        stateChan = -1;
    }

    for(int i=0; i<size; i++)
    {
        optionBtn[i]->resetState();
    }
}

int GuiOptionBrowser::getClickedOption()
{
    int found = -1;
    for(int i=0; i<size; i++)
    {
        if(optionBtn[i]->getState() == STATE::CLICKED)
        {
            optionBtn[i]->setState(STATE::SELECTED);
            found = optionIndex[i];
            break;
        }
    }
    return found;
}

int GuiOptionBrowser::getSelectedOption()
{
    int found = -1;
    for(int i=0; i<size; i++)
    {
        if(optionBtn[i]->getState() == STATE::SELECTED)
        {
            found = optionIndex[i];
            break;
        }
    }
    return found;
}

/****************************************************************************
 * FindMenuItem
 *
 * Help function to find the next visible menu item on the list
 ***************************************************************************/

int GuiOptionBrowser::findMenuItem(int currentItem, int direction)
{
    int nextItem = currentItem + direction;

    if(nextItem < 0 || nextItem >= options->length)
        return -1;

    if(strlen(options->name[nextItem]) > 0)
        return nextItem;
    else
        return findMenuItem(nextItem, direction);
}

/**
 * Draw the button on screen
 */
void GuiOptionBrowser::draw()
{
    if(!this->isVisible())
        return;

    int next = listOffset;

    for(int i=0; i<size; i++)
    {
        if(next >= 0)
        {
            optionBtn[i]->draw();
            next = this->findMenuItem(next, 1);
        }
        else
            break;
    }

    scrollbarTrack->draw();
    arrowUpBtn->draw();
    arrowDownBtn->draw();

    this->updateEffects();
}

void GuiOptionBrowser::triggerUpdate()
{
    listChanged = true;
}

void GuiOptionBrowser::resetText()
{
    int next = listOffset;

    for(int i=0; i<size; i++)
    {
        if(next >= 0)
        {
            optionBtn[i]->resetText();
            next = this->findMenuItem(next, 1);
        }
        else
            break;
    }
}

void GuiOptionBrowser::update(InputController * c)
{
    if(state == STATE::DISABLED || !c)
        return;

    const InputPadData &pad = c->getPadData();

    int next, prev;

    arrowUpBtn->update(c);
    arrowDownBtn->update(c);

    next = listOffset;

    if(listChanged)
    {
        listChanged = false;
        for(int i=0; i<size; i++)
        {
            if(next >= 0)
            {
                if(optionBtn[i]->getState() == STATE::DISABLED || !optionBtn[i]->isVisible())
                {
                    optionBtn[i]->setVisible(true);
                    optionBtn[i]->setState(STATE::DEFAULT);
                }

                optionTxt[i]->setText(options->name[next]);
                optionVal[i]->setText(options->value[next]);

                if(options->icon[next] > 0)
                {
                    switch(options->icon[next])
                    {
                        case ICON_SMB:
                            optionIcon[i]->setImage(iconSMB);
                            break;
                        case ICON_FTP:
                            optionIcon[i]->setImage(iconFTP);
                            break;
                        default:
                            optionIcon[i]->setImage(NULL);
                    }
                }
                optionIndex[i] = next;
                next = this->findMenuItem(next, 1);
            }
            else
            {
                optionBtn[i]->setVisible(false);
                optionBtn[i]->setState(STATE::DISABLED);
            }
        }
    }

    for(int i=0; i<size; i++)
    {
        // no row is lit while the highlight is elsewhere: on the tabs, or
        // under a pointer that is off the list
        static bool offList = false; // the pointer is on the screen, but not on a row
        if(pad.validPointer)
        {
            offList = true;
            for(int j = 0; offList && j < size; j++)
                offList = !optionBtn[j]->isInside(pad.cursor_x, pad.cursor_y);
        }
        else if(!GuiPointerOn(c))
            offList = false;
        bool hide = offList || guiHideSelection;

        if((hide || i != selectedItem) && optionBtn[i]->getState() == STATE::SELECTED)
            optionBtn[i]->resetState();
        else if(!hide && focus && i == selectedItem && optionBtn[i]->getState() == STATE::DEFAULT)
            optionBtn[selectedItem]->setState(STATE::SELECTED, -1);

        if(!(pad.buttons_h & (INPUT_BTN_UP | INPUT_BTN_DOWN)))
        {
            int currChan = c->getChannel();

            if(pad.validPointer && !optionBtn[i]->isInside(pad.cursor_x, pad.cursor_y))
                c->setChannel(-1);

            optionBtn[i]->update(c);
            c->setChannel(currChan);

            // override state chan
            if(optionBtn[i]->getStateChan() != -1)
                optionBtn[i]->setState(optionBtn[i]->getState(), -1);
        }

        if(optionBtn[i]->getState() == STATE::SELECTED)
            selectedItem = i;
    }

    if(c->down() || arrowDownBtn->getState() == STATE::CLICKED)
    {
        next = this->findMenuItem(optionIndex[selectedItem], 1);

        if(next >= 0)
        {
            if(selectedItem == size-1)
            {
                // move list down by 1
                listOffset = this->findMenuItem(listOffset, 1);
                listChanged = true;
            }
            else if(optionBtn[selectedItem+1]->isVisible())
            {
                optionBtn[selectedItem]->resetState();
                optionBtn[selectedItem+1]->setState(STATE::SELECTED, -1);
                selectedItem++;
            }
        }
        arrowDownBtn->resetState();
    }
    else if(c->up() || arrowUpBtn->getState() == STATE::CLICKED)
    {
        prev = this->findMenuItem(optionIndex[selectedItem], -1);

        if(prev < 0)
            guiUpAtTop = true;
        else
        {
            guiUpMoved = true;

            if(selectedItem == 0)
            {
                // move list up by 1
                listOffset = prev;
                listChanged = true;
            }
            else
            {
                optionBtn[selectedItem]->resetState();
                optionBtn[selectedItem-1]->setState(STATE::SELECTED, -1);
                selectedItem--;
            }
        }
        arrowUpBtn->resetState();
    }

    if(updateCB)
        updateCB(this);
}
