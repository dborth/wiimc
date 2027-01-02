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

// A progress bar, or a volume bar when upright. It fills from the left, or
// from the bottom.
class GuiBar : public GuiElement
{
    public:
        GuiBar(int length, bool upright = false);
        void setValue(float v); // 0 to 1
        float getValue() const { return value; }
        void draw() override;

    private:
        void build(GuiMesh &mesh) const;

        bool upright;
        float value;
        std::vector<MeshVertex> scratch;
};

#define DIALOG_BUTTON_WIDTH 232
#define DIALOG_BUTTON_HEIGHT 44
#define KEY_SIZE 40

// The box behind a dialog, 556 wide; a button in it; and a key or text box
// of the on-screen keyboard. lit is the highlighted look.
void SetDialogBox(GuiShape &box, int height);
void SetDialogButton(GuiShape &button, bool lit);
void SetKeyShape(GuiShape &key, int width, bool lit);

// The dark capsule behind the playback buttons
void SetBarPill(GuiShape &pill, int width);

// The dark track a scrollbar's box slides in
void SetScrollTrack(GuiShape &track, int listHeight);
