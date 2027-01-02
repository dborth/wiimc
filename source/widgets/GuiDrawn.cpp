/****************************************************************************
 * The parts of the lists that are drawn as shapes
 ***************************************************************************/
#include "GuiDrawn.h"

static GuiFill Solid(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
{
    return GuiFill::solid((PixelColor){r, g, b, a});
}

static GuiFill Fade(uint8_t top, uint8_t bottom)
{
    return GuiFill::linear((PixelColor){top, top, top, 255}, (PixelColor){bottom, bottom, bottom, 255}, 90);
}

static void Tick(GuiMesh &mesh, float x, float y, float s, float w, const GuiFill &fill)
{
    mesh.addPolygon({{x, y + 4 * s}, {x + w, y + 3 * s}, {x + 4 * s, y + 6 * s}, {x + 10 * s, y - 2 * s},
        {x + 10 * s + w, y - s}, {x + 4 * s, y + 9 * s}}, fill);
}

static void Folder(GuiMesh &mesh)
{
    mesh.addRoundRect(GuiRect(8, 7, 9, 5), GuiCorners(2), Solid(0, 0, 0));
    mesh.addRoundRect(GuiRect(9, 8, 7, 4), GuiCorners(1), Solid(120, 120, 120));
    mesh.addRoundRect(GuiRect(8, 9, 17, 15), GuiCorners(2), Solid(0, 0, 0));
    mesh.addRoundRect(GuiRect(9, 10, 15, 13), GuiCorners(1), Fade(96, 44));
}

static void Box(GuiMesh &mesh)
{
    mesh.strokeRoundRect(GuiRect(10, 10, 15, 15), GuiCorners(1), 2, STROKE::INSIDE, Fade(220, 140));
}

GuiDrawn::GuiDrawn(Kind k, int w) : kind(k), built(false)
{
    width = w;
    setKind(k);
}

void GuiDrawn::setKind(Kind k)
{
    kind = k;
    built = false;

    if (k == ARROW_UP || k == ARROW_DOWN) {
        width = 32;
        height = 20;
    }
    else if (k == THUMB) {
        width = 32;
        height = 60;
    }
    else {
        if (k != ROW && k != ROW_LIT)
            width = 32;
        height = 32;
    }
}

void GuiDrawn::setRowWidth(int w)
{
    width = w;
    built = false;
}

// Shapes with their top left corner at 0,0
void GuiDrawn::build()
{
    const float scale = platform->getVideo()->getUIScale();
    mesh = GuiMesh(scale > 0 ? 1.0f / scale : 1.0f);

    switch (kind) {
        case ROW:
            mesh.addRect(GuiRect(0, 30, width, 1), Solid(173, 173, 173, 50), false);
            mesh.addRect(GuiRect(0, 31, width, 1), Solid(0, 0, 0, 66), false);
            break;
        case ROW_LIT:
            mesh.addRect(GuiRect(0, 0, width, 30), Solid(255, 255, 255, 33), false);
            mesh.addRect(GuiRect(0, 30, width, 1), Solid(208, 208, 208, 77), false);
            mesh.addRect(GuiRect(0, 31, width, 1), Solid(94, 94, 94, 90), false);
            break;
        case ARROW_UP:
            mesh.addPolygon({{5, 14}, {16, 4}, {28, 14}, {25, 17}, {16, 9}, {8, 17}}, Solid(255, 255, 255));
            break;
        case ARROW_DOWN:
            mesh.addPolygon({{5, 6}, {8, 3}, {16, 11}, {25, 3}, {28, 6}, {16, 16}}, Solid(255, 255, 255));
            break;
        case THUMB:
            mesh.addRoundRect(GuiRect(4, 4, 24, 53), GuiCorners(12), Solid(255, 255, 255));
            break;
        case FOLDER:
            Folder(mesh);
            break;
        case FOLDER_CHECKED:
            Folder(mesh);
            Tick(mesh, 11, 13, 1, 2.5f, Solid(255, 255, 255));
            break;
        case BOX:
            Box(mesh);
            break;
        case BOX_CHECKED:
            Box(mesh);
            Tick(mesh, 12, 14, 1, 2.5f, Solid(255, 255, 255));
            break;
        case CHECK:
            mesh.addLine(GuiPoint(9, 17), GuiPoint(15.5f, 23), 6, Solid(0, 0, 0));
            mesh.addLine(GuiPoint(14, 24), GuiPoint(24, 10), 6, Solid(0, 0, 0));
            mesh.addLine(GuiPoint(10, 18), GuiPoint(15.5f, 22), 3, Solid(130, 215, 30));
            mesh.addLine(GuiPoint(14.5f, 23), GuiPoint(23.5f, 11), 3, Solid(130, 215, 30));
            break;
        case PLAY:
            mesh.addPolygon({{12, 10}, {24, 17}, {12, 24}}, Solid(0, 0, 0));
            mesh.addPolygon({{13, 12}, {22, 17}, {13, 22}},
                GuiFill::linear((PixelColor){190, 235, 60, 255}, (PixelColor){100, 190, 0, 255}, 90));
            break;
    }
    built = true;
}

void GuiDrawn::draw()
{
    const int alpha = getAlpha();
    if (!isVisible() || alpha == 0)
        return;

    if (!built)
        build();

    const float x = getLeft(), y = getTop();
    scratch = mesh.vertices();
    for (size_t i = 0; i < scratch.size(); i++) {
        scratch[i].x += x;
        scratch[i].y += y;
        scratch[i].c.a = (scratch[i].c.a * alpha + 127) / 255;
    }
    if (!scratch.empty())
        platform->getVideo()->getImageRenderer()->drawMesh(scratch.data(), scratch.size());
    updateEffects();
}

GuiBar::GuiBar(int length, bool up) : upright(up), value(0)
{
    width = up ? 16 : length;
    height = up ? length : 16;
}

void GuiBar::setValue(float v)
{
    value = v < 0 ? 0 : (v > 1 ? 1 : v);
}

// Shapes with their top left corner at 0,0
void GuiBar::build(GuiMesh &mesh) const
{
    // lit from above, or from the left when upright
    const float angle = upright ? 0 : 90;

    mesh.addRoundRect(GuiRect(0, 0, width, height), GuiCorners(8),
        GuiFill::linear((PixelColor){250, 250, 250, 255}, (PixelColor){153, 153, 153, 255}, angle));

    const float length = value * (upright ? height : width);
    if (length <= 0)
        return;

    const GuiFill blue = GuiFill::linear((PixelColor){120, 180, 214, 255}, (PixelColor){20, 70, 100, 255}, angle);
    const bool full = value >= 1;
    const float end = length < 8 ? length : 8; // the corners of a short fill

    if (upright) {
        GuiCorners corners(full ? end : 0);
        corners.bl = corners.br = end;
        mesh.addRoundRect(GuiRect(0, height - length, width, length), corners, blue);
        if (!full)
            mesh.addRect(GuiRect(0, height - length, width, 1), Solid(0, 0, 0, 110), false);
    }
    else {
        GuiCorners corners(full ? end : 0);
        corners.tl = corners.bl = end;
        mesh.addRoundRect(GuiRect(0, 0, length, height), corners, blue);
        if (!full)
            mesh.addRect(GuiRect(length - 1, 0, 1, height), Solid(0, 0, 0, 110), false);
    }
}

void GuiBar::draw()
{
    const int alpha = getAlpha();
    if (!isVisible() || alpha == 0)
        return;

    const float scale = platform->getVideo()->getUIScale();
    GuiMesh mesh(scale > 0 ? 1.0f / scale : 1.0f);
    build(mesh);

    const float x = getLeft(), y = getTop();
    scratch = mesh.vertices();
    for (size_t i = 0; i < scratch.size(); i++) {
        scratch[i].x += x;
        scratch[i].y += y;
        scratch[i].c.a = (scratch[i].c.a * alpha + 127) / 255;
    }
    if (!scratch.empty())
        platform->getVideo()->getImageRenderer()->drawMesh(scratch.data(), scratch.size());
    updateEffects();
}

static PixelColor Gray(uint8_t v, uint8_t a = 255)
{
    return (PixelColor){v, v, v, a};
}

void SetDialogBox(GuiShape &box, int height)
{
    box.setSize(556, height);
    box.setCorners(GuiCorners(30.0f));
    box.setPaint(GuiPaint().gradient(Gray(28), Gray(0)).stroke(1.5f, Gray(100, 170)).shadow(3, Gray(0, 200), 0, 0));
}

void SetDialogButton(GuiShape &button, bool lit)
{
    button.setSize(DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT);
    button.setCapsule();
    button.setPaint(GuiPaint().gradient(Gray(lit ? 78 : 58), Gray(0)).stroke(1.5f, Gray(lit ? 150 : 105)));
}

void SetKeyShape(GuiShape &key, int width, bool lit)
{
    key.setSize(width, KEY_SIZE);
    key.setCorners(GuiCorners(10.0f));
    key.setPaint(GuiPaint().gradient(Gray(lit ? 22 : 48), Gray(lit ? 10 : 20)).stroke(1.0f, Gray(112)));
}

void SetBarPill(GuiShape &pill, int width)
{
    pill.setSize(width, 47);
    pill.setPosition(0, 1);
    pill.setCapsule();
    pill.setPaint(GuiPaint().gradient((PixelColor){31, 31, 31, 255}, (PixelColor){3, 3, 3, 255}, 90));
}

void SetScrollTrack(GuiShape &track, int listHeight)
{
    track.setSize(30, listHeight - 73);
    track.setCapsule();
    track.setPaint(GuiPaint().color((PixelColor){0, 0, 0, 145}));
}
