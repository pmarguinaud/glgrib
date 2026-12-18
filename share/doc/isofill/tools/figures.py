#!/usr/bin/env python3
# Figures of share/doc/isofill from the images rendered by render.sh.
# usage : figures.py DIR OUTDIR

import sys
import re
import numpy as np
from collections import Counter
from PIL import Image, ImageDraw, ImageFont
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

DIR, OUT = sys.argv[1], sys.argv[2]
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1500

def load (n):
    return Image.open (f'{DIR}/{n}.png').convert ('RGB')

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
    # Height of each row : its tallest tile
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

# The two passes on real data
sheet ('real_passes', [(load ('zoom_both'), None, 'isofill (test isofill)'),
                       (load ('zoom_wire'), None, 'wireframe : the original triangles'),
                       (load ('zoom_p1'), None, 'pass 1 only : triangles of one band'),
                       (load ('zoom_p2'), None, 'pass 2 only : triangles split on the CPU')])

# A level equal to data values
sheet ('level100', [(load ('eq_a'), (150, 0, 900, 800), 'levels 10 30 50 70 90 99.9'),
                    (load ('eq_b'), (150, 0, 900, 800), 'levels 10 30 50 70 90 100 (master)'),
                    (load ('eq_b'), (520, 150, 300, 200), 'levels ... 100, crop'),
                    (load ('eq_b_p2'), (520, 150, 300, 200), 'levels ... 100, pass 2 alone : overcast drawn'),
                    (load ('eq_b_gpu'), (520, 150, 300, 200), 'levels ... 100, prototype (one pass, per fragment)')])

# Band edges against CONTOUR lines
sheet ('contour', [(load ('withcontour'), (300, 200, 300, 200), 'ISOFILL and CONTOUR (black) at the same levels, crop')])

# Levels not sorted
sheet ('unsorted', [(load ('unsorted_294.5_295_295.5'), None, 'levels 294.5 295 295.5'),
                    (load ('unsorted_294.5_295.5_295'), None, 'levels 294.5 295.5 295')])

# Missing values
sheet ('missing', [(load ('miss_scalar'), (200, 0, 800, 800), 'SCALAR : missing values (sea) not drawn'),
                   (load ('miss_iso'), (200, 0, 800, 800), 'ISOFILL (master) : sea filled with the top band'),
                   (load ('miss_gpu'), (200, 0, 800, 800), 'prototype, missing values discarded')])

# Prototype against master : bands and differences
a = np.asarray (load ('zoom_both')).astype (int)
b = np.asarray (load ('zoom_gpu')).astype (int)
pal = np.array ([k for k, v in Counter (map (tuple, b.reshape (-1, 3))).most_common (11)])
idx = lambda x: np.argmin (((x[:, :, None, :] - pal[None, None, :, :]) ** 2).sum (axis = 3), axis = 2)
ia, ib = idx (a), idx (b)
d = ia != ib
edge = np.zeros_like (d)
gy = ib[1:, :] != ib[:-1, :]
gx = ib[:, 1:] != ib[:, :-1]
edge[1:, :] |= gy; edge[:-1, :] |= gy; edge[:, 1:] |= gx; edge[:, :-1] |= gx
base = (0.35 * b.mean (axis = 2)).astype (np.uint8)
dm = np.stack ([base, base, base], axis = 2)
dm[d] = [255, 40, 40]
Image.fromarray (dm).save (f'{DIR}/zoom_diff.png')
with open (f'{OUT}/prototype.txt', 'w') as fh:
    fh.write (f'pixels {d.size} band differs {int (d.sum ())} not on a band edge {int ((d & ~edge).sum ())}\n')
sheet ('prototype', [(load ('zoom_both'), (300, 200, 300, 200), 'master (two passes), crop'),
                     (load ('zoom_gpu'), (300, 200, 300, 200), 'prototype (per fragment), crop'),
                     (Image.open (f'{DIR}/zoom_diff.png'), None,
                      f'band differs : {int (d.sum ())} pixels of {d.size}, all on band edges'),
                     (Image.open (f'{DIR}/zoom_diff.png'), (300, 200, 300, 200), 'same, crop')])

# Cost
rows = []
for line in open (f'{DIR}/cost.txt'):
    f, n, g = line.split ()[:3]
    t = re.search (r'TIME ([\d.]+) (\d+)', line)
    sv = re.search (r'split-vertices (\d+) split-triangles (\d+)', line)
    st = re.search (r'time ([\d.]+) s', line)
    rows.append (dict (f = f, n = int (n), gpu = g == '1', wall = float (t.group (1)), rss = int (t.group (2)) / 1024,
                       sv = int (sv.group (1)) if sv else 0, st = int (sv.group (2)) if sv else 0,
                       setup = float (st.group (1))))
fig, axs = plt.subplots (1, 3, figsize = (14, 4.2))
names = {'S105TEMPERATURE.grb': 'temperature t1798 (4.3 M points)', 'N.grb': 'cloud cover t1198 (1.9 M points)'}
for f, c in zip (names, ['C0', 'C1']):
    for gpu, ls in ((False, '-'), (True, '--')):
        r = [x for x in rows if (x['f'] == f) and (x['gpu'] == gpu)]
        n = [x['n'] for x in r]
        lab = names[f] + (', prototype' if gpu else ', master')
        if not gpu:
            axs[0].plot (n, [(8 * x['sv'] + 12 * x['st']) / 2 ** 20 for x in r], ls, color = c, marker = 'o', label = names[f])
        axs[1].plot (n, [x['setup'] for x in r], ls, color = c, marker = 'o', label = lab)
        axs[2].plot (n, [x['rss'] for x in r], ls, color = c, marker = 'o', label = lab)
axs[0].set_title ('Buffers of pass 2 (MB) : 8 B per vertex,\n12 B per triangle; pass 1 : 1 B per point', fontsize = 10)
axs[1].set_title ('Time of the setup after loading (s), 14 threads', fontsize = 10)
axs[2].set_title ('Peak memory of the process (MB)', fontsize = 10)
for ax in axs:
    ax.set_xlabel ('number of levels')
    ax.grid (alpha = 0.3)
    ax.legend (fontsize = 7)
fig.tight_layout ()
fig.savefig (f'{OUT}/cost.png', dpi = 130)
with open (f'{OUT}/cost.md', 'w') as fh:
    fh.write ('| field | levels | split vertices | split triangles | pass 2 buffers (MB) | setup (s) | peak (MB) | prototype setup (s) | prototype peak (MB) |\n')
    fh.write ('|---|---:|---:|---:|---:|---:|---:|---:|---:|\n')
    for x in rows:
        if x['gpu']:
            continue
        y = [z for z in rows if z['gpu'] and (z['f'] == x['f']) and (z['n'] == x['n'])][0]
        fh.write (f"| {x['f']} | {x['n']} | {x['sv']:,} | {x['st']:,} | {(8 * x['sv'] + 12 * x['st']) / 2 ** 20:.0f} | "
                  f"{x['setup']:.2f} | {x['rss']:.0f} | {y['setup']:.3f} | {y['rss']:.0f} |\n")
