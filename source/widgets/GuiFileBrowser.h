/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiFileBrowser.h
 ***************************************************************************/

#pragma once

#define FILE_PAGESIZE           11

//!Display a list of files
class GuiFileBrowser : public GuiElement
{
    public:
        GuiFileBrowser(int w, int s);
        ~GuiFileBrowser();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        void resetState();
        void setRightCutoff();
        void changeSize(int s);
        void draw();
        void triggerUpdate();
        void update(InputController * c);
        GuiButton * fileList[FILE_PAGESIZE];
    protected:
        void makeEntry(int i);
        GuiText * fileListText[FILE_PAGESIZE];
        GuiDrawn * fileListBg[FILE_PAGESIZE];
        GuiDrawn * fileListBgOver[FILE_PAGESIZE];
        GuiImage * fileListIcon[FILE_PAGESIZE];
        GuiDrawn * fileListShape[FILE_PAGESIZE];

        int size;

        GuiButton * arrowUpBtn;
        GuiButton * arrowDownBtn;
        GuiButton * scrollbarBoxBtn;

        GuiShape * scrollbarTrack;
        GuiDrawn * arrowDownImg;
        GuiDrawn * arrowDownOverImg;
        GuiDrawn * arrowUpImg;
        GuiDrawn * arrowUpOverImg;
        GuiDrawn * scrollbarBoxImg;
        GuiDrawn * scrollbarBoxOverImg;

        GuiImageData * iconSD;
        GuiImageData * iconUSB;
        GuiImageData * iconDVD;
        GuiImageData * iconSMB;
        GuiImageData * iconFTP;

        GuiSound * btnSoundOver;
        GuiSound * btnSoundClick;
        GuiTrigger * trigA;
        GuiTrigger * trigHeldA;

        int selectedItem;
        bool listChanged;
};
