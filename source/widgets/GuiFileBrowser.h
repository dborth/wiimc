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
        GuiImage * fileListBg[FILE_PAGESIZE];
        GuiImage * fileListBgOver[FILE_PAGESIZE];
        GuiImage * fileListIcon[FILE_PAGESIZE];

        int size;

        GuiButton * arrowUpBtn;
        GuiButton * arrowDownBtn;
        GuiButton * scrollbarBoxBtn;

        GuiImage * scrollbarTopImg;
        GuiImage * scrollbarMidImg;
        GuiImage * scrollbarBottomImg;
        GuiImage * arrowDownImg;
        GuiImage * arrowDownOverImg;
        GuiImage * arrowUpImg;
        GuiImage * arrowUpOverImg;
        GuiImage * scrollbarBoxImg;
        GuiImage * scrollbarBoxOverImg;

        GuiImageData * bgBrowseEntry;
        GuiImageData * bgBrowseEntryOver;
        GuiImageData * iconFolder;
        GuiImageData * iconFolderChecked;
        GuiImageData * iconFile;
        GuiImageData * iconFileChecked;
        GuiImageData * iconCheck;
        GuiImageData * iconPlay;
        GuiImageData * iconSD;
        GuiImageData * iconUSB;
        GuiImageData * iconDVD;
        GuiImageData * iconSMB;
        GuiImageData * iconFTP;
        GuiImageData * scrollbarTop;
        GuiImageData * scrollbarMid;
        GuiImageData * scrollbarBottom;
        GuiImageData * arrowDown;
        GuiImageData * arrowUp;
        GuiImageData * scrollbarBoxOver;

        GuiSound * btnSoundOver;
        GuiSound * btnSoundClick;
        GuiTrigger * trigA;
        GuiTrigger * trigHeldA;

        int selectedItem;
        bool listChanged;
};
