/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiButton.h
 ***************************************************************************/

#pragma once

//!Display, manage, and manipulate buttons in the GUI. Buttons can have images, icons, text, and sound set (all of which are optional)
class GuiButton : public GuiElement
{
    public:
        //!Constructor
        //!\param w Width
        //!\param h Height
        GuiButton(int w = 0, int h = 0);
        //!Destructor
        ~GuiButton();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        //!Sets the button's image
        //!\param i Pointer to GuiImage object
        void setImage(GuiElement* i);
        //!Sets the button's image on over
        //!\param i Pointer to GuiImage object
        void setImageOver(GuiElement* i);
        //!Sets the button's image on hold
        //!\param i Pointer to GuiImage object
        void setImageHold(GuiElement* i);
        //!Sets the button's image on click
        //!\param i Pointer to GuiImage object
        void setImageClick(GuiElement* i);
        //!Sets the button's icon
        //!\param i Pointer to GuiImage object
        void setIcon(GuiElement* i);
        //!Sets the button's icon on over
        //!\param i Pointer to GuiImage object
        void setIconOver(GuiElement* i);
        //!Sets the button's icon on hold
        //!\param i Pointer to GuiImage object
        void setIconHold(GuiElement* i);
        //!Sets the button's icon on click
        //!\param i Pointer to GuiImage object
        void setIconClick(GuiElement* i);
        //!Sets the button's label
        //!\param t Pointer to GuiText object
        //!\param n Index of label to set (optional, default is 0)
        void setLabel(GuiText* t, int n = 0);
        //!Sets the button's label on over (eg: different colored text)
        //!\param t Pointer to GuiText object
        //!\param n Index of label to set (optional, default is 0)
        void setLabelOver(GuiText* t, int n = 0);
        //!Sets the button's label on hold
        //!\param t Pointer to GuiText object
        //!\param n Index of label to set (optional, default is 0)
        void setLabelHold(GuiText* t, int n = 0);
        //!Sets the button's label on click
        //!\param t Pointer to GuiText object
        //!\param n Index of label to set (optional, default is 0)
        void setLabelClick(GuiText* t, int n = 0);
        //!Sets the sound to play on over
        //!\param s Pointer to GuiSound object
        void setSoundOver(GuiSound * s);
        //!Sets the sound to play on hold
        //!\param s Pointer to GuiSound object
        void setSoundHold(GuiSound * s);
        //!Sets the sound to play on click
        //!\param s Pointer to GuiSound object
        void setSoundClick(GuiSound * s);
        //!Sets the tooltip for the button
        //!\param t Tooltip
        void setTooltip(GuiTooltip * t);
        //!Constantly called to draw the GuiButton
        void draw();
        //!Constantly called to draw the GuiButton's tooltip
        void drawTooltip();
        //!Resets the text for all contained elements
        void resetText();
        //!Constantly called to allow the GuiButton to respond to updated input data
        //!\param t Pointer to a GuiTrigger, containing the current input data from PAD/WPAD
        void update(GuiTrigger * t);
    protected:
        GuiElement * image; //!< Button image (default)
        GuiElement * imageOver; //!< Button image for STATE::SELECTED
        GuiElement * imageHold; //!< Button image for STATE::HELD
        GuiElement * imageClick; //!< Button image for STATE::CLICKED
        GuiElement * icon; //!< Button icon (drawn after button image)
        GuiElement * iconOver; //!< Button icon for STATE::SELECTED
        GuiElement * iconHold; //!< Button icon for STATE::HELD
        GuiElement * iconClick; //!< Button icon for STATE::CLICKED
        GuiText * label[4]; //!< Label(s) to display (default)
        GuiText * labelOver[4]; //!< Label(s) to display for STATE::SELECTED
        GuiText * labelHold[4]; //!< Label(s) to display for STATE::HELD
        GuiText * labelClick[4]; //!< Label(s) to display for STATE::CLICKED
        GuiSound * soundOver; //!< Sound to play for STATE::SELECTED
        GuiSound * soundHold; //!< Sound to play for STATE::HELD
        GuiSound * soundClick; //!< Sound to play for STATE::CLICKED
        GuiTooltip * tooltip; //!< Tooltip to display on over
};
