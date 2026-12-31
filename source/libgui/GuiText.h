/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiText.h
 ***************************************************************************/

#pragma once

//!Display, manage, and manipulate text in the GUI
class GuiText : public GuiElement
{
    public:
        //!Constructor
        //!\param t Text
        //!\param s Font size
        //!\param c Font color
        GuiText(const char * t, int s, PixelColor c);
        //!\overload
        //!Assumes setPresets() has been called to setup preferred text attributes
        //!\param t Text
        GuiText(const char * t);
        //!Destructor
        ~GuiText();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        //!Sets the text of the GuiText element
        //!\param t Text
        void setText(const char * t);
        //!Sets the text of the GuiText element
        //!\param t UTF-8 Text
        void setWText(wchar_t * t);
        //!Gets the translated text length of the GuiText element
        int getLength();
        //!Sets up preset values to be used by GuiText(t)
        //!Useful when printing multiple text elements, all with the same attributes set
        //!\param sz Font size
        //!\param c Font color
        //!\param w Maximum width of texture image (for text wrapping)
        //!\param s Font size
        //!\param h Text alignment (horizontal)
        //!\param v Text alignment (vertical)
        void setPresets(int sz, PixelColor c, int w, u16 s, ALIGN_H h, ALIGN_V v);
        //!Sets the font size
        //!\param s Font size
        void setFontSize(int s);
        //!Sets the maximum width of the drawn texture image
        //!\param w Maximum width
        void setMaxWidth(int w);
        //!Gets the width of the text when rendered
        int getTextWidth();
        //!Enables/disables text scrolling
        //!\param s Scrolling on/off
        void setScroll(SCROLL s);
        //!Enables/disables text wrapping
        //!\param w Wrapping on/off
        //!\param width Maximum width (0 to disable)
        void setWrap(bool w, int width = 0);
        //!Sets the font color
        //!\param c Font color
        void setColor(PixelColor c);
        //!Sets the FreeTypeGX style attributes
        //!\param s Style attributes
        void setStyle(u16 s);
        //!Draws the text with thickened strokes
        //!\param b Bold on/off
        void setBold(bool b);
        //!Sets the text alignment
        //!\param hor Horizontal alignment (ALIGN_H::LEFT, ALIGN_H::RIGHT, ALIGN_H::CENTRE)
        //!\param vert Vertical alignment (ALIGN_V::TOP, ALIGN_V::BOTTOM, ALIGN_V::MIDDLE)
        void setAlignment(ALIGN_H hor, ALIGN_V vert);
        //!Updates the text to the selected language
        void resetText();
        //!Constantly called to draw the text
        void draw();
    protected:
        wchar_t* toWchar(const char * t);
        FreeTypeGX *font(int s);
        PixelColor color; //!< Font color
        wchar_t* text; //!< Translated Unicode text value
        wchar_t *textDyn[20]; //!< Text value, if max width, scrolling, or wrapping enabled
        int textDynNum; //!< Number of text lines
        char * origText; //!< Original text data (English)
        int size; //!< Font size
        int maxWidth; //!< Maximum width of the generated text object (for text wrapping)
        SCROLL textScroll; //!< Scrolling toggle
        int textScrollPos; //!< Current starting index of text string for scrolling
        int textScrollInitialDelay; //!< Delay to wait before starting to scroll
        int textScrollDelay; //!< Scrolling speed
        u16 style; //!< FreeTypeGX style attributes
        bool bold; //!< Thickened strokes toggle
        bool wrap; //!< Wrapping toggle
};
