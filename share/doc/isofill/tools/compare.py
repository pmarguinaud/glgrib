#!/usr/bin/env python3
# Figures of share/doc/isofill/COMPARISON.md from the images of compare.sh.
# usage : compare.py DIR OUTDIR

import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

DIR, OUT = sys.argv[1], sys.argv[2]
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

def edges (a):
    """Pixels next to a change of colour (within 1 pixel)."""
    g = np.zeros (a.shape[:2], bool)
    dy = (a[1:, :] != a[:-1, :]).any (axis = 2)
    dx = (a[:, 1:] != a[:, :-1]).any (axis = 2)
    g[1:, :] |= dy; g[:-1, :] |= dy; g[:, 1:] |= dx; g[:, :-1] |= dx
    return g

def diff (n):
    """Difference map old -> new, number of pixels that differ, and of those away from edges."""
    a = np.asarray (load ('old', n)).astype (int)
    b = np.asarray (load ('new', n)).astype (int)
    d = np.abs (a - b).max (axis = 2) > 0
    far = d & ~ edges (a) & ~ edges (b)
    base = (0.35 * b.mean (axis = 2)).astype (np.uint8)
    img = np.stack ([base, base, base], axis = 2)
    img[d] = [255, 150, 40]    # On an edge
    img[far] = [255, 30, 30]   # Away from edges
    Image.fromarray (img).save (f'{DIR}/diff_{n}.png')
    return Image.fromarray (img), int (d.sum ()), int (far.sum ()), d.size

# The tests of the test suite
TESTS = ['isofill', 'isofillwire', 'isofilltemp', 'isofilllambert', 'isofilllatlon',
         'precipeurope', 'precipfixed', 'fixedpaltemp']
rows = []
for t in TESTS:
    img, nd, nf, size = diff (t)
    rows.append ((t, nd, nf, size))
    sheet (f'test_{t}', [(load ('old', t), None, 'old (isofill.polygons.on)'),
                         (load ('new', t), None, 'new (default)'),
                         (img, None, f'differ : {nd} px; away from edges (red) : {nf} px')], ncol = 3)
with open (f'{OUT}/tests.md', 'w') as fh:
    fh.write ('| Test | Pixels | Differ | Differ away from colour edges |\n|---|---:|---:|---:|\n')
    for t, nd, nf, size in rows:
        fh.write (f'| `{t}` | {size:,} | {nd:,} ({100 * nd / size:.1f} %) | {nf:,} |\n')

# Edges, magnified
crop = (300, 200, 150, 100)
sheet ('edges', [(load ('old', 'isofill'), crop, 'old : polygons, multisampling'),
                 (load ('new', 'isofill'), crop, 'new : blended over one pixel (default)'),
                 (load ('new', 'isofill_nosmooth'), crop, 'new, isofill.smooth.off'),
                 (Image.open (f'{DIR}/diff_isofill.png'), crop, 'old -> new (orange : on an edge)')])

# The problems of the old algorithm
sheet ('level100', [(load ('old', 'level100'), (150, 0, 900, 800), 'old'),
                    (load ('new', 'level100'), (150, 0, 900, 800), 'new'),
                    (load ('old', 'level100'), (520, 150, 300, 200), 'old, crop'),
                    (load ('new', 'level100'), (520, 150, 300, 200), 'new, crop')])
sheet ('missing', [(load ('old', 'missing'), (200, 0, 800, 800), 'old'),
                   (load ('new', 'missing'), (200, 0, 800, 800), 'new')])
sheet ('unsorted', [(load ('old', 'unsorted'), None, 'old'),
                    (load ('new', 'unsorted'), None, 'new')])
sheet ('negative', [(load ('old', 'negative'), None, 'old'),
                    (load ('new', 'negative'), None, 'new'),
                    (load ('old', 'negative'), (620, 90, 240, 160), 'old, crop : < -1500 coloured as -1500 .. -1000'),
                    (load ('new', 'negative'), (620, 90, 240, 160), 'new, crop')])
sheet ('light', [(load ('old', 'light'), None, 'old (light ignored)'),
                 (load ('new', 'light'), None, 'new')])

# Cost
cost = {}
for line in open (f'{DIR}/cost.txt'):
    f, n, a, t, m = line.split ()
    cost[(f, int (n), a)] = (float (t), int (m) / 1024)
names = {'S105TEMPERATURE.grb': 'T t1798 (4.3 M points)', 'N.grb': 'N t1198 (1.9 M points)'}
levels = [5, 10, 20, 40, 80]
fig, axs = plt.subplots (1, 2, figsize = (11, 4))
for f, c in zip (names, ['C0', 'C1']):
    for a, ls in (('old', '-'), ('new', '--')):
        axs[0].plot (levels, [cost[(f, n, a)][0] for n in levels], ls, color = c, marker = 'o', label = f'{names[f]}, {a}')
        axs[1].plot (levels, [cost[(f, n, a)][1] for n in levels], ls, color = c, marker = 'o', label = f'{names[f]}, {a}')
    for k, ax in enumerate (axs):
        ax.axhline (cost[(f, 0, 'scalar')][k], color = c, lw = 0.8, ls = ':', label = f'{names[f]}, SCALAR')
axs[0].set_title ('Run time, load + setup + 1 frame (s)', fontsize = 10)
axs[1].set_title ('Peak memory of the process (MB)', fontsize = 10)
for ax in axs:
    ax.set_xlabel ('number of levels')
    ax.grid (alpha = 0.3)
    ax.legend (fontsize = 7)
fig.tight_layout ()
fig.savefig (f'{OUT}/cost.png', dpi = 130)
with open (f'{OUT}/cost.md', 'w') as fh:
    fh.write ('| Field | Levels | Old : time (s) | Old : memory (MB) | New : time (s) | New : memory (MB) |\n')
    fh.write ('|---|---:|---:|---:|---:|---:|\n')
    for f in names:
        for n in levels:
            o, w = cost[(f, n, 'old')], cost[(f, n, 'new')]
            fh.write (f'| {names[f]} | {n} | {o[0]:.2f} | {o[1]:.0f} | {w[0]:.2f} | {w[1]:.0f} |\n')
        s = cost[(f, 0, 'scalar')]
        fh.write (f'| {names[f]} | SCALAR | {s[0]:.2f} | {s[1]:.0f} | | |\n')
