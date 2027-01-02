/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiKeypad.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "GuiWidgets.h"

static char tmptxt[MAX_KEYBOARD_DISPLAY];

static char * GetDisplayText(char * t)
{
    if(!t)
        return NULL;

    int len = strlen(t);

    if(len < MAX_KEYBOARD_DISPLAY)
        return t;

    strncpy(tmptxt, &t[len-MAX_KEYBOARD_DISPLAY], MAX_KEYBOARD_DISPLAY);
    tmptxt[MAX_KEYBOARD_DISPLAY-1] = 0;
    return &tmptxt[0];
}

/**
 * Constructor for the GuiKeypad class.
 */

GuiKeypad::GuiKeypad(char * t, u32 max)
{
    width = 540;
    height = 400;
    selectable = true;
    alignmentHor = ALIGN_H::CENTRE;
    alignmentVert = ALIGN_V::MIDDLE;
    strncpy(kptextstr, t, max);
    kptextstr[max] = 0;
    kptextmaxlen = max;

    char thekeys[4][3] = {
        { '1', '2', '3' },
        { '4', '5', '6' },
        { '7', '8', '9' },
        { '-', '0', '.' }
    };
    memcpy(keys, thekeys, sizeof(thekeys));


    keyTextboxImg = new GuiShape;
    SetKeyShape(*keyTextboxImg, 400, false);
    keyTextboxImg->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    keyTextboxImg->setPosition(0, 0);
    this->append(keyTextboxImg);

    kpText = new GuiText(GetDisplayText(kptextstr), 20, (PixelColor){255, 255, 255, 0xff});
    kpText->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
    kpText->setStyle(GUI_TEXT_JUSTIFY_CENTER | GUI_TEXT_ALIGN_MIDDLE);
    kpText->setPosition(0, 17);
    this->append(kpText);

    trigA = new GuiTrigger;
    trigA->setSimpleTrigger(-1, INPUT_BTN_A);

    keyBackImg = new GuiShape;
    SetKeyShape(*keyBackImg, 80, false);
    keyBackOverImg = new GuiShape;
    SetKeyShape(*keyBackOverImg, 80, true);
    keyBackText = new GuiText("Back", 20, (PixelColor){255, 255, 255, 0xff});
    keyBack = new GuiButton(80, KEY_SIZE);
    keyBack->setImage(keyBackImg);
    keyBack->setImageOver(keyBackOverImg);
    keyBack->setLabel(keyBackText);
    keyBack->setTrigger(trigA);
    keyBack->setPosition(3*42+207, 100);
    keyBack->setEffectGrow();
    this->append(keyBack);

    char txt[2] = { 0, 0 };

    for(int i=0; i<4; i++)
    {
        for(int j=0; j<3; j++)
        {
            if(keys[i][j] != '\0')
            {
                txt[0] = keys[i][j];
                keyImg[i][j] = new GuiShape;
                SetKeyShape(*keyImg[i][j], KEY_SIZE, false);
                keyImgOver[i][j] = new GuiShape;
                SetKeyShape(*keyImgOver[i][j], KEY_SIZE, true);
                keyTxt[i][j] = new GuiText(txt, 20, (PixelColor){255, 255, 255, 0xff});
                keyBtn[i][j] = new GuiButton(KEY_SIZE, KEY_SIZE);
                keyBtn[i][j]->setImage(keyImg[i][j]);
                keyBtn[i][j]->setImageOver(keyImgOver[i][j]);
                keyBtn[i][j]->setTrigger(trigA);
                keyBtn[i][j]->setLabel(keyTxt[i][j]);
                keyBtn[i][j]->setPosition(j*42+207, i*42+100);
                keyBtn[i][j]->setEffectGrow();
                this->append(keyBtn[i][j]);
            }
        }
    }

    // disable '-' by default
    keyBtn[3][0]->setState(STATE::DISABLED);
    keyBtn[3][0]->setVisible(false);
}

/**
 * Destructor for the GuiKeypad class.
 */
GuiKeypad::~GuiKeypad()
{
    delete kpText;
    delete keyTextboxImg;
    delete keyBackText;
    delete keyBackImg;
    delete keyBackOverImg;
    delete keyBack;
    delete trigA;

    for(int i=0; i<4; i++)
    {
        for(int j=0; j<3; j++)
        {
            if(keys[i][j] != '\0')
            {
                delete keyImg[i][j];
                delete keyImgOver[i][j];
                delete keyTxt[i][j];
                delete keyBtn[i][j];
            }
        }
    }
}

// overloaded new operator
void *GuiKeypad::operator new(size_t size)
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
void GuiKeypad::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiKeypad::operator new[](size_t size)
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
void GuiKeypad::operator delete[](void *p)
{
    gui_free(p);
}

void GuiKeypad::enableNegative()
{
    keyBtn[3][0]->setState(STATE::DEFAULT);
    keyBtn[3][0]->setVisible(true);
}

void GuiKeypad::update(InputController * c)
{
    if(_elements.size() == 0 || (state == STATE::DISABLED && parentElement))
        return;

    const InputPadData &pad = c->getPadData();

    for (u8 i = 0; i < _elements.size(); i++)
    {
        try { _elements.at(i)->update(c); }
        catch (const std::exception& e) { }
    }

    if(keyBack->getState() == STATE::CLICKED)
    {
        if(strlen(kptextstr) > 0)
        {
            kptextstr[strlen(kptextstr)-1] = 0;
            kpText->setText(GetDisplayText(kptextstr));
        }
        keyBack->setState(STATE::SELECTED, c->getChannel());

        //don't reset pos
        //if(focus)
        //{
            int selected = this->getSelected();
            _elements.at(selected)->setState(STATE::SELECTED);
        //}
    }

    for(int i=0; i<4; i++)
    {
        for(int j=0; j<3; j++)
        {
            if(keys[i][j] != '\0')
            {
                if(keyBtn[i][j]->getState() == STATE::CLICKED)
                {
                    if(strlen(kptextstr) < kptextmaxlen)
                        kptextstr[strlen(kptextstr)] = keys[i][j];

                    kpText->setText(GetDisplayText(kptextstr));
                    keyBtn[i][j]->setState(STATE::SELECTED, c->getChannel());

                    //don't reset pos
                    //if(focus)
                    //{
                        int selected = this->getSelected();
                        _elements.at(selected)->setState(STATE::SELECTED);
                    //}
                }
            }
        }
    }

    //dpad/stick movement
    if(c->right())
        this->moveSelectionHor(1);
    else if(c->left())
        this->moveSelectionHor(-1);
    else if(c->down())
        this->moveSelectionVert(1);
    else if(c->up())
        this->moveSelectionVert(-1);
}
