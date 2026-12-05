#!/usr/bin/env python3
# Feasibility of the proposals of share/doc/string/PLAN.md : signed-distance-field (SDF) atlas of
# DejaVu Sans for an extended character set (size of the atlas), rendering of a string at several
# sizes from that atlas as the fragment shader would (bilinear look-up + smoothstep), against the
# current bitmap atlas; proportional layout with advances and kerning (Pillow / FreeType).
# usage : sdf_demo.py OUTDIR

import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from fontTools.ttLib import TTFont

OUT = sys.argv[1]
TTF = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
TTFM = '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf'

# Character set S2 of PLAN.md (5.1) : ASCII, Latin-1, Latin Extended-A, Romanian comma below,
# Greek, Cyrillic (+ Ukrainian Ghe with upturn), superscripts and subscripts, symbols of meteorology
R = lambda a, b: list (range (a, b + 1))
cps = R (0x20, 0x7e) + R (0xa0, 0xff) + R (0x100, 0x17f) + R (0x218, 0x21b) \
    + R (0x384, 0x3ce) + R (0x400, 0x45f) + [0x490, 0x491] \
    + [0x2070, 0x2071] + R (0x2074, 0x207f) + R (0x2080, 0x208e) \
    + [0x2030, 0x2032, 0x2033, 0x2190, 0x2191, 0x2192, 0x2193, 0x2196, 0x2197, 0x2198, 0x2199,
       0x2212, 0x2248, 0x2260, 0x2264, 0x2265, 0x221e, 0x2103, 0x2022, 0x2026]
cps = sorted (set (cps))

EM = 48            # Atlas em size (pixels)
SPREAD = 6         # Distance range encoded around the outline (pixels)
HI = 8             # Supersampling for the distance computation

font_hi = ImageFont.truetype (TTF, EM * HI)
cmap = TTFont (TTF).getBestCmap ()                            # code points defined by the font

def sdf_glyph (ch):
    # Glyph mask at HI x resolution, distance to the outline, down-sampled; value 0.5 on the outline.
    # Box relative to the pen position on the baseline (anchor 'ls') : bearing and offset, as in the
    # metrics table of the proposal
    l, t, r, b = font_hi.getbbox (ch, anchor = 'ls')
    pad = SPREAD * HI
    w, h = max (1, r - l) + 2 * pad, max (1, b - t) + 2 * pad
    im = Image.new ('L', (w, h), 0)
    ImageDraw.Draw (im).text ((pad - l, pad - t), ch, font = font_hi, fill = 255, anchor = 'ls')
    m = np.asarray (im) > 127
    if not m.any ():
        return np.zeros ((max (1, h // HI), max (1, w // HI)), np.uint8)
    d = ndimage.distance_transform_edt (~m) - ndimage.distance_transform_edt (m)
    d = d[HI // 2::HI, HI // 2::HI] / HI                       # pixels at atlas resolution
    return np.clip (0.5 - d / (2 * SPREAD), 0, 1) * 255

glyphs, metrics = {}, {}
for cp in cps:
    if (cp not in cmap) or ((font_hi.getmask (chr (cp)).getbbox () is None) and (cp != 0x20)):
        continue                                              # not in the font, or blank
    l, t, r, b = font_hi.getbbox (chr (cp), anchor = 'ls')
    glyphs[cp] = sdf_glyph (chr (cp)).astype (np.uint8)
    # Metrics in atlas pixels : left bearing and top of the SDF box (spread included), advance
    metrics[cp] = ((l / HI) - SPREAD, (t / HI) - SPREAD, font_hi.getlength (chr (cp)) / HI)

# Shelf packing into a square atlas
area = sum (g.shape[0] * g.shape[1] for g in glyphs.values ())
side = 64
while True:
    x = y = row = 0
    ok = True
    for cp, g in sorted (glyphs.items (), key = lambda kv: -kv[1].shape[0]):
        h, w = g.shape
        if x + w > side:
            x, y, row = 0, y + row, 0
        if y + h > side:
            ok = False
            break
        x, row = x + w, max (row, h)
    if ok:
        break
    side += 64
print (f'{len (glyphs)} glyphs with ink, {len (cps)} requested (the others are blank or not in Unicode : no-break space, soft hyphen, 3 Greek), em {EM} px, spread {SPREAD} px : '
       f'atlas {side} x {side} (R8, {side * side / 1e6:.2f} MB), fill {area / side ** 2:.0%}')

# Rendering of a word from its SDF glyph, at several sizes, as the shader would
def render_sdf (g, scale):
    h, w = g.shape
    H, W = max (1, int (h * scale)), max (1, int (w * scale))
    yy, xx = np.mgrid[0:H, 0:W]
    v = ndimage.map_coordinates (g.astype (float) / 255, [(yy + 0.5) / scale - 0.5, (xx + 0.5) / scale - 0.5], order = 1, mode = 'nearest')
    width = 0.5 / (SPREAD * scale) * 1.4                       # fwidth-like : about one screen pixel
    a = np.clip ((v - 0.5 + width) / (2 * width), 0, 1)
    return (255 * (1 - a)).astype (np.uint8)

def word_sdf (text, px):
    # Pen moves by the advance; each glyph box placed by its bearing and its offset to the baseline
    scale = px / EM
    base = int ((EM + SPREAD) * scale) + 2
    out = np.full ((int ((1.6 * EM + 2 * SPREAD) * scale) + 4, int (sum (metrics[ord (c)][2] for c in text) * scale + 2 * SPREAD * scale) + 4), 255, np.uint8)
    pen = SPREAD * scale
    for c in text:
        p = render_sdf (glyphs[ord (c)], scale)
        bx, by, adv = metrics[ord (c)]
        x0, y0 = int (round (pen + bx * scale)), int (round (base + by * scale))
        h, w = p.shape
        h, w = min (h, out.shape[0] - y0), min (w, out.shape[1] - x0)
        out[y0:y0 + h, x0:x0 + w] = np.minimum (out[y0:y0 + h, x0:x0 + w], p[:h, :w])
        pen += adv * scale
    return out

# Current bitmap atlas (fonts/08.bmp), bilinear, no mipmaps : the same word drawn at the same sizes
atlas = np.asarray (Image.open ('share/glgrib/fonts/08.bmp').convert ('RGB'))
red = (atlas[:,:,0] == 255) & (atlas[:,:,1] == 0) & (atlas[:,:,2] == 0)
gray = atlas[:,:,0].astype (float); gray[red] = 255
ioff = [i + 1 for i in range (atlas.shape[1]) if red[1, i]]
joff = [j + 1 for j in range (atlas.shape[0]) if red[j, 1]]

def word_bitmap (text, px):
    parts = []
    for c in text:
        k = ord (c) - 32 if 32 < ord (c) < 127 else 95
        ix, iy = k % 16, k // 16
        cell = gray[joff[iy]:joff[iy+1]-1, ioff[ix]:ioff[ix+1]-1]
        s = px / cell.shape[0] * 1.35                          # cell height ~ 1.35 em
        H, W = max (1, int (cell.shape[0] * s)), max (1, int (cell.shape[1] * s))
        yy, xx = np.mgrid[0:H, 0:W]
        parts.append (ndimage.map_coordinates (cell, [(yy + 0.5) / s - 0.5, (xx + 0.5) / s - 0.5], order = 1, mode = 'nearest'))
    h = max (p.shape[0] for p in parts)
    out = np.full ((h, sum (p.shape[1] for p in parts)), 255.0)
    x = 0
    for p in parts:
        out[h - p.shape[0]:, x:x + p.shape[1]] = p
        x += p.shape[1]
    return out.astype (np.uint8)

rows = []
for px in (10, 16, 28, 64):
    a = word_bitmap ('Hamburg', px)
    b = word_sdf ('Hamburg', px)
    H = max (a.shape[0], b.shape[0]) + 6
    row = np.full ((H, 700), 255, np.uint8)
    row[H - 3 - a.shape[0]:H - 3, 10:10 + min (a.shape[1], 330)] = a[:, :330]
    row[H - 3 - b.shape[0]:H - 3, 360:360 + min (b.shape[1], 330)] = b[:, :330]
    rows.append (row)
img = Image.fromarray (np.vstack (rows))
img = img.resize ((img.width * 2, img.height * 2), Image.NEAREST)
img.save (f'{OUT}/sdf.png')

# Fixed width (current layout, DejaVu Sans Mono) against proportional layout with kerning (DejaVu Sans)
text = 'Météo-France  25°C  Łódź  Δp=−3 hPa  AVATAR Wy'
im = Image.new ('L', (1100, 110), 255)
d = ImageDraw.Draw (im)
d.text ((10, 8), text, font = ImageFont.truetype (TTFM, 34), fill = 0)
d.text ((10, 58), text, font = ImageFont.truetype (TTF, 34, layout_engine = ImageFont.Layout.RAQM)
        if ImageFont.core.HAVE_RAQM else ImageFont.truetype (TTF, 34), fill = 0)
im.save (f'{OUT}/proportional.png')
w_mono = ImageFont.truetype (TTFM, 34).getlength (text)
w_prop = ImageFont.truetype (TTF, 34).getlength (text)
print (f'width of the sample : fixed {w_mono:.0f} px, proportional {w_prop:.0f} px ({w_prop / w_mono:.0%})')
