/****************************************************************************
 * Menu colour themes
 *
 * A slow dark gradient shows bands at 8 bits, and more so from a JPEG, so the
 * background is computed at 8.8 fixed point and dithered down to 8 bits when
 * a theme is chosen. Any colour costs only a table. The background is kept
 * as three grey layers, three quarters of the memory of a colour picture.
 ***************************************************************************/
#include <gccore.h>
#include <string.h>

#include "gui.h"
#include "theme.h"
#include "theme_background.h"
#include "theme_strip.h"
#include "theme_art.h"
#include "theme_noise.h"
#include "video.h"

#define THEMES ((int)(sizeof(theme_art) / sizeof(theme_art[0])))
#define THEME_MAX_WIDTH 1024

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
// A gentler slope crosses fewer brightness steps.
#define THEME_BG_RANGE 50

// The weights of a smooth curve through four grid points (Catmull-Rom), for
// a place between the middle two. A straight blend of two points leaves a
// crease at every grid line where the colour changes fast.
static void CurveWeights(int weight, short out[4])
{
    const int t = weight, t2 = t * t >> 8, t3 = t2 * t >> 8; // 8.8
    out[0] = (-t3 + 2 * t2 - t) / 2;
    out[1] = (3 * t3 - 5 * t2 + 512) / 2;
    out[3] = (t3 - t2) / 2;
    out[2] = 256 - out[0] - out[1] - out[3];
}

// One of four grid points around index, kept inside the grid
static inline int CurvePoint(int index, int i, int n)
{
    const int p = index - 1 + i;
    return p < 0 ? 0 : (p > n - 1 ? n - 1 : p);
}

ThemeBackground::ThemeBackground(const u8 *a)
{
    art = a;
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

/****************************************************************************
 * The dither
 *
 * The Wii changes the picture twice after it is drawn. On an interlaced TV
 * the flicker filter gives each row a quarter of the row above it, half of
 * itself, and a quarter of the row below it, and rounds down. Then every
 * colour becomes a brightness and two colour signals, which have fewer
 * steps than red, green, and blue, and each two pixels share one colour.
 * A dither made for red, green, and blue survives neither change, and the
 * bands come back.
 *
 * So the dither is made for the picture the TV gets. Blue noise decides
 * where the brightness and each colour signal go one step up. Each pixel
 * then takes a colour that the Wii turns into exactly those steps, and each
 * row is set so that the flicker filter leaves the row above it as planned.
 * Under the filter a dot of the dither is two rows tall, since the filter
 * wipes out anything one row tall. That also puts one row of each dot in
 * each field, so the dither does not flicker.
 ***************************************************************************/
#define DITHER_SLOTS 2048 // a power of two
#define DITHER_MAX_FITS 12
#define DITHER_UNIT 2048 // a cell's colour is kept in 1/2048 of a level

// A dot of the colour dither is this many pixels wide and rows tall. A
// composite cable carries colour too coarsely for a finer dot: it blurs the
// dither away, and the TV then rounds the smooth colour into bars. A larger
// dot shows as blotches.
#define DITHER_COLOUR_WIDTH 4
#define DITHER_COLOUR_ROWS 2

// The colours that the Wii turns into one brightness and colour signal
struct DitherFits {
    u32 key;
    u8 count;
    u8 rgb[DITHER_MAX_FITS][3];
};

struct DitherWork {
    int target[4][THEME_BG_WIDTH * 3]; // rows of the picture wanted, 8.8
    int targetY[4];
    int sum[THEME_BG_WIDTH * 3]; // each cell's colour after the copy
    int wantY[THEME_BG_WIDTH], partU[THEME_BG_WIDTH], partV[THEME_BG_WIDTH];
    int wantU[THEME_BG_WIDTH / 2], wantV[THEME_BG_WIDTH / 2];
    int needU[THEME_BG_WIDTH], needV[THEME_BG_WIDTH]; // what each pixel must be for its pair's colour
    int error[2][(THEME_BG_WIDTH + 2) * 3];
    u8 sharp[THEME_BG_WIDTH];
    u8 after[2][THEME_BG_WIDTH * 3]; // each row as the copy should leave it
    u8 afterAbove[THEME_BG_WIDTH * 3];
    u8 sent[2][THEME_BG_WIDTH * 3]; // the two rows stored last
    DitherFits fits[DITHER_SLOTS];
    DitherFits spare;
    int used;
};

// What the Wii's copy makes of a colour, as measured on a Wii
static inline int CopyRound(int t)
{
    return (t >> 8) + ((t >> 7) & 1);
}

static inline int CopyY(int r, int g, int b)
{
    return CopyRound(66 * r + 129 * g + 25 * b);
}

static inline int CopyU(int r, int g, int b)
{
    return CopyRound(-38 * r - 74 * g + 112 * b);
}

static inline int CopyV(int r, int g, int b)
{
    return CopyRound(112 * r - 94 * g - 18 * b);
}

static const DitherFits *FindFits(DitherWork *work, int y, int u, int v)
{
    const u32 key = 0x1000000u | ((u32)(y & 255) << 16) | ((u32)(u & 255) << 8) | (u32)(v & 255);
    u32 slot = (key * 2654435761u) >> 21;
    DitherFits *fits = NULL;
    for (int tries = 0; tries < 16; tries++, slot = (slot + 1) & (DITHER_SLOTS - 1)) {
        if (work->fits[slot].key == key)
            return &work->fits[slot];
        if (work->fits[slot].key == 0) {
            if (work->used < DITHER_SLOTS * 3 / 4) {
                fits = &work->fits[slot];
                work->used++;
            }
            break;
        }
    }
    if (!fits)
        fits = &work->spare; // the table is full: worked out again each time
    fits->key = key;
    fits->count = 0;

    // They lie within two levels of the colour a TV would make of it
    const int r0 = (298 * y + 409 * v + 128) >> 8;
    const int g0 = (298 * y - 100 * u - 210 * v + 128) >> 8;
    const int b0 = (298 * y + 519 * u + 128) >> 8;
    for (int r = r0 - 2; r <= r0 + 2; r++) {
        for (int g = g0 - 2; g <= g0 + 2; g++) {
            for (int b = b0 - 2; b <= b0 + 2; b++) {
                if ((r | g | b) < 0 || r > 255 || g > 255 || b > 255 || fits->count == DITHER_MAX_FITS)
                    continue;
                if (CopyY(r, g, b) != y || CopyU(r, g, b) != u || CopyV(r, g, b) != v)
                    continue;
                fits->rgb[fits->count][0] = r;
                fits->rgb[fits->count][1] = g;
                fits->rgb[fits->count][2] = b;
                fits->count++;
            }
        }
    }
    return fits;
}

// The picture wanted, before any rounding
struct ThemeTarget {
    const ThemeArt *art;
    const u8 *sparkles; // the grey art, as I8 tiles
    int artWidth, height, middle;
    short artCol[THEME_BG_WIDTH], artFrac[THEME_BG_WIDTH];
    short fieldCol[THEME_BG_WIDTH], fieldWeight[THEME_BG_WIDTH];
    short gainCol[THEME_BG_WIDTH], gainWeight[THEME_BG_WIDTH][4];
};

// One row of it, as red, green, and blue in 8.8, already at THEME_BG_ALPHA
static void TargetRow(const ThemeTarget *target, int y, int *rgb)
{
    int fieldRow[THEME_FIELD_W], gainRow[THEME_GAIN_W][3];
    int yi, yw;
    GridPos(y, target->height, THEME_FIELD_H, yi, yw);
    for (int i = 0; i < THEME_FIELD_W; i++) {
        const int f = (theme_field[yi][i] * (256 - yw) + theme_field[yi + 1][i] * yw) >> 8;
        fieldRow[i] = target->middle + (f - target->middle) * THEME_BG_RANGE / 100;
    }
    short rowWeight[4];
    GridPos(y, target->height, THEME_GAIN_H, yi, yw);
    CurveWeights(yw, rowWeight);
    for (int i = 0; i < THEME_GAIN_W; i++) {
        for (int c = 0; c < 3; c++) {
            int sum = 0;
            for (int k = 0; k < 4; k++)
                sum += target->art->gain[CurvePoint(yi, k, THEME_GAIN_H)][i][c] * rowWeight[k];
            gainRow[i][c] = sum >> 4; // 8.12
        }
    }

    for (int x = 0; x < THEME_BG_WIDTH; x++) {
        const int fc = target->fieldCol[x], fw = target->fieldWeight[x];
        int v = (fieldRow[fc] * (256 - fw) + fieldRow[fc + 1] * fw) >> 8;
        const int a = target->artCol[x], f = target->artFrac[x];
        const int sparkle = target->sparkles[TileI8(a, y, target->artWidth)] * (256 - f) +
            target->sparkles[TileI8(a + 1, y, target->artWidth)] * f;
        v += sparkle / THEME_SPARKLE_SCALE;
        const int gc = target->gainCol[x];
        const short *gw = target->gainWeight[x];
        for (int c = 0; c < 3; c++) {
            int gain = 0;
            for (int k = 0; k < 4; k++)
                gain += gainRow[CurvePoint(gc, k, THEME_GAIN_W)][c] * gw[k];
            gain = gain < 0 ? 0 : gain >> 8;
            int o = ((u32)v * (u32)gain) >> 12; // a strong gain on a sparkle passes 31 bits
            if (o > 65535)
                o = 65535;
            rgb[x * 3 + c] = o * THEME_BG_ALPHA / 255;
        }
    }
}

static int *CachedRow(DitherWork *work, const ThemeTarget *target, int y)
{
    y = y < 0 ? 0 : (y > target->height - 1 ? target->height - 1 : y);
    const int slot = y & 3;
    if (work->targetY[slot] != y) {
        TargetRow(target, y, work->target[slot]);
        work->targetY[slot] = y;
    }
    return work->target[slot];
}

// Each layer holds its colour already at THEME_BG_ALPHA, so drawing it
// rounds nothing.
void ThemeBackground::Render(int theme)
{
    if (theme < 0 || theme >= THEMES)
        return;

    // The grey art, which also holds the sparkles, is only needed here
    GuiImageData::DecodedImage decoded = GuiImageData::decodeToRgba(art);
    if (!decoded.valid())
        return;
    const int aw = decoded.width, ah = decoded.height;
    u8 *src = (u8 *)gui_malloc(aw * ah);
    if (!src)
        return;
    for (int i = 0; i < aw * ah; i++)
        src[i] = decoded.rgba.get()[i * 4]; // grey, so any channel
    decoded = GuiImageData::DecodedImage();
    const int w = THEME_BG_WIDTH, h = ah;
    DitherWork *work = (DitherWork *)gui_malloc(sizeof(DitherWork));
    ThemeTarget *target = (ThemeTarget *)gui_malloc(sizeof(ThemeTarget));
    if (!image && work && target && aw >= w && aw <= THEME_MAX_WIDTH) {
        image = (u8 *)gui_memalign(32, w * h * 3);
        width = w;
        height = h;
    }
    if (!image || !work || !target || height != h || aw < w || aw > THEME_MAX_WIDTH) {
        gui_free(src);
        if (work)
            gui_free(work);
        if (target)
            gui_free(target);
        return;
    }

    // Where each column of the picture takes the art from
    const int span = platform->getVideo()->getScreenWidth() > w ? aw : w; // art columns across the screen
    for (int x = 0; x < w; x++) {
        int pos = ((2 * x + 1) * span * 128) / w - 128; // the centre of the pixel on the art, 8.8
        if (pos < 0)
            pos = 0;
        int a = pos >> 8, f = pos & 255;
        if (a > aw - 2) {
            a = aw - 2;
            f = 256;
        }
        target->artCol[x] = a;
        target->artFrac[x] = f;
        int i, wt;
        GridPos(a, aw, THEME_FIELD_W, i, wt);
        target->fieldCol[x] = i;
        target->fieldWeight[x] = wt;
        GridPos(a, aw, THEME_GAIN_W, i, wt);
        target->gainCol[x] = i;
        CurveWeights(wt, target->gainWeight[x]);
    }
    int middle = 0;
    for (int j = 0; j < THEME_FIELD_H; j++)
        for (int i = 0; i < THEME_FIELD_W; i++)
            middle += theme_field[j][i];
    target->middle = middle / (THEME_FIELD_H * THEME_FIELD_W);
    target->art = &theme_art[theme];
    target->sparkles = src;
    target->artWidth = aw;
    target->height = h;

    const bool flicker = platform->getVideo()->hasFlickerFilter();
    const int light = platform->getVideo()->getCopyLight(); // of 64: the Night Filter dims the copy
    const int rows = flicker ? 2 : 1;  // rows in a dither cell
    const int layer = w * h;
    memset(work->fits, 0, sizeof(work->fits));
    memset(work->error, 0, sizeof(work->error));
    work->used = 0;
    for (int i = 0; i < 4; i++)
        work->targetY[i] = -1;

    for (int y0 = 0; y0 < h; y0 += rows) {
        const int cell = y0 / rows;
        int *t[4]; // the rows above, of, and below the cell
        for (int i = 0; i < rows + 2; i++)
            t[i] = CachedRow(work, target, y0 - 1 + i);

        // The cell's colour as the copy will leave it. Where a sparkle makes
        // the picture sharp, no dither is needed.
        memset(work->sum, 0, w * 3 * sizeof(int));
        memset(work->sharp, 0, w);
        for (int r = 0; r < rows; r++) {
            const int *above = t[r], *row = t[r + 1], *below = t[r + 2];
            for (int i = 0; i < w * 3; i++) {
                const int bend = 2 * row[i] - above[i] - below[i];
                if (bend > 512 || bend < -512)
                    work->sharp[i / 3] = 1;
                const int copied = ((flicker ? above[i] + 2 * row[i] + below[i] : 4 * row[i]) * light) >> 6;
                work->sum[i] += copied * (2 / rows);
                work->after[r][i] = (copied + 512) >> 10;
            }
        }

        // Brightness goes one step up where the noise says so
        const u8 *noise = theme_noise[cell & (THEME_NOISE - 1)];
        for (int x = 0; x < w; x++) {
            const int *s = &work->sum[x * 3];
            work->wantY[x] = (66 * s[0] + 129 * s[1] + 25 * s[2] + noise[x & (THEME_NOISE - 1)] * DITHER_UNIT + DITHER_UNIT / 2) >> 19;
            work->partU[x] = -38 * s[0] - 74 * s[1] + 112 * s[2];
            work->partV[x] = 112 * s[0] - 94 * s[1] - 18 * s[2];
        }

        // The Wii keeps one colour for each two pixels: half from the left
        // pixel and a quarter from each pixel beside it, rounded down
        const int colourRow = y0 / DITHER_COLOUR_ROWS;
        const u8 *noiseU = theme_noise[(colourRow + 11) & (THEME_NOISE - 1)];
        const u8 *noiseV = theme_noise[(colourRow + 37) & (THEME_NOISE - 1)];
        for (int x = 0; x < w; x += 2) {
            const int left = x ? x - 1 : 0, dot = x / DITHER_COLOUR_WIDTH;
            work->wantU[x / 2] = (work->partU[left] + 2 * work->partU[x] + work->partU[x + 1] +
                noiseU[(dot + 23) & (THEME_NOISE - 1)] * DITHER_UNIT * 4 + DITHER_UNIT * 2) >> 21;
            work->wantV[x / 2] = (work->partV[left] + 2 * work->partV[x] + work->partV[x + 1] +
                noiseV[(dot + 41) & (THEME_NOISE - 1)] * DITHER_UNIT * 4 + DITHER_UNIT * 2) >> 21;
        }

        // The left pixel of a pair takes the pair's colour. The right pixel
        // counts toward its own pair and the next, so it takes the higher of
        // the two, kept within what its own pair allows.
        int beforeU = work->wantU[0], beforeV = work->wantV[0];
        for (int pair = 0; pair < w / 2; pair++) {
            const int beside = pair + 1 < w / 2 ? pair + 1 : pair;
            int u = work->wantU[beside] > work->wantU[pair] ? work->wantU[beside] : work->wantU[pair];
            int v = work->wantV[beside] > work->wantV[pair] ? work->wantV[beside] : work->wantV[pair];
            const int lowU = 2 * work->wantU[pair] - beforeU, lowV = 2 * work->wantV[pair] - beforeV;
            u = u < lowU ? lowU : (u > lowU + 3 ? lowU + 3 : u);
            v = v < lowV ? lowV : (v > lowV + 3 ? lowV + 3 : v);
            work->needU[pair * 2] = work->wantU[pair];
            work->needV[pair * 2] = work->wantV[pair];
            work->needU[pair * 2 + 1] = beforeU = u;
            work->needV[pair * 2 + 1] = beforeV = v;
        }

        // Each cell takes, of the colours the Wii turns into the brightness
        // and colour signal wanted, the one nearest the colour wanted. What
        // that misses goes to the cells not set yet, so the picture also
        // holds as plain red, green, and blue.
        int *cur = work->error[cell & 1] + 3, *next = work->error[(cell + 1) & 1] + 3;
        memset(next - 3, 0, (w + 2) * 3 * sizeof(int));
        const int dir = (cell & 1) ? -1 : 1;
        for (int k = 0; k < w; k++) {
            const int x = dir > 0 ? k : w - 1 - k;
            if (work->sharp[x])
                continue;
            const DitherFits *fits = FindFits(work, work->wantY[x], work->needU[x], work->needV[x]);
            if (fits->count == 0) {
                work->sharp[x] = 1;
                continue;
            }
            int want[3], best = 0, bestMiss = 0x7fffffff;
            for (int c = 0; c < 3; c++)
                want[c] = work->sum[x * 3 + c] + cur[x * 3 + c];
            for (int i = 0; i < fits->count; i++) {
                int miss = 0;
                for (int c = 0; c < 3; c++) {
                    const int d = (fits->rgb[i][c] * DITHER_UNIT - want[c]) >> 4;
                    miss += d * d;
                }
                if (miss < bestMiss) {
                    bestMiss = miss;
                    best = i;
                }
            }
            for (int c = 0; c < 3; c++) {
                const int value = fits->rgb[best][c];
                for (int r = 0; r < rows; r++)
                    work->after[r][x * 3 + c] = value;
                int e = want[c] - value * DITHER_UNIT;
                e = e > 4 * DITHER_UNIT ? 4 * DITHER_UNIT : (e < -4 * DITHER_UNIT ? -4 * DITHER_UNIT : e);
                cur[(x + dir) * 3 + c] += e * 7 / 16;
                next[(x - dir) * 3 + c] += e * 3 / 16;
                next[x * 3 + c] += e * 5 / 16;
                next[(x + dir) * 3 + c] += e / 16;
            }
        }

        // Each row is set so that the copy leaves the row above it as wanted
        for (int r = 0; r < rows; r++) {
            const int y = y0 + r;
            const int *row = t[r + 1];
            u8 *sent = work->sent[y & 1];
            const u8 *one = work->sent[(y + 1) & 1], *two = y >= 2 ? sent : one;
            for (int i = 0; i < w * 3; i++) {
                int value = work->after[r][i];
                if (work->sharp[i / 3])
                    value = (row[i] + 128) >> 8;
                else if (flicker && y > 0) {
                    const int low = 4 * work->afterAbove[i] - two[i] - 2 * one[i];
                    const int fit = value < low ? low : (value > low + 3 ? low + 3 : value);
                    if (fit >= 0 && fit <= 255 && fit - value <= 3 && value - fit <= 3)
                        value = fit;
                }
                else if (light < 64)
                    value = (value * 64 + light - 1) / light;
                if (value > 255)
                    value = 255;
                work->afterAbove[i] = work->after[r][i];
                sent[i] = value;
                image[(i % 3) * layer + TileI8(i / 3, y, w)] = value;
            }
        }
    }
    gui_free(target);
    gui_free(work);
    gui_free(src);
    DCFlushRange(image, layer * 3);
}

void ThemeBackground::draw()
{
    const int alpha = getAlpha();
    if (!image || !isVisible() || alpha == 0)
        return;

    // Across the whole screen, which a wide screen draws in the same 640
    // pixels as a 4:3 one
    const f32 scaleX = (f32)platform->getVideo()->getScreenWidth() / width;
    const int layer = width * height;
    platform->getVideo()->getImageRenderer()->drawLayers(
        getLeft() + (platform->getVideo()->getScreenWidth() - width) * 0.5f, getTop(), width, height,
        image, image + layer, image + layer * 2, scaleX, 1, alpha, THEME_BG_ALPHA);
    updateEffects();
}

static int colors = 0;

void ThemeSetColors(int theme)
{
    colors = theme >= 0 && theme < THEMES ? theme : 0;
}

static PixelColor Rgb(const u8 c[3])
{
    return (PixelColor){c[0], c[1], c[2], 255};
}

ThemeStrip::ThemeStrip(Kind k, int w) : kind(k)
{
    width = k == ARROW ? 16 : w;
    height = k == ARROW ? 20 : (k == DIVIDER ? 4 : 72);
}

// Shapes with their top left corner at 0,0
void ThemeStrip::build(GuiMesh &mesh) const
{
    const ThemeArt &art = theme_art[colors];
    const float w = width;

    if (kind == ARROW) {
        mesh.addPolygon({{2, 2}, {5, 0}, {14, 10}, {5, 20}, {2, 18}, {10, 10}},
            GuiFill::solid(Rgb(art.arrow)));
    }
    else if (kind == DIVIDER) {
        for (int row = 0; row < 4; row++)
            for (int i = 0; i < 4; i++)
                mesh.addRect(GuiRect(w * i / 4, row, w / 4, 1),
                    GuiFill::linear(Rgb(art.divider[row][i]), Rgb(art.divider[row][i + 1]), 0), false);
    }
    else {
        const u8 (*c)[3] = kind == BUTTON_OVER ? art.buttonOver : art.button;
        mesh.addRect(GuiRect(0, 0, w, 1), GuiFill::solid(Rgb(c[0])), false);
        mesh.addRect(GuiRect(0, 1, w, 35), GuiFill::linear(Rgb(c[1]), Rgb(c[2]), 90), false);
        mesh.addRect(GuiRect(0, 36, w, 36), GuiFill::linear(Rgb(c[2]), Rgb(c[3]), 90), false);
    }
}

void ThemeStrip::draw()
{
    const int alpha = getAlpha();
    if (!isVisible() || alpha == 0)
        return;

    VideoDriver *video = platform->getVideo();
    const float scale = video->getUIScale();
    GuiMesh mesh(scale > 0 ? 1.0f / scale : 1.0f);
    build(mesh);

    const float x = getLeft(), y = getTop();
    scratch = mesh.vertices();
    for (size_t i = 0; i < scratch.size(); i++) {
        scratch[i].x += x;
        scratch[i].y += y;
        scratch[i].c.a = (scratch[i].c.a * alpha + 127) / 255;
    }
    video->getImageRenderer()->drawMesh(scratch.data(), scratch.size());
    updateEffects();
}

// libgui's own colours and metrics, for what it draws itself (tooltips)
void GuiThemeInit(GuiTheme &t)
{
    t.background = t.surface = t.surfaceRaised = (PixelColor){24, 24, 28, 230};
    t.outline = t.outlineStrong = (PixelColor){90, 90, 100, 255};
    t.accent = t.accentLight = t.accentDark = t.mark = t.highlight = (PixelColor){120, 160, 220, 255};
    t.text = t.textMuted = t.textOnAccent = (PixelColor){255, 255, 255, 255};
    t.textInverse = (PixelColor){24, 24, 28, 255}; // on a tooltip
    t.shadow = (PixelColor){0, 0, 0, 150};
    t.radius = 12;
    t.strokeWidth = 2;
    t.padding = 12;
    t.spacing = 8;
    t.shadowBlur = 14;
}
