/****************************************************************************
 * The parts of the lists that are drawn as shapes: rows, scroll arrows and
 * the small icons
 ***************************************************************************/
#pragma once

#include "libgui/Gui.h"

class GuiDrawn : public GuiElement
{
    public:
        enum Kind {
            ROW,           // the line under a list row
            ROW_LIT,       // a highlighted row
            ARROW_UP,      // 32 x 20
            ARROW_DOWN,
            THUMB,         // 32 x 60, the box of a scrollbar
            FOLDER,        // the icons are 32 x 32
            FOLDER_CHECKED,
            BOX,
            BOX_CHECKED,
            CHECK,
            PLAY
        };

        // w is the width of a row. The other kinds have their own size.
        GuiDrawn(Kind kind, int w = 0);
        void setKind(Kind kind);
        void setRowWidth(int w);
        void draw() override;

    private:
        void build();

        Kind kind;
        GuiMesh mesh;
        bool built;
        std::vector<MeshVertex> scratch;
};

// The dark track a scrollbar's box slides in
void SetScrollTrack(GuiShape &track, int listHeight);
