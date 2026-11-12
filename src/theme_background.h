/****************************************************************************
 * The menu background, built from grey art for each colour theme
 ***************************************************************************/
#ifndef _THEME_BACKGROUND_H_
#define _THEME_BACKGROUND_H_

#include "libwiigui/gui.h"

// The background is kept grey, one byte a pixel, and the graphics chip adds
// the theme's colours while drawing from the art's grid of colours, with one
// more point at each edge (THEME_GAIN_W + 2 by THEME_GAIN_H + 2).
#define THEME_MESH_W 14
#define THEME_MESH_H 10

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
        u8 colours[THEME_MESH_H][THEME_MESH_W][3];
        f32 meshX[THEME_MESH_W];
        f32 meshY[THEME_MESH_H];
};

#endif
