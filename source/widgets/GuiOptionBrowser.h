/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiOptionBrowser.h
 ***************************************************************************/

#pragma once

#define PAGESIZE                11
#define MAX_OPTIONS             150
#define MAX_MENUITEMS           11

typedef struct _optionlist {
    int length;
    int icon[MAX_OPTIONS]; // icon to display
    char name[MAX_OPTIONS][60];
    char value[MAX_OPTIONS][60];
} OptionList;

//!Display a list of menu options
class GuiOptionBrowser : public GuiElement
{
    public:
        GuiOptionBrowser(int w, int s, OptionList * l);
        ~GuiOptionBrowser();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        void setCol1Position(int x);
        void setCol2Position(int x);
        int findMenuItem(int c, int d);
        int getClickedOption();
        int getSelectedOption();
        void resetState();
        void draw();
        void triggerUpdate();
        void resetText();
        void update(InputController * c);
        GuiText * optionVal[PAGESIZE];
    protected:
        int optionIndex[PAGESIZE];
        GuiButton * optionBtn[PAGESIZE];
        GuiText * optionTxt[PAGESIZE];
        GuiImage * optionBg[PAGESIZE];
        GuiImage * optionBgOver[PAGESIZE];
        GuiImage * optionIcon[PAGESIZE];

        int size;
        int selectedItem;
        int listOffset;
        OptionList * options;

        GuiButton * arrowUpBtn;
        GuiButton * arrowDownBtn;

        GuiImage * scrollbarTopImg;
        GuiImage * scrollbarMidImg;
        GuiImage * scrollbarBottomImg;
        GuiImage * arrowDownImg;
        GuiImage * arrowDownOverImg;
        GuiImage * arrowUpImg;
        GuiImage * arrowUpOverImg;

        GuiImageData * bgOptionsEntry;
        GuiImageData * bgOptionsEntryOver;
        GuiImageData * iconSMB;
        GuiImageData * iconFTP;
        GuiImageData * scrollbarTop;
        GuiImageData * scrollbarMid;
        GuiImageData * scrollbarBottom;
        GuiImageData * arrowDown;
        GuiImageData * arrowUp;

        GuiSound * btnSoundOver;
        GuiSound * btnSoundClick;
        GuiTrigger * trigA;

        bool listChanged;
};
