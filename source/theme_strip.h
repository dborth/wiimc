/****************************************************************************
 * Menu parts drawn as shapes in the theme's colours
 ***************************************************************************/
#ifndef _THEME_STRIP_H_
#define _THEME_STRIP_H_

#include "gui.h"

// The line under the icons, the bottom button and its arrow, drawn as shapes
// in the theme's colours
class ThemeStrip : public GuiElement
{
    public:
        enum Kind { DIVIDER, BUTTON, BUTTON_OVER, ARROW };

        // A divider or button is as wide as asked for; an arrow ignores width
        ThemeStrip(Kind kind, int width = 0);
        void draw() override;

    private:
        void build(GuiMesh &mesh) const;

        Kind kind;
        std::vector<MeshVertex> scratch;
};

#endif
