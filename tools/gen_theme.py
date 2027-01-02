#!/usr/bin/env python3
"""Rewrites the colour tables in source/theme_art.h from the official theme art.

Run from the repository root. The art is read from the last upstream commit
before the WiiMC-Delta merge. Needs numpy and Pillow.
"""
import io, re, subprocess
import numpy as np
from PIL import Image

REV = 'fae733f'
THEMES = [('purple', ''), ('blue', '_blue'), ('green', '_green'), ('red', '_red'),
          ('gray', '_grey'), ('orange', '_orange')]
GW, GH, FW, FH = 12, 8, 48, 30
RANGE, SPARKLE_SCALE, ALPHA = 50, 3, 200  # as in theme.cpp

def art(name):
    blob = subprocess.check_output(['git', 'show', '%s:source/images/%s' % (REV, name)])
    return np.asarray(Image.open(io.BytesIO(blob)).convert('RGBA'), dtype=float)

def grid(size, n):  # theme.cpp GridPos
    p = np.clip(((2 * np.arange(size) + 1) * n * 128) // size - 128, 0, None)
    i, w = p >> 8, (p & 255) / 256.0
    over = i >= n - 1
    return np.where(over, n - 2, i), np.where(over, 1.0, w)

def linear(size, n):
    i, w = grid(size, n)
    m = np.zeros((size, n))
    m[np.arange(size), i] += 1 - w
    m[np.arange(size), i + 1] += w
    return m

def curve(size, n):  # Catmull-Rom, edges clamped
    i, t = grid(size, n)
    weights = [(-t**3 + 2*t**2 - t) / 2, (3*t**3 - 5*t**2 + 2) / 2, None, (t**3 - t**2) / 2]
    weights[2] = 1 - weights[0] - weights[1] - weights[3]
    m = np.zeros((size, n))
    for k in range(4):
        np.add.at(m, (np.arange(size), np.clip(i - 1 + k, 0, n - 1)), weights[k])
    return m

header = open('source/theme_art.h').read()
block = header[header.index('theme_field['):]
block = block[block.index('=') + 1:block.index('};')]
field = np.array(re.findall(r'\d+', block), dtype=float).reshape(FH, FW)

sparkle = np.asarray(Image.open('data/images/bg_sparkle.png').convert('RGBA'), dtype=float)[:, :, 0]
H, W = sparkle.shape
middle = int(field.sum()) // (FW * FH)
glow = middle + (field - middle) * RANGE / 100
value = (linear(H, FH) @ glow @ linear(W, FW).T) / 256 + sparkle / SPARKLE_SCALE

ys, xs = np.arange(0, H, 2), np.arange(0, W, 2)
gy, gx = curve(H, GH)[ys], curve(W, GW)[xs]
design = np.einsum('yj,xi->yxji', gy, gx).reshape(len(ys) * len(xs), GH * GW)
design = design * (value[np.ix_(ys, xs)].reshape(-1, 1) * ALPHA / 255 / 256)

def triple(p):
    return '{%d,%d,%d}' % tuple(int(round(v)) for v in p[:3])

entries, errors = [], []
for name, suffix in THEMES:
    bg = art('bg%s.jpg' % suffix)[:, :, :3]
    gain = np.linalg.lstsq(design, bg[np.ix_(ys, xs)].reshape(-1, 3), rcond=None)[0]
    gain = np.clip(np.round(gain), 0, 65535)
    errors.append((name, np.abs(design @ gain - bg[np.ix_(ys, xs)].reshape(-1, 3)).mean()))
    gain = gain.reshape(GH, GW, 3)

    divider = art('nav_divider%s.png' % suffix)
    cols = [int(round(k * (divider.shape[1] - 1) / 4)) for k in range(5)]
    strip = ['{%s}' % ','.join(triple(divider[y, x]) for x in cols) for y in range(4)]
    buttons = []
    for which in ('button_bottom', 'button_bottom_over'):
        b = art('%s%s.png' % (which, suffix))
        mid = b.shape[1] // 2
        buttons.append('{%s}' % ','.join(triple(b[y, mid]) for y in (0, 1, 36, 71)))
    arrow = art('arrow_right_small%s.png' % suffix).reshape(-1, 4)
    arrow = arrow[arrow[:, 3].argmax()]

    rows = ''.join('       {%s},\n' % ','.join(triple(c) for c in row) for row in gain)
    entries.append('    { "%s",\n      {%s},\n      {%s},\n      %s,\n      %s, %s },\n' % (
        name, rows.strip().rstrip(','), ',\n       '.join(strip), triple(arrow), *buttons))

head = header[:header.index('struct ThemeArt')]
head = head.replace('#define THEME_RAMP 17\n', '')
struct = '''struct ThemeArt {
    const char *name;
    unsigned short gain[THEME_GAIN_H][THEME_GAIN_W][3]; // background colour, 8.8
    unsigned char divider[4][5][3];     // rows of the line under the icons
    unsigned char arrow[3];
    unsigned char button[4][3];         // bottom button: top edge, then top, middle, bottom
    unsigned char buttonOver[4][3];
};

// The first is the default
static const ThemeArt theme_art[] = {
'''
open('source/theme_art.h', 'w').write(head + struct + ''.join(entries) + '};\n')
for name, e in errors:
    print('%-7s mean error %.2f levels' % (name, e))
