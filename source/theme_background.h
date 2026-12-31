/****************************************************************************
 * The menu background, built from grey art for each colour theme
 ***************************************************************************/
#ifndef _THEME_BACKGROUND_H_
#define _THEME_BACKGROUND_H_

#include "libwiigui/gui.h"

// The background is kept as three grey layers, one each for red, green, and
// blue, one byte a pixel each, and the graphics chip puts them together
// while drawing.
class ThemeBackground : public GuiImage
{
    public:
        //!\param art Grey art (PNG), which also holds the sparkles
        ThemeBackground(const u8 *art);
        ~ThemeBackground();
        //!Builds the picture for a theme
        void Render(int theme);
        void Draw();
    private:
        const u8 *art;
};

#endif
