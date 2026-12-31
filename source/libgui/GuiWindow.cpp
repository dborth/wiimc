/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiWindow.cpp
 *
 * GUI class definitions
 ***************************************************************************/

#include "Gui.h"

GuiWindow::GuiWindow()
{
    width = 0;
    height = 0;
    focus = 0; // allow focus
}

GuiWindow::GuiWindow(int w, int h)
{
    width = w;
    height = h;
    focus = 0; // allow focus
}

GuiWindow::~GuiWindow()
{
}

// overloaded new operator
void *GuiWindow::operator new(size_t size)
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
void GuiWindow::operator delete(void *p)
{
    gui_free(p);
}

// overloaded new operator for arrays
void *GuiWindow::operator new[](size_t size)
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
void GuiWindow::operator delete[](void *p)
{
    gui_free(p);
}

void GuiWindow::append(GuiElement* e)
{
    if (e == NULL)
        return;

    remove(e);
    _elements.push_back(e);
    e->setParent(this);
}

void GuiWindow::insert(GuiElement* e, u32 index)
{
    if (e == NULL || index > (_elements.size() - 1))
        return;

    remove(e);
    _elements.insert(_elements.begin()+index, e);
    e->setParent(this);
}

void GuiWindow::remove(GuiElement* e)
{
    if (e == NULL)
        return;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        if(e == _elements.at(i))
        {
            _elements.erase(_elements.begin()+i);
            break;
        }
    }
}

void GuiWindow::removeAll()
{
    _elements.clear();
}

bool GuiWindow::find(GuiElement* e)
{
    if (e == NULL)
        return false;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
        if(e == _elements.at(i))
            return true;
    return false;
}

GuiElement* GuiWindow::getGuiElementAt(u32 index) const
{
    if (index >= _elements.size())
        return NULL;
    return _elements.at(index);
}

u32 GuiWindow::getSize()
{
    return _elements.size();
}

void GuiWindow::draw()
{
    if(_elements.size() == 0 || !this->isVisible())
        return;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try { _elements.at(i)->draw(); }
        catch (const std::exception& e) { }
    }

    this->updateEffects();
}

void GuiWindow::drawTooltip()
{
    if(_elements.size() == 0 || !this->isVisible())
        return;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; i++)
    {
        try { _elements.at(i)->drawTooltip(); }
        catch (const std::exception& e) { }
    }
}

void GuiWindow::resetState()
{
    if(state != STATE::DISABLED)
        state = STATE::DEFAULT;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try { _elements.at(i)->resetState(); }
        catch (const std::exception& e) { }
    }
}

void GuiWindow::setState(STATE s, int c)
{
    state = s;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try { _elements.at(i)->setState(s, c); }
        catch (const std::exception& e) { }
    }
}

void GuiWindow::setVisible(bool v)
{
    visible = v;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try { _elements.at(i)->setVisible(v); }
        catch (const std::exception& e) { }
    }
}

void GuiWindow::setFocus(int f)
{
    focus = f;

    if(f == 1)
        this->moveSelectionVert(1);
    else
        this->resetState();
}

void GuiWindow::changeFocus(GuiElement* e)
{
    if(parentElement)
        return; // this is only intended for the main window

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        if(e == _elements.at(i))
            _elements.at(i)->setFocus(1);
        else if(_elements.at(i)->isFocused() == 1)
            _elements.at(i)->setFocus(0);
    }
}

void GuiWindow::toggleFocus(GuiTrigger * t)
{
    if(parentElement)
        return; // this is only intended for the main window

    int found = -1;
    int i;

    int elemSize = _elements.size();

    // look for currently in focus element
    for (i = 0; i < elemSize; ++i)
    {
        try
        {
            if(_elements.at(i)->isFocused() == 1)
            {
                found = i;
                break;
            }
        }
        catch (const std::exception& e) { }
    }

    // element with focus not found, try to give focus
    if(found == -1)
    {
        for (i = 0; i < elemSize; ++i)
        {
            try
            {
                if(_elements.at(i)->isFocused() == 0 && _elements.at(i)->getState() != STATE::DISABLED) // focus is possible (but not set)
                {
                    _elements.at(i)->setFocus(1); // give this element focus
                    break;
                }
            }
            catch (const std::exception& e) { }
        }
    }
}

int GuiWindow::getSelected()
{
    // find selected element
    int found = -1;
    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try
        {
            if(_elements.at(i)->getState() == STATE::SELECTED)
            {
                found = int(i);
                break;
            }
        }
        catch (const std::exception& e) { }
    }
    return found;
}

void GuiWindow::selectOnly(int n)
{
    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try
        {
            if(int(i) == n)
                _elements.at(i)->setState(STATE::SELECTED);
            else if(_elements.at(i)->getState() == STATE::SELECTED)
                _elements.at(i)->resetState();
        }
        catch (const std::exception& e) { }
    }
}

// set element to left/right as selected
// there's probably a more clever way to do this, but this way works
void GuiWindow::moveSelectionHor(int dir)
{
    int found = -1;
    u16 left = 0;
    u16 top = 0;
    u32 i;
    u32 elemSize = _elements.size();

    int selected = this->getSelected();

    if(selected >= 0)
    {
        left = _elements.at(selected)->getLeft();
        top = _elements.at(selected)->getTop();
    }


    // look for a button on the same row, to the left/right
    for (i = 0; i < elemSize; ++i)
    {
        try
        {
            if(_elements.at(i)->isSelectable())
            {
                if(_elements.at(i)->getLeft()*dir > left*dir && _elements.at(i)->getTop() == top)
                {
                    if(found == -1)
                        found = int(i);
                    else if(_elements.at(i)->getLeft()*dir < _elements.at(found)->getLeft()*dir)
                        found = int(i); // this is a better match
                }
            }
        }
        catch (const std::exception& e) { }
    }
    if(found >= 0)
        goto matchfound;

    // match still not found, let's try the first button in the next row
    for (i = 0; i < elemSize; ++i)
    {
        try
        {
            if(_elements.at(i)->isSelectable())
            {
                if(_elements.at(i)->getTop()*dir > top*dir)
                {
                    if(found == -1)
                        found = i;
                    else if(_elements.at(i)->getTop()*dir < _elements.at(found)->getTop()*dir)
                        found = i; // this is a better match
                    else if(_elements.at(i)->getTop()*dir == _elements.at(found)->getTop()*dir
                        &&
                        _elements.at(i)->getLeft()*dir < _elements.at(found)->getLeft()*dir)
                        found = i; // this is a better match
                }
            }
        }
        catch (const std::exception& e) { }
    }

    // match found
    matchfound:
    if(found >= 0)
        this->selectOnly(found);
}

bool guiUpMoved = false;
bool guiUpAtTop = false;
bool guiHideSelection = false;

bool GuiPointerOn(GuiTrigger *t)
{
    static u64 seen = 0;

    if(t->wpad->ir.valid)
    {
        seen = gettime();
        return true;
    }
    return seen && diff_usec(seen, gettime()) < 500000;
}

bool GuiWindow::moveSelectionVert(int dir)
{
    int found = -1;
    u16 left = 0;
    u16 top = 0;

    int selected = this->getSelected();

    if(selected >= 0)
    {
        left = _elements.at(selected)->getLeft();
        top = _elements.at(selected)->getTop();
    }

    // look for a button above/below, with the least horizontal difference
    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try
        {
            if(_elements.at(i)->isSelectable())
            {
                if(_elements.at(i)->getTop()*dir > top*dir)
                {
                    if(found == -1)
                        found = i;
                    else if(_elements.at(i)->getTop()*dir < _elements.at(found)->getTop()*dir)
                        found = i; // this is a better match
                    else if(_elements.at(i)->getTop()*dir == _elements.at(found)->getTop()*dir
                            &&
                            abs(_elements.at(i)->getLeft() - left) <
                            abs(_elements.at(found)->getLeft() - left))
                        found = i;
                }
            }
        }
        catch (const std::exception& e) { }
    }
    if(found >= 0)
        this->selectOnly(found);

    return found >= 0;
}

void GuiWindow::resetText()
{
    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; i++)
    {
        try { _elements.at(i)->resetText(); }
        catch (const std::exception& e) { }
    }
}

void GuiWindow::update(GuiTrigger * t)
{
    if(_elements.size() == 0 || (state == STATE::DISABLED && parentElement))
        return;

    u32 elemSize = _elements.size();
    for (u32 i = 0; i < elemSize; ++i)
    {
        try { _elements.at(i)->update(t); }
        catch (const std::exception& e) { }
    }

    this->toggleFocus(t);

    // only send actions to this window if it's in focus; the pointer owns the
    // highlight while it's on screen
    if(focus && !t->wpad->ir.valid)
    {
        // pad/joystick navigation
        if(t->right())
            this->moveSelectionHor(1);
        else if(t->left())
            this->moveSelectionHor(-1);
        else if(t->down())
            this->moveSelectionVert(1);
        else if(t->up())
        {
            if(this->moveSelectionVert(-1))
                guiUpMoved = true;
            else
                guiUpAtTop = true;
        }
    }

    if(updateCB)
        updateCB(this);
}
