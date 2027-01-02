/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiFileBrowser.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "GuiWidgets.h"
#include "filebrowser.h"

GuiFileBrowser::GuiFileBrowser(int w, int s)
{
    width = w;
    height = s*32;
    size = s;
    selectedItem = 0;
    selectable = true;
    listChanged = false;
    focus = 0; // allow focus

    trigA = new GuiTrigger;
    trigA->setSimpleTrigger(-1, INPUT_BTN_A);

    trigHeldA = new GuiTrigger;
    trigHeldA->setHeldTrigger(-1, INPUT_BTN_A);

    iconSD = new GuiImageData(icon_sd_png);
    iconUSB = new GuiImageData(icon_usb_png);
    iconDVD = new GuiImageData(icon_dvd_png);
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
    // The plain box is the highlighted one, dimmed
    scrollbarBoxImg = new GuiDrawn(GuiDrawn::THUMB);
    scrollbarBoxImg->setAlpha(201);
    scrollbarBoxOverImg = new GuiDrawn(GuiDrawn::THUMB);

    arrowUpBtn = new GuiButton(arrowUpImg->getWidth(), arrowUpImg->getHeight());
    arrowUpBtn->setParent(this);
    arrowUpBtn->setImage(arrowUpImg);
    arrowUpBtn->setImageOver(arrowUpOverImg);
    arrowUpBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    arrowUpBtn->setPosition(-45, 4);
    arrowUpBtn->setSelectable(false);
    arrowUpBtn->setClickable(false);
    arrowUpBtn->setHoldable(true);
    arrowUpBtn->setTrigger(trigHeldA);

    arrowDownBtn = new GuiButton(arrowDownImg->getWidth(), arrowDownImg->getHeight());
    arrowDownBtn->setParent(this);
    arrowDownBtn->setImage(arrowDownImg);
    arrowDownBtn->setImageOver(arrowDownOverImg);
    arrowDownBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
    arrowDownBtn->setPosition(-45, -8);
    arrowDownBtn->setSelectable(false);
    arrowDownBtn->setClickable(false);
    arrowDownBtn->setHoldable(true);
    arrowDownBtn->setTrigger(trigHeldA);

    scrollbarBoxBtn = new GuiButton(scrollbarBoxImg->getWidth(), scrollbarBoxImg->getHeight());
    scrollbarBoxBtn->setParent(this);
    scrollbarBoxBtn->setImage(scrollbarBoxImg);
    scrollbarBoxBtn->setImageOver(scrollbarBoxOverImg);
    scrollbarBoxBtn->setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
    scrollbarBoxBtn->setPosition(-45, 8);
    scrollbarBoxBtn->setMinY(8);
    scrollbarBoxBtn->setMaxY(height-128);
    scrollbarBoxBtn->setSelectable(false);
    scrollbarBoxBtn->setClickable(false);
    scrollbarBoxBtn->setHoldable(true);
    scrollbarBoxBtn->setTrigger(trigHeldA);

    // hide scrollbar until we have sufficient entries
    scrollbarTrack->setVisible(false);
    arrowUpBtn->setVisible(false);
    arrowDownBtn->setVisible(false);
    scrollbarBoxBtn->setVisible(false);
    arrowUpBtn->setState(STATE::DISABLED);
    arrowDownBtn->setState(STATE::DISABLED);
    scrollbarBoxBtn->setState(STATE::DISABLED);

    for(int i=0; i<size; i++)
        makeEntry(i);
}

GuiFileBrowser::~GuiFileBrowser()
{
    delete arrowUpBtn;
    delete arrowDownBtn;
    delete scrollbarBoxBtn;

    delete scrollbarTrack;
    delete arrowDownImg;
    delete arrowDownOverImg;
    delete arrowUpImg;
    delete arrowUpOverImg;
    delete scrollbarBoxImg;
    delete scrollbarBoxOverImg;

    delete iconSD;
    delete iconUSB;
    delete iconDVD;
    delete iconSMB;
    delete iconFTP;

    delete trigA;
    delete trigHeldA;

    for(int i=0; i<size; i++)
    {
        delete fileListText[i];
        delete fileList[i];
        delete fileListBg[i];
        delete fileListBgOver[i];
        delete fileListIcon[i];
            delete fileListShape[i];
    }
}

// overloaded new operator
void *GuiFileBrowser::operator new(size_t size)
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
void GuiFileBrowser::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiFileBrowser::operator new[](size_t size)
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
void GuiFileBrowser::operator delete[](void *p)
{
    gui_free(p);
}

void GuiFileBrowser::makeEntry(int i)
{
    fileListText[i] = new GuiText(NULL, 18, (PixelColor){255, 255, 255, 0xff});
    fileListText[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
    fileListText[i]->setPosition(32,-2);
    fileListText[i]->setMaxWidth(width-150);

    fileListBg[i] = new GuiDrawn(GuiDrawn::ROW, width);
    fileListBg[i]->setPosition(-45, 0);

    fileListBgOver[i] = new GuiDrawn(GuiDrawn::ROW_LIT, width);
    fileListBgOver[i]->setPosition(-45, -2);

    fileListIcon[i] = new GuiImage;
    fileListIcon[i]->setPosition(0, -2);

    fileListShape[i] = new GuiDrawn(GuiDrawn::FOLDER);
    fileListShape[i]->setPosition(0, -2);

    fileList[i] = new GuiButton(width-140, 32);
    fileList[i]->setParent(this);
    fileList[i]->setLabel(fileListText[i]);
    fileList[i]->setImage(fileListBg[i]);
    fileList[i]->setImageOver(fileListBgOver[i]);
    fileList[i]->setIcon(fileListIcon[i]);
    fileList[i]->setPosition(45,32*i);
    fileList[i]->setTrigger(trigA);
    fileList[i]->setVisible(false);
    fileList[i]->setState(STATE::DISABLED);
}

void GuiFileBrowser::resetState()
{
    for(int i=0; i<size; i++)
        fileList[i]->resetState();

    fileList[0]->setState(STATE::SELECTED);
    selectedItem = 0;
    stateChan = -1;
    state = STATE::DEFAULT;
    listChanged = true;
}

void GuiFileBrowser::triggerUpdate()
{
    if(browser.numEntries > 0)
    {
        int pos = browser.selIndex - browser.pageIndex;

        if(pos >= 0 && pos < size)
            selectedItem = pos;
    }

    listChanged = true;
}

void GuiFileBrowser::setRightCutoff()
{
    for(int i=0; i<size; i++)
    {
        fileListBg[i]->setRowWidth(width-32);
        fileListBgOver[i]->setRowWidth(width-32);
    }
}

void GuiFileBrowser::changeSize(int newsize)
{
    if(newsize == size)
        return;

    if(newsize < size)
    {
        for(int i=newsize; i<size; i++)
        {
            delete fileListText[i];
            delete fileList[i];
            delete fileListBg[i];
            delete fileListBgOver[i];
            delete fileListIcon[i];
            delete fileListShape[i];
        }
    }
    else
    {
        for(int i=size; i<newsize; i++)
            makeEntry(i);
    }
    size = newsize;
    height = size*32;
    SetScrollTrack(*scrollbarTrack, height);
    scrollbarBoxBtn->setMaxY(height-128);
    listChanged = true;
}

void GuiFileBrowser::draw()
{
    if(!this->isVisible())
        return;

    for(int i=0; i<size; ++i)
        fileList[i]->draw();

    scrollbarTrack->draw();
    arrowUpBtn->draw();
    arrowDownBtn->draw();
    scrollbarBoxBtn->draw();
    this->updateEffects();
}

void GuiFileBrowser::update(InputController * c)
{
    if(state == STATE::DISABLED || !c)
        return;

    const InputPadData &pad = c->getPadData();

    int position = 0;
    int positionWiimote = 0;
    int newIndex;

    arrowUpBtn->update(c);
    arrowDownBtn->update(c);
    scrollbarBoxBtn->update(c);

    // move the file listing to respond to wiimote cursor movement
    if(scrollbarBoxBtn->getState() == STATE::HELD &&
        scrollbarBoxBtn->getStateChan() == c->getChannel() &&
        pad.validPointer &&
        browser.numEntries > size
        )
    {
        scrollbarBoxBtn->setPosition(0,0);
        positionWiimote = pad.cursor_y - 60 - scrollbarBoxBtn->getTop();
        if(positionWiimote < scrollbarBoxBtn->getMinY())
            positionWiimote = scrollbarBoxBtn->getMinY();
        else if(positionWiimote > scrollbarBoxBtn->getMaxY())
            positionWiimote = scrollbarBoxBtn->getMaxY();

        if(size >= browser.numEntries)
        {
            newIndex = 0;
        }
        else
        {
            int top = scrollbarBoxBtn->getMinY();
            int range = scrollbarBoxBtn->getMaxY() - top;
            int at = positionWiimote - top;

            if(at < 0)
                at = 0;

            if(at > range)
                at = range;

            int maxIndex = browser.numEntries - size;
            newIndex = (maxIndex + 1) * at / range;

            if(newIndex > maxIndex)
                newIndex = maxIndex;
        }

        browser.pageIndex = newIndex;
        listChanged = true;
        focus = false;
    }

    // a held scroll arrow moves a row every frame
    bool heldDown = arrowDownBtn->getState() == STATE::HELD && arrowDownBtn->getStateChan() == c->getChannel();
    bool heldUp = arrowUpBtn->getState() == STATE::HELD && arrowUpBtn->getStateChan() == c->getChannel();

    if(heldDown)
    {
        if(!this->isFocused())
            ((GuiWindow *)this->getParent())->changeFocus(this);
    }
    else if(heldUp)
    {
        if(!this->isFocused())
            ((GuiWindow *)this->getParent())->changeFocus(this);
    }

    if(c->right())
    {
        if(browser.pageIndex < browser.numEntries && browser.numEntries > size)
        {
            newIndex = browser.pageIndex + size;
            if(newIndex+size >= browser.numEntries)
                newIndex = browser.numEntries-size;

            if(newIndex < 0)
                newIndex = 0;

            browser.pageIndex = newIndex;
            listChanged = true;
        }
    }
    else if(c->left())
    {
        if(browser.pageIndex > 0)
        {
            newIndex = browser.pageIndex - size;

            if(newIndex < 0)
                newIndex = 0;

            browser.pageIndex = newIndex;
            listChanged = true;
        }
    }
    else if(c->down() || heldDown)
    {
        if(browser.pageIndex + selectedItem + 1 < browser.numEntries)
        {
            if(selectedItem == size-1)
            {
                // move list down by 1
                ++browser.pageIndex;
                listChanged = true;
            }
            else if(fileList[selectedItem+1]->isVisible())
            {
                fileList[selectedItem]->resetState();
                fileList[++selectedItem]->setState(STATE::SELECTED, -1);
            }
        }
    }
    else if(c->up() || heldUp)
    {
        if(selectedItem == 0 && browser.pageIndex + selectedItem > 0)
        {
            // move list up by 1
            --browser.pageIndex;
            listChanged = true;
            guiUpMoved = true;
        }
        else if(selectedItem > 0)
        {
            fileList[selectedItem]->resetState();
            fileList[--selectedItem]->setState(STATE::SELECTED, -1);
            guiUpMoved = true;
        }
        else
            guiUpAtTop = true;
    }

    if(listChanged)
    {
        if(browser.numEntries > size)
        {
            scrollbarTrack->setVisible(true);
            arrowUpBtn->setVisible(true);
            arrowDownBtn->setVisible(true);
            scrollbarBoxBtn->setVisible(true);

            if(arrowUpBtn->getState() == STATE::DISABLED)
            {
                arrowUpBtn->setState(STATE::DEFAULT);
                arrowDownBtn->setState(STATE::DEFAULT);
                scrollbarBoxBtn->setState(STATE::DEFAULT);
            }
        }
        else
        {
            scrollbarTrack->setVisible(false);
            arrowUpBtn->setVisible(false);
            arrowDownBtn->setVisible(false);
            scrollbarBoxBtn->setVisible(false);
            arrowUpBtn->setState(STATE::DISABLED);
            arrowDownBtn->setState(STATE::DISABLED);
            scrollbarBoxBtn->setState(STATE::DISABLED);
        }
    }

    char disp[255];

    for(int i=0; i<size ; ++i)
    {
        int index = browser.pageIndex + i;
        BROWSERENTRY *entry = index < browser.numEntries ? &browserList[index] : NULL;

        if(listChanged)
        {
            if(entry)
            {
                if(fileList[i]->getState() == STATE::DISABLED)
                    fileList[i]->setState(STATE::DEFAULT);

                fileList[i]->setVisible(true);

                GetDisplay(entry, disp, 255);
                fileListText[i]->setText(disp);

                // devices have pictures, the rest are drawn
                GuiImageData *image = NULL;
                int shape = -1;

                switch(entry->icon)
                {
                    case ICON_FOLDER:
                        shape = GuiDrawn::FOLDER;
                        break;
                    case ICON_FOLDER_CHECKED:
                        shape = GuiDrawn::FOLDER_CHECKED;
                        break;
                    case ICON_FILE:
                        shape = GuiDrawn::BOX;
                        break;
                    case ICON_FILE_CHECKED:
                        shape = GuiDrawn::BOX_CHECKED;
                        break;
                    case ICON_CHECK:
                        shape = GuiDrawn::CHECK;
                        break;
                    case ICON_PLAY:
                        shape = GuiDrawn::PLAY;
                        break;
                    case ICON_SD:
                        image = iconSD;
                        break;
                    case ICON_USB:
                        image = iconUSB;
                        break;
                    case ICON_DVD:
                        image = iconDVD;
                        break;
                    case ICON_SMB:
                        image = iconSMB;
                        break;
                    case ICON_FTP:
                        image = iconFTP;
                        break;
                    default:
                        break;
                }

                if(shape >= 0)
                {
                    fileListShape[i]->setKind((GuiDrawn::Kind)shape);
                    fileList[i]->setIcon(fileListShape[i]);
                }
                else
                {
                    fileListIcon[i]->setImage(image);
                    fileList[i]->setIcon(fileListIcon[i]);
                }
            }
            else
            {
                fileList[i]->setVisible(false);
                fileList[i]->setState(STATE::DISABLED);
            }
        }

        // no row is lit while the highlight is elsewhere: on the tabs, or
        // under a pointer that is off the list
        static bool offList = false; // the pointer is on the screen, but not on a row
        if(pad.validPointer)
        {
            offList = true;
            for(int j = 0; offList && j < size; j++)
                offList = !fileList[j]->isInside(pad.cursor_x, pad.cursor_y);
        }
        else if(!GuiPointerOn(c))
            offList = false;
        bool hide = offList || guiHideSelection;

        if((hide || i != selectedItem) && fileList[i]->getState() == STATE::SELECTED)
            fileList[i]->resetState();
        else if(!hide && i == selectedItem && fileList[i]->getState() == STATE::DEFAULT)
            fileList[selectedItem]->setState(STATE::SELECTED, -1);

        if(!(pad.buttons_h & (INPUT_BTN_UP | INPUT_BTN_DOWN)))
        {
            int currChan = c->getChannel();
            if(pad.validPointer && !fileList[i]->isInside(pad.cursor_x, pad.cursor_y))
                c->setChannel(-1);
            fileList[i]->update(c);
            c->setChannel(currChan);

            // override state chan
            if(fileList[i]->getStateChan() != -1)
                fileList[i]->setState(fileList[i]->getState(), -1);
        }

        if(fileList[i]->getState() == STATE::SELECTED)
        {
            selectedItem = i;
            if(entry) browser.selIndex = index;
        }

        if(selectedItem == i)
            fileListText[i]->setScroll(SCROLL::HORIZONTAL);
        else
            fileListText[i]->setScroll(SCROLL::NONE);
    }

    // update the location of the scroll box based on the position in the file list
    if(positionWiimote > 0)
    {
        position = positionWiimote; // follow wiimote cursor
        scrollbarBoxBtn->setPosition(-45,position+30);
    }
    else if(listChanged)
    {
        int top = scrollbarBoxBtn->getMinY();

        if(browser.numEntries <= size)
        {
            position = top;
        }
        else
        {
            int range = scrollbarBoxBtn->getMaxY() - top;
            position = top + range * browser.pageIndex / (browser.numEntries - size);
        }

        scrollbarBoxBtn->setPosition(-45, position+30);
    }

    listChanged = false;

    if(updateCB)
        updateCB(this);
}
