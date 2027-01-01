/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiKeyboard.h
 ***************************************************************************/

#pragma once

#define KB_KEYS 47 //!< keys that type a character, space aside
#define KEY_EDGE 12 //!< columns at each end of a key that keep their size when it stretches
#define ARROW_PLAIN_ALPHA 168 //!< how solid an arrow is when it is not pointed at

typedef struct _keytype {
    char ch, chShift;
} Key;

//!On-screen keyboard
class GuiKeyboard : public GuiWindow
{
    public:
        GuiKeyboard(char * t, u32 m);
        ~GuiKeyboard();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        void update(InputController * c);
        //!Shows p in grey while nothing is typed; p must outlive the keyboard
        void setPlaceholder(const char * p);
        char kbtextstr[256];
        bool backPressed; //!< B was pressed with no text left to delete, or Esc
        bool enterPressed; //!< Enter was pressed on a USB keyboard
    protected:
        //!The keys that don't type a character
        enum { KB_BACKSPACE, KB_DELETE, KB_CAPS, KB_SHIFT, KB_CLEAR, KB_SPACE, KB_LEFT, KB_RIGHT, KB_SPECIALS };
        void showText();
        void type(char c);
        void backspace();
        void deleteChar();
        void placeCursor(int x);
        void readUsbKeyboard();
        int textWidth(u32 from, u32 to);
        GuiButton * newKey(int w, const char * label, int x, int row, int k);
        const char * placeholder;
        u32 kbtextmaxlen;
        int shift;
        int caps;
        u32 cursor; //!< where typing goes, as a byte in kbtextstr
        u32 shown; //!< the first byte of kbtextstr in the box
        u32 shownEnd; //!< the byte after the last one in the box
        int shownLeft; //!< where the box's text starts, from the keyboard's centre
        u64 cursorMoved; //!< when the cursor last moved, to blink it from then
        bool textChanged; //!< the box needs ShowText, which measures text on the GUI thread
        GuiText * kbText;
        GuiText * measureText;
        GuiImage * keyTextboxImg;
        GuiImage * cursorImg;
        GuiImage * arrowImg[2];
        GuiButton * keyBtn[KB_KEYS + KB_SPECIALS];
        GuiImage * keyImg[KB_KEYS + KB_SPECIALS];
        GuiImage * keyImgOver[KB_KEYS + KB_SPECIALS];
        GuiText * keyTxt[KB_KEYS + KB_SPECIALS];
        GuiImageData * key;
        GuiImageData * keyOver;
        GuiImageData * keyArrow;
        GuiTrigger * trigA;
        Key keys[KB_KEYS]; // two chars = less space than one pointer
};
