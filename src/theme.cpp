/****************************************************************************
 * Menu colour themes
 *
 * A slow dark gradient shows bands at 8 bits, and more so from a JPEG, so the
 * background is computed at 8.8 fixed point and dithered down when a theme is
 * chosen. Any colour costs only a table. The background is kept as three
 * grey layers, three quarters of the memory of a colour picture.
 ***************************************************************************/
#include <gccore.h>
#include <string.h>

#include "libwiigui/gui.h"
#include "theme.h"
#include "theme_background.h"
#include "theme_art.h"
#include "utils/pngu.h"
#include "video.h"

#define THEMES ((int)(sizeof(theme_art) / sizeof(theme_art[0])))
#define THEME_MAX_WIDTH 1024
#define THEME_DITHER 3 // brightness steps

int ThemeCount()
{
    return THEMES;
}

const char *ThemeName(int index)
{
    return theme_art[index].name;
}

int ThemeFind(const char *name)
{
    for (int i = 0; i < THEMES; i++)
        if (strcmp(theme_art[i].name, name) == 0)
            return i;
    return -1;
}

// Interleaved gradient noise, THEME_DITHER steps wide. The background is
// drawn at 200 of 255, the flicker filter averages three lines, and the TV
// signal has fewer steps than the picture. Each rounds again, and a dither
// two steps wide did not survive them.
static u8 dither[64][64];
static bool ditherReady = false;

static void InitDither()
{
    if (ditherReady)
        return;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            float f = 0.06711056f * x + 0.00583715f * y;
            f = 52.9829189f * (f - (int)f);
            dither[y][x] = (u8)((f - (int)f) * 256.0f);
        }
    }
    ditherReady = true;
}

// A position on a grid whose points sit at the centres of n equal cells
static inline void GridPos(int pos, int size, int n, int &index, int &weight)
{
    int p = ((2 * pos + 1) * n * 128) / size - 128; // 8.8
    if (p < 0)
        p = 0;
    index = p >> 8;
    if (index >= n - 1) {
        index = n - 2;
        weight = 256;
    }
    else
        weight = p & 255;
}

// The background lets a little of a paused video through. Its colours are
// worked out for this alpha, so the draw rounds once.
#define THEME_BG_ALPHA 200

// The picture is as wide as the picture the Wii sends to the TV, so each of
// its pixels is drawn as one pixel there. Smoothing it to another size would
// round it again and wipe out the dither. A 4:3 screen shows the left of the
// art, and a wide screen all of it, squeezed.
#define THEME_BG_WIDTH 640

// The glow keeps this share of its range, in percent, around its average.
// A gentler slope crosses fewer brightness steps, so fewer steps show.
#define THEME_BG_RANGE 50

ThemeBackground::ThemeBackground(const u8 *a)
{
    art = a;
    format = GX_TF_I8;
}

ThemeBackground::~ThemeBackground()
{
    if (image)
        gui_free(image);
}

// The offset of a pixel in an I8 texture, in tiles 8 wide and 4 tall
static inline int TileI8(int x, int y, int w)
{
    return (((y >> 2) * (w >> 3) + (x >> 3)) << 5) + ((y & 3) << 3) + (x & 7);
}

// Each layer holds its colour already at THEME_BG_ALPHA, so drawing it
// rounds nothing.
void ThemeBackground::Render(int theme)
{
    if (theme < 0 || theme >= THEMES)
        return;
    const ThemeArt &themeArt = theme_art[theme];

    // The grey art, which also holds the sparkles, is only needed here
    int aw = 0, ah = 0;
    u8 *src = DecodePNGGrey(art, &aw, &ah, NULL);
    if (!src)
        return;
    const int w = THEME_BG_WIDTH, h = ah;
    if (aw < w || aw > THEME_MAX_WIDTH || (image && height != h)) {
        gui_free(src);
        return;
    }
    if (!image) {
        image = (u8 *)gui_memalign(32, w * h * 3);
        if (!image) {
            gui_free(src);
            return;
        }
        width = w;
        height = h;
    }
    const int span = screenwidth > w ? aw : w; // art columns across the screen

    InitDither();

    // Where each column of the picture takes the art from
    static short artCol[THEME_BG_WIDTH], artFrac[THEME_BG_WIDTH];
    static short fieldCol[THEME_BG_WIDTH], fieldWeight[THEME_BG_WIDTH];
    static short gainCol[THEME_BG_WIDTH], gainWeight[THEME_BG_WIDTH];
    for (int x = 0; x < w; x++) {
        int pos = ((2 * x + 1) * span * 128) / w - 128; // the centre of the pixel on the art, 8.8
        if (pos < 0)
            pos = 0;
        int a = pos >> 8, f = pos & 255;
        if (a > aw - 2) {
            a = aw - 2;
            f = 256;
        }
        artCol[x] = a;
        artFrac[x] = f;
        int i, wt;
        GridPos(a, aw, THEME_FIELD_W, i, wt);
        fieldCol[x] = i;
        fieldWeight[x] = wt;
        GridPos(a, aw, THEME_GAIN_W, i, wt);
        gainCol[x] = i;
        gainWeight[x] = wt;
    }

    int middle = 0;
    for (int j = 0; j < THEME_FIELD_H; j++)
        for (int i = 0; i < THEME_FIELD_W; i++)
            middle += theme_field[j][i];
    middle /= THEME_FIELD_H * THEME_FIELD_W;

    const int layer = w * h;
    int fieldRow[THEME_FIELD_W], gainRow[THEME_GAIN_W][3];
    for (int y = 0; y < h; y++) {
        int yi, yw;
        GridPos(y, h, THEME_FIELD_H, yi, yw);
        for (int i = 0; i < THEME_FIELD_W; i++) {
            const int f = (theme_field[yi][i] * (256 - yw) + theme_field[yi + 1][i] * yw) >> 8;
            fieldRow[i] = middle + (f - middle) * THEME_BG_RANGE / 100;
        }
        GridPos(y, h, THEME_GAIN_H, yi, yw);
        for (int i = 0; i < THEME_GAIN_W; i++)
            for (int c = 0; c < 3; c++)
                gainRow[i][c] = (themeArt.gain[yi][i][c] * (256 - yw) + themeArt.gain[yi + 1][i][c] * yw) >> 4; // 8.12

        for (int x = 0; x < w; x++) {
            const int fc = fieldCol[x], fw = fieldWeight[x];
            int v = (fieldRow[fc] * (256 - fw) + fieldRow[fc + 1] * fw) >> 8;
            const int a = artCol[x], f = artFrac[x];
            const int sparkle = src[TileI8(a, y, aw)] * (256 - f) + src[TileI8(a + 1, y, aw)] * f;
            v += sparkle / THEME_SPARKLE_SCALE;
            const int gc = gainCol[x], gw = gainWeight[x];
            const int d = (dither[y & 63][x & 63] - 128) * THEME_DITHER + 128;
            const int at = TileI8(x, y, w);
            for (int c = 0; c < 3; c++) {
                const int gain = (gainRow[gc][c] * (256 - gw) + gainRow[gc + 1][c] * gw) >> 8;
                int o = (v * gain) >> 12;
                if (o > 65535)
                    o = 65535;
                o = o * THEME_BG_ALPHA / 255 + d;
                image[c * layer + at] = o < 0 ? 0 : (o > 65535 ? 255 : o >> 8);
            }
        }
    }
    gui_free(src);
    DCFlushRange(image, layer * 3);
}

void ThemeBackground::Draw()
{
    const int alpha = GetAlpha();
    if (!image || !IsVisible() || alpha == 0)
        return;

    // Across the whole screen, which a wide screen draws in the same 640
    // pixels as a 4:3 one
    const f32 scaleX = (f32)screenwidth / width;
    const int layer = width * height;
    Menu_DrawLayers(GetLeft() + (screenwidth - width) * 0.5f, GetTop(), width, height,
        image, image + layer, image + layer * 2, scaleX, 1, alpha, THEME_BG_ALPHA);
    UpdateEffects();
}

void ThemeTint(GuiImageData *image, int theme)
{
    u8 *t = image->GetImage();
    if (!t || theme < 0 || theme >= THEMES)
        return;
    const ThemeArt &art = theme_art[theme];
    // Tiles are always whole, so the size may round up
    const int w = (image->GetTextureWidth() + 3) & ~3, h = (image->GetTextureHeight() + 3) & ~3;
    const int bytes = w * h * 4;

    for (int n = 0; n < bytes; n += 64, t += 64) {
        for (int i = 0; i < 16; i++) {
            // Textures hold colour multiplied by alpha: tint the plain grey, then multiply again
            const int alpha = t[i * 2];
            if (alpha == 0)
                continue;
            int grey = (t[i * 2 + 1] * 255 + alpha / 2) / alpha;
            if (grey > 255)
                grey = 255;
            const int pos = grey * (THEME_RAMP - 1);
            int seg = pos / 255;
            if (seg > THEME_RAMP - 2)
                seg = THEME_RAMP - 2;
            const int f = pos - seg * 255;
            const unsigned char *a = art.ramp[seg], *b = art.ramp[seg + 1];
            const int r = (a[0] * (255 - f) + b[0] * f + 127) / 255;
            const int g = (a[1] * (255 - f) + b[1] * f + 127) / 255;
            const int bl = (a[2] * (255 - f) + b[2] * f + 127) / 255;
            t[i * 2 + 1] = (r * alpha + 127) / 255;
            t[32 + i * 2] = (g * alpha + 127) / 255;
            t[33 + i * 2] = (bl * alpha + 127) / 255;
        }
    }
    DCFlushRange(image->GetImage(), bytes);
}
