/****************************************************************************
 * Menu colour themes
 *
 * A slow dark gradient shows bands at 8 bits, and more so from a JPEG, so the
 * background is computed at 8.8 fixed point and dithered down when a theme is
 * chosen. Any colour costs only a table. The background is kept grey and
 * coloured while drawing, a quarter of the memory of a colour picture.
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

#if THEME_MESH_W != THEME_GAIN_W + 2 || THEME_MESH_H != THEME_GAIN_H + 2
#error The colour grid in theme.h does not match the art
#endif

// The background lets a little of a paused video through. Its colours are
// worked out for this alpha, so the draw rounds once.
#define THEME_BG_ALPHA 200

ThemeBackground::ThemeBackground(const u8 *a)
{
    art = a;
    int w = 0, h = 0;
    image = DecodePNGGrey(art, &w, &h, NULL);
    width = w;
    height = h;
    format = GX_TF_I8;
    memset(colours, 0, sizeof(colours));

    // The colour grid's points sit at the centres of its cells, as GridPos
    // places them, and its edges keep the colour of the nearest point
    meshX[0] = 0;
    meshX[THEME_MESH_W - 1] = width;
    for (int i = 0; i < THEME_GAIN_W; i++)
        meshX[i + 1] = (i + 0.5f) * width / THEME_GAIN_W;
    meshY[0] = 0;
    meshY[THEME_MESH_H - 1] = height;
    for (int j = 0; j < THEME_GAIN_H; j++)
        meshY[j + 1] = (j + 0.5f) * height / THEME_GAIN_H;
}

ThemeBackground::~ThemeBackground()
{
    if (image)
        gui_free(image);
}

// Each pixel holds the brightness of its brightest colour, already at
// THEME_BG_ALPHA, and the grid holds each colour's share of it. Where that
// colour is bright enough to clip, the others keep their share.
void ThemeBackground::Render(int theme)
{
    const int w = width, h = height;
    if (!image || theme < 0 || theme >= THEMES || w > THEME_MAX_WIDTH)
        return;
    const ThemeArt &art_ = theme_art[theme];

    // The sparkles are drawn over the old picture, so start from the art
    int dw = 0, dh = 0;
    if (!DecodePNGGrey(art, &dw, &dh, image) || dw != w || dh != h)
        return;

    InitDither();

    // The brightest gain at each point of the grid, and each colour's share
    int peak[THEME_GAIN_H][THEME_GAIN_W];
    for (int j = 0; j < THEME_GAIN_H; j++) {
        for (int i = 0; i < THEME_GAIN_W; i++) {
            const unsigned short *g = art_.gain[j][i];
            int p = g[0] > g[1] ? g[0] : g[1];
            peak[j][i] = p > g[2] ? p : g[2];
        }
    }
    for (int j = 0; j < THEME_MESH_H; j++) {
        const int gj = j == 0 ? 0 : (j > THEME_GAIN_H ? THEME_GAIN_H - 1 : j - 1);
        for (int i = 0; i < THEME_MESH_W; i++) {
            const int gi = i == 0 ? 0 : (i > THEME_GAIN_W ? THEME_GAIN_W - 1 : i - 1);
            for (int c = 0; c < 3; c++)
                colours[j][i][c] = (art_.gain[gj][gi][c] * 255 + peak[gj][gi] / 2) / peak[gj][gi];
        }
    }

    static u8 column[THEME_MAX_WIDTH], columnWeight[THEME_MAX_WIDTH];
    for (int x = 0; x < w; x++) {
        int xi, xw;
        GridPos(x, w, THEME_FIELD_W, xi, xw);
        column[x] = xi;
        columnWeight[x] = xw > 255 ? 255 : xw;
    }

    int fieldRow[4][THEME_FIELD_W];
    u8 *t = image;

    // I8 tiles are 8 pixels wide and 4 tall
    for (int ty = 0; ty < h; ty += 4) {
        for (int line = 0; line < 4; line++) {
            int yi, yw;
            GridPos(ty + line, h, THEME_FIELD_H, yi, yw);
            for (int i = 0; i < THEME_FIELD_W; i++)
                fieldRow[line][i] = (theme_field[yi][i] * (256 - yw) + theme_field[yi + 1][i] * yw) >> 8;
        }

        int gyi, gyw;
        GridPos(ty + 2, h, THEME_GAIN_H, gyi, gyw);

        for (int tx = 0; tx < w; tx += 8, t += 32) {
            // The gains drift slowly, so once per tile is enough
            int gxi, gxw;
            GridPos(tx + 4, w, THEME_GAIN_W, gxi, gxw);
            const int top = peak[gyi][gxi] * (256 - gxw) + peak[gyi][gxi + 1] * gxw;
            const int bottom = peak[gyi + 1][gxi] * (256 - gxw) + peak[gyi + 1][gxi + 1] * gxw;
            const int gain = (top * (256 - gyw) + bottom * gyw) >> 16;

            for (int i = 0; i < 32; i++) {
                const int x = tx + (i & 7), y = ty + (i >> 3);
                const int xi = column[x], xw = columnWeight[x];
                const int *row = fieldRow[i >> 3];
                int v = (row[xi] * (256 - xw) + row[xi + 1] * xw) >> 8;
                v += (t[i] << 8) / THEME_SPARKLE_SCALE; // the grey art holds the sparkles
                int o = (v * gain) >> 8;
                if (o > 65535)
                    o = 65535;
                o = o * THEME_BG_ALPHA / 255 + (dither[y & 63][x & 63] - 128) * THEME_DITHER + 128;
                t[i] = o < 0 ? 0 : (o > 65535 ? 255 : o >> 8);
            }
        }
    }
    DCFlushRange(image, w * h);
}

void ThemeBackground::Draw()
{
    const int alpha = GetAlpha();
    if (!image || !IsVisible() || alpha == 0)
        return;

    // The colours were worked out for THEME_BG_ALPHA, so another alpha (in a
    // fade) scales them
    u8 shaded[THEME_MESH_H][THEME_MESH_W][3];
    const u8 *grid = &colours[0][0][0];
    if (alpha != THEME_BG_ALPHA) {
        u8 *s = &shaded[0][0][0];
        for (int n = 0; n < THEME_MESH_H * THEME_MESH_W * 3; n++) {
            const int c = (grid[n] * alpha + THEME_BG_ALPHA / 2) / THEME_BG_ALPHA;
            s[n] = c > 255 ? 255 : c;
        }
        grid = s;
    }

    Menu_DrawShaded(GetLeft(), GetTop(), width, height, image, GetScaleX(), GetScaleY(),
        alpha, THEME_MESH_W, THEME_MESH_H, meshX, meshY, grid);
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
