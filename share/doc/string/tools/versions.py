#!/usr/bin/env python3
# Pictures of the differences between master, phase A (text-fixes) and phase B (text-glyphs).
# usage : versions.py DIR OUTDIR, where DIR holds M/, A/, B/ rendered by versions.sh
# For each scene, one row : master | A | B | master -> A | A -> B; the difference maps show
# |difference| x 8 in red over the dimmed image, with the number of pixels that differ.

import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

DIR, OUT = sys.argv[1], sys.argv[2]
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 16)
FONTB = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 17)

# Scene : crop (x, y, w, h), magnification, description
SCENES = [
  ('overlap',  (10, 60, 220, 70),   3, 'Two overlapping white strings (2D)'),
  ('cities',   (180, 270, 300, 200), 2, 'Overlapping city labels (3D, globe)'),
  ('title',    (0, 0, 500, 60),     2, 'Title (top-left corner of the window)'),
  ('pole',     (150, 100, 300, 200), 2, 'Longitude labels put at latitude 90'),
  ('hilo',     (70, 50),            8, 'Small high/low label, plane projection'),
  ('colorbar', None,                2, 'Colour bar labels'),
]

def load (v, s):
    return np.asarray (Image.open (f'{DIR}/{v}/{s}.png').convert ('RGB'))

def diffmap (a, b):
    d = np.abs (a.astype (int) - b.astype (int)).max (axis = 2)
    base = (0.35 * b.mean (axis = 2)).astype (np.uint8)
    img = np.stack ([base, base, base], axis = 2)
    m = d > 0
    img[m, 0] = np.clip (80 + 8 * d[m], 0, 255)
    img[m, 1] = base[m] // 2
    img[m, 2] = base[m] // 2
    return img, int (m.sum ()), int (d.max ())

def mag (a, k):
    return np.asarray (Image.fromarray (a).resize ((a.shape[1] * k, a.shape[0] * k), Image.NEAREST))

rows = []
summary = []
for s, crop, k, desc in SCENES:
    M, A, B = load ('M', s), load ('A', s), load ('B', s)
    dMA, nMA, xMA = diffmap (M, A)
    dAB, nAB, xAB = diffmap (A, B)
    summary.append ((s, nMA, xMA, nAB, xAB))
    if (crop is not None) and (len (crop) == 2):
        # Window of the given size centred on a group of differences master -> A : the
        # group on the darkest background (best contrast for white labels)
        d = np.abs (M.astype (int) - A.astype (int)).max (axis = 2)
        ys, xs = np.nonzero (d)
        best = None
        left = np.ones (len (xs), bool)
        while left.any ():
            i = np.nonzero (left)[0][0]
            near = left & (np.abs (xs - xs[i]) < crop[0] // 2) & (np.abs (ys - ys[i]) < crop[1] // 2)
            left &= ~ near
            cx, cy = int (xs[near].mean ()), int (ys[near].mean ())
            x0, y0 = max (0, cx - crop[0] // 2), max (0, cy - crop[1] // 2)
            dark = B[y0:y0 + crop[1], x0:x0 + crop[0]].mean ()
            if (best is None) or (dark < best[0]):
                best = (dark, x0, y0)
        crop = (best[1], best[2], crop[0], crop[1])
    if crop is None:
        # Crop around the differences master -> A
        d = np.abs (M.astype (int) - A.astype (int)).max (axis = 2)
        ys, xs = np.nonzero (d)
        x0, y0 = max (0, xs.min () - 10), max (0, ys.min () - 10)
        crop = (x0, y0, min (xs.max () + 10, M.shape[1]) - x0, min (ys.max () + 10, M.shape[0]) - y0)
        # Keep it reasonable
        crop = (crop[0], crop[1], min (crop[2], 300), min (crop[3], 200))
    x, y, w, h = crop
    tiles = [mag (t[y:y + h, x:x + w], k) for t in (M, A, B, dMA, dAB)]
    # Same tile width for all scenes
    TW = 440
    tiles = [np.asarray (Image.fromarray (t).resize ((TW, max (1, t.shape[0] * TW // t.shape[1])), Image.NEAREST)) for t in tiles]
    captions = ['master', 'A (text-fixes)', 'B (text-glyphs)',
                f'master → A : {nMA} px' + (f', max {xMA}' if nMA else ''),
                f'A → B : {nAB} px' + (f', max {xAB}' if nAB else '')]
    th, tw = tiles[0].shape[:2]
    pad, head, cap = 8, 28, 24
    row = Image.new ('RGB', (5 * tw + 6 * pad, head + th + cap + pad), 'white')
    dr = ImageDraw.Draw (row)
    dr.text ((pad, 4), desc + f'  (magnified; whole image : master → A {nMA} px, A → B {nAB} px)', font = FONTB, fill = 'black')
    for i, (t, c) in enumerate (zip (tiles, captions)):
        X = pad + i * (tw + pad)
        row.paste (Image.fromarray (t), (X, head))
        dr.text ((X, head + th + 3), c, font = FONT, fill = 'black')
    rows.append (row)
    row.save (f'{OUT}/versions_{s}.png')

W = max (r.width for r in rows)
H = sum (r.height for r in rows)
sheet = Image.new ('RGB', (W, H), 'white')
yy = 0
for r in rows:
    sheet.paste (r, (0, yy))
    yy += r.height
sheet.save (f'{OUT}/versions.png')

print ('scene      master->A (px, max)   A->B (px, max)')
for s, a, b, c, d in summary:
    print (f'{s:10s} {a:8d} {b:4d}           {c:6d} {d:4d}')
