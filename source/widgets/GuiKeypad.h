/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiKeypad.h
 ***************************************************************************/

#pragma once

#define MAX_KEYBOARD_DISPLAY    32

//!On-screen keypad
class GuiKeypad : public GuiWindow
{
    public:
        GuiKeypad(char * t, u32 m);
        ~GuiKeypad();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        void enableNegative();
        void update(InputController * c);
        char kptextstr[256];
    protected:
        u32 kptextmaxlen;
        GuiText * kpText;
        GuiShape * keyTextboxImg;
        GuiText * keyBackText;
        GuiShape * keyBackImg;
        GuiShape * keyBackOverImg;
        GuiButton * keyBack;
        GuiButton * keyBtn[4][3];
        GuiShape * keyImg[4][3];
        GuiShape * keyImgOver[4][3];
        GuiText * keyTxt[4][3];
        GuiTrigger * trigA;
        char keys[4][3];
};
