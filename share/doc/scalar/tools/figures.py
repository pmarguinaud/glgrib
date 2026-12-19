#!/usr/bin/env python3
# Figures of share/doc/scalar/SCALAR.md from the images of tools/run.sh.
# usage : figures.py DIR OUTDIR
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

DIR, OUT = sys.argv[1], sys.argv[2]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1500

def load (n):
    return Image.open (f'{DIR}/{n}.png').convert ('RGB')

def sheet (name, tiles, ncol = 2):
    """tiles : (image name, crop or None, caption)"""
    pad, cap = 10, 30
    tw = (ROW - (ncol + 1) * pad) // ncol
    imgs = []
    for n, crop, c in tiles:
        im = load (n)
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

sheet ('triangles', [('t_rough', None, 'T224 temperature, default (rough) mode'),
                     ('t_wire', None, 'same, with the triangles of the grid (wireframe)')])
sheet ('bits', [('zbits8', None, 'pack.bits 8 (default)'), ('zbits16', None, 'pack.bits 16'),
                ('bits8', None, 'pack.bits 8, wider view'), ('bits32', None, 'pack.bits 32: one colour everywhere')])
sheet ('ptype', [('pt_rough', None, 'thresholds 0 1 2 ... 9: rain (1) invisible, snow (5) cyan'),
                 ('pt_half', None, 'thresholds -0.5 0.5 1.5 ... 8.5: expected colours')])
sheet ('categorical', [('pt_half', None, 'fixed palette, rough (default)'),
                       ('pt_half_smooth', None, 'fixed palette, smooth.on'),
                       ('pt_half_discrete', None, 'fixed palette, discrete.on (missing colour grey)'),
                       ('pt_half_points', None, 'fixed palette, points.on: nothing drawn'),
                       ('pt_values', None, 'value palette (not fixed), rough'),
                       ('pt_values_points', None, 'value palette, points.on')])
sheet ('fixed', [('fx_fixed', None, 'fixed palette (colour index per grid point)'),
                 ('fx_values', None, 'same colours and values, not fixed (value per fragment)'),
                 ('fx_isofill', None, 'ISOFILL, same levels'),
                 ('fx_wire', None, 'ISOFILL with the triangles of the grid')])
sheet ('missing', [('sst', None, 'SST 0.1°, Brittany: land is missing'),
                   ('sst_wire', None, 'same, with the triangles')])
sheet ('discrete', [('my_plain', None, 'MPI tasks, plain'), ('my_discrete', None, 'discrete.on'),
                    ('my_integer', None, 'discrete.on + integer.on')], ncol = 3)
sheet ('constant', [('const', None, 'constant field (280 K), palette cold_hot'),
                    ('const_pal', None, 'same, palette min 270 max 290: red, not white')])
sheet ('points', [('pts_xyz', None, 'points.on, orthographic (XYZ)'),
                  ('pts_latlon', None, 'points.on, LATLON')])

sheet ('light', [('relief_nolight', None, 'T1798 orography, relief scale 0.03'),
                 ('relief_light', None, 'same, light from 60° W, 20° N')])

# Mask : the interpolation of createMask stays on the first segment
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt
X, Y = [0.0, 0.5, 1.0], [0.0, 1.0, 0.0]
x = np.linspace (0, 1, 201)
want = np.interp (x, X, Y)
j = 0                                  # the loop of createMask : X[0] <= x always, so j stays 0
got = Y[j] + (x - X[j]) * (Y[j+1] - Y[j]) / (X[j+1] - X[j])
fig, ax = plt.subplots (figsize = (6, 3.2))
ax.plot (x, want, label = 'piecewise linear in (mask.x, mask.y)', color = '#1f77b4')
ax.plot (x, got, label = 'createMask (master)', color = '#d62728', ls = '--')
ax.plot (X, Y, 'o', color = '#1f77b4')
ax.set_xlabel ('rank of the grid point / number of points')
ax.set_ylabel ('mask / mask.frames')
ax.legend (frameon = False)
ax.spines[['top', 'right']].set_visible (False)
fig.tight_layout ()
fig.savefig (f'{OUT}/mask.png', dpi = 150)
