#!/usr/bin/env python3
# Figures of share/doc/vertical/RESULTS.md from the images of compare.sh.
# usage : compare.py DIR OUTDIR
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

DIR, OUT = sys.argv[1], sys.argv[2]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1500

def load (v, n):
    return Image.open (f'{DIR}/{v}/{n}.png').convert ('RGB')

def sheet (name, tiles, ncol = 2):
    """tiles : (image, crop or None, caption)"""
    pad, cap = 10, 30
    tw = (ROW - (ncol + 1) * pad) // ncol
    imgs = []
    for im, crop, c in tiles:
        if crop is not None:
            x, y, w, h = crop
            im = im.crop ((x, y, x + w, y + h))
        k = tw / im.width
        im = im.resize ((tw, round (im.height * k)), Image.NEAREST if k > 1 else Image.LANCZOS)
        imgs.append ((im, c))
    nrow = (len (imgs) + ncol - 1) // ncol
    th = [max (im.height for im, c in imgs[r * ncol:(r + 1) * ncol]) for r in range (nrow)]
    out = Image.new ('RGB', (ROW, sum (pad + h + cap for h in th)), 'white')
    dr = ImageDraw.Draw (out)
    for i, (im, c) in enumerate (imgs):
        r = i // ncol
        X = pad + (i % ncol) * (tw + pad)
        Y = sum (pad + h + cap for h in th[:r])
        out.paste (im, (X, Y + pad))
        dr.text ((X, Y + pad + th[r] + 4), c, font = FONT, fill = 'black')
    out.save (f'{OUT}/{name}.png')

def diff (n, a = ('old', None), b = ('new', None)):
    """Difference map, number of pixels that differ, and differ by more than 30 levels."""
    A = np.asarray (load (a[0], a[1] or n)).astype (int)
    B = np.asarray (load (b[0], b[1] or n)).astype (int)
    d = np.abs (A - B).max (axis = 2)
    base = (0.35 * B.mean (axis = 2)).astype (np.uint8)
    img = np.stack ([base, base, base], axis = 2)
    img[d > 0] = [255, 150, 40]
    img[d > 30] = [255, 30, 30]
    return Image.fromarray (img), int ((d > 0).sum ()), int ((d > 30).sum ()), d.size

def time (v, n):
    try:
        t, m = open (f'{DIR}/{v}/{n}.time').read ().split ()[-2:]
        return float (t), int (m) / 1024
    except (OSError, ValueError):
        return None

rows = []
def row (n, label):
    img, nd, nf, size = diff (n)
    rows.append ((n, label, nd, nf, size))
    return img, nd, nf

# 1. Tests of the test suite
TESTS = [('glob025verticaltke', 'constant.on'), ('tempvertical1', 'constant.on'), ('tempvertical2', 'constant.on'),
         ('tempvertical3', 'constant.on'), ('tempvertical4', 'constant.on'), ('wirevertical', 'none (default)'),
         ('roughvertical', 'none (default)')]
for t, h in TESTS:
    img, nd, nf = row (t, f'test `{t}`, height option: {h}')
    sheet (f'test_{t}', [(load ('old', t), None, 'master'), (load ('new', t), None, 'branch'),
                         (img, None, f'differ: {nd} px; by more than 30 (red): {nf} px')], ncol = 3)

# 2. Scenes
img, nd, nf = row ('default', 'no height option, 12 levels')
sheet ('default', [(load ('old', 'default'), None, 'master: invented shape'),
                   (load ('new', 'default'), None, 'branch: uniform, top at 0.1 Earth radius')])
img, nd, nf = row ('uniform', 'uniform.on, dz 0.01')
img, nd, nf = row ('level', 'heights typed by hand (master) / level.on, exaggeration 50 (branch)')
sheet ('level', [(load ('old', 'level'), None, 'master: constant.levels typed by hand (standard atmosphere x 50)'),
                 (load ('new', 'level'), None, 'branch: level.on, exaggeration 50'),
                 (img, None, f'differ: {nd} px; by more than 30 (red): {nf} px'),
                 (load ('new', 'level_auto'), None, 'branch: level.on, automatic exaggeration')])
img, nd, nf = row ('geopotential', 'typed heights (master) / height.path geopotential, exaggeration 50 (branch)')
img, nd, nf = row ('geopotential300', 'same, 1000-500 hPa, exaggeration 300')
crop = (100, 250, 330, 450)
sheet ('geopotential', [(load ('old', 'geopotential300'), None, 'master: heights of the standard atmosphere x 300'),
                        (load ('new', 'geopotential300'), None, 'branch: geopotential x 300'),
                        (load ('old', 'geopotential300'), crop, 'master, crop'),
                        (load ('new', 'geopotential300'), crop, 'branch, crop: the levels follow the troughs and ridges')])
sheet ('ground', [(load ('new', 'geopotential300'), crop, 'branch: geopotential x 300'),
                  (load ('new', 'ground300'), crop, 'branch: ground.path = 925 hPa geopotential (stand-in)')])
img, nd, nf = row ('tke', 'TKE: typed heights (master) / level.on (branch)')
sheet ('tke', [(load ('old', 'tke'), None, 'master: constant.levels 0.002 0.05 0.1 ... 0.30'),
               (load ('new', 'tke'), None, 'branch: level.on (20 m ... 3000 m above ground), automatic exaggeration')])

# Shuffled levels
A = np.asarray (load ('new', 'level')).astype (int)
B = np.asarray (load ('new', 'level_shuffled')).astype (int)
shuffled = int ((np.abs (A - B).max (axis = 2) > 0).sum ())

with open (f'{OUT}/compare.md', 'w') as fh:
    fh.write ('| Scene | Pixels | Differ | By more than 30 | Time master (s) | Time branch (s) |\n|---|---:|---:|---:|---:|---:|\n')
    for n, label, nd, nf, size in rows:
        to, tn = time ('old', n), time ('new', n)
        fh.write (f'| {label} | {size:,} | {nd:,} ({100 * nd / size:.1f} %) | {nf:,} | '
                  f'{to[0] if to else ""} | {tn[0] if tn else ""} |\n')
    fh.write (f'\nlevel.on, files shuffled against sorted: {shuffled} pixels differ\n')
