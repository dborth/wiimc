/****************************************************************************
 * The menu background, built from grey art for each colour theme
 ***************************************************************************/
#ifndef _THEME_BACKGROUND_H_
#define _THEME_BACKGROUND_H_

#include "gui.h"

// The background is kept as three grey layers, one each for red, green, and
// blue, one byte a pixel each, and the graphics chip puts them together
// while drawing.
class ThemeBackground : public GuiElement
{
    public:
        //!\param art Grey art (PNG), which also holds the sparkles
        ThemeBackground(const u8 *art);
        ~ThemeBackground();
        //!Builds the picture for a theme
        void Render(int theme);
        void draw();
    private:
        const u8 *art;
        u8 *image = NULL; // the three layers
};

#endif
