#!/usr/bin/env python3
# Figures of share/doc/vertical/VERTICAL.md from the outputs of render.sh, gaps.py and cost.sh.
# usage : figures.py DIR OUTDIR
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt
sys.path.insert (0, os.path.dirname (__file__))
from parse_debug import parse, decimate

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

def lonlat (x):
    return math.degrees (math.atan2 (x[1], x[0])), math.degrees (math.asin (max (-1, min (1, x[2]))))

# 1. The points of a section : crossings of the plane of the great circle with the edges of the grid
lons, lats = [87., 87., 30.], [0., 70., 70.]
secs = parse (f'{DIR}/debug_t31.txt', lons, lats)
fig, ax = plt.subplots (figsize = (7.5, 7))
first = True
for n, s in sorted (secs.items ()):
    for piece in s['pieces']:
        k = decimate (piece)
        for q, kept in zip (piece, k):
            if q[2] == 'pt':
                A, B = lonlat (q[3]), lonlat (q[4])
                ax.plot ([A[0], B[0]], [A[1], B[1]], color = '0.7', lw = 0.8, zorder = 1)
        P = [lonlat (q[1]) for q, kept in zip (piece, k) if kept]
        ax.plot ([p[0] for p in P], [p[1] for p in P], '-', color = 'C0', lw = 1, zorder = 2)
        for q, kept in zip (piece, k):
            x, y = lonlat (q[1])
            if q[2] == 'end':
                ax.plot (x, y, '*', color = 'C2', ms = 14, zorder = 4, label = 'end of the section (look4end)' if first else None)
                first = False
            elif kept:
                ax.plot (x, y, 'o', color = 'C0', ms = 4, zorder = 3)
            else:
                ax.plot (x, y, 'x', color = 'C3', ms = 7, mew = 2, zorder = 3)
ax.plot ([], [], color = '0.7', label = 'edges of the grid crossed by the great circle')
ax.plot ([], [], 'o', color = 'C0', label = 'point kept')
ax.plot ([], [], 'x', color = 'C3', mew = 2, label = 'point dropped (closer than 0.4 x previous spacing)')
ax.set_xlabel ('longitude'); ax.set_ylabel ('latitude')
ax.set_title ('Sections (87E, 0N) - (87E, 70N) - (30E, 70N), grid T31 c2.4', fontsize = 10)
ax.legend (fontsize = 8, loc = 'lower left')
ax.set_aspect (1 / math.cos (math.radians (40)))
fig.tight_layout (); fig.savefig (f'{OUT}/points.png', dpi = 130); plt.close (fig)

# 2. The wall : Nx points x Nz levels, one instance per quad (2 triangles)
fig, ax = plt.subplots (figsize = (9, 3.6))
xs = [0, 1, 2.2, 3, 4.1, None, 6, 7.2, 8]
zs = [0, 1, 2, 3.2]
for k in range (len (zs) - 1):
    for i in range (len (xs) - 1):
        x0, x1 = xs[i], xs[i + 1]
        if (x0 is None) or (x1 is None):
            continue
        z0, z1 = zs[k], zs[k + 1]
        ax.fill ([x0, x1, x0], [z0, z0, z1], color = 'C0', alpha = 0.25, ec = 'C0')
        ax.fill ([x1, x0, x1], [z0, z1, z1], color = 'C1', alpha = 0.25, ec = 'C1')
for i, x in enumerate (xs):
    if x is None:
        ax.text (5.05, -0.45, 'marker\n(lat = 2 pi)', ha = 'center', fontsize = 8, color = 'C3')
        ax.axvline (5.05, color = 'C3', ls = ':')
        continue
    ax.text (x, -0.35, f'i={i}', ha = 'center', fontsize = 8)
for k, z in enumerate (zs):
    ax.text (-0.3, z, f'k={k}', ha = 'right', va = 'center', fontsize = 8)
ax.text (2.6, 3.5, 'instance = quad (i, k), vertices 0..3 = (i, k) (i+1, k) (i, k+1) (i+1, k+1);  triangles 0 1 2 and 1 2 3',
         ha = 'center', fontsize = 8)
ax.set_xlim (-1, 8.5); ax.set_ylim (-0.8, 3.8); ax.axis ('off')
fig.tight_layout (); fig.savefig (f'{OUT}/wall.png', dpi = 130); plt.close (fig)

# 3. Spacing of the points along a section, with and without the decimation
import random
random.seed (1)
rl = [round (random.uniform (-180, 180), 2) for i in range (41)]
rb = [round (math.degrees (math.asin (random.uniform (-1, 1))), 2) for i in range (41)]
fig, axs = plt.subplots (1, 2, figsize = (11, 3.8))
for ax, (f, name) in zip (axs, [('gaps_t479.txt', 'T479 gaussian'), ('gaps_glob025.txt', 'lat/lon 0.25')]):
    secs = parse (f'{DIR}/{f}', rl, rb)
    da, dk = [], []
    for s in secs.values ():
        for piece in s['pieces']:
            k = decimate (piece)
            P = [q[1] for q in piece]
            K = [q[1] for q, kk in zip (piece, k) if kk]
            da += [6371 * np.linalg.norm (a - b) for a, b in zip (P[:-1], P[1:])]
            dk += [6371 * np.linalg.norm (a - b) for a, b in zip (K[:-1], K[1:])]
    bins = np.linspace (0, np.percentile (dk, 99.5), 60)
    ax.hist (da, bins = bins, alpha = 0.6, label = f'all crossings ({len (da) + 1} pts), median {np.median (da):.1f} km')
    ax.hist (dk, bins = bins, alpha = 0.6, label = f'kept ({len (dk) + 1} pts), median {np.median (dk):.1f} km')
    ax.set_title (f'{name}, 40 random sections', fontsize = 10)
    ax.set_xlabel ('distance between consecutive points (km)')
    ax.legend (fontsize = 8)
fig.tight_layout (); fig.savefig (f'{OUT}/spacing.png', dpi = 130); plt.close (fig)

# 4. Cost
cost = {}
for line in open (f'{DIR}/cost.txt'):
    f, n, t, m = line.split ()
    cost.setdefault (f, {})[int (n)] = (float (t), int (m) / 1024)
names = {'pl_1000_t.grib2': 'lat/lon 0.25 (1.0 M points)', 'S105TEMPERATURE.grb': 'T1798 gaussian (4.3 M points)'}
fig, axs = plt.subplots (1, 2, figsize = (11, 3.8))
for (f, c), col in zip (cost.items (), ['C0', 'C1']):
    ns = sorted (n for n in c if n > 0)
    for k, ax in enumerate (axs):
        ax.plot (ns, [c[n][k] for n in ns], 'o-', color = col, label = names[f])
        ax.axhline (c[0][k], color = col, ls = ':', lw = 0.8)
axs[0].set_title ('Run time, load + setup + 1 frame (s); dotted : the field alone', fontsize = 9)
axs[1].set_title ('Peak memory (MB)', fontsize = 9)
for ax in axs:
    ax.set_xscale ('log', base = 2); ax.set_xlabel ('number of sections (2 levels)'); ax.grid (alpha = 0.3); ax.legend (fontsize = 8)
fig.tight_layout (); fig.savefig (f'{OUT}/cost.png', dpi = 130); plt.close (fig)
with open (f'{OUT}/cost.md', 'w') as fh:
    fh.write ('| Sections | ' + ' | '.join (f'{names[f]} : time (s) | memory (MB)' for f in cost) + ' |\n')
    fh.write ('|---:|' + '---:|---:|' * len (cost) + '\n')
    for n in sorted (next (iter (cost.values ()))):
        fh.write (f'| {n if n else "field alone"} | ' + ' | '.join (f'{c[n][0]:.2f} | {c[n][1]:.0f}' for c in cost.values ()) + ' |\n')

# 5. Renders
sheet ('modes', [(load ('mode_default'), (60, 50, 640, 800), 'default : no height option (invented shape)'),
                 (load ('mode_uniform'), (60, 50, 640, 800), 'height.uniform.on, dz 0.01'),
                 (load ('mode_constant'), (60, 50, 640, 800), 'height.constant.on (standard atmosphere x 50)')], ncol = 3)
sheet ('projections', [(load ('mode_constant'), None, 'XYZ'), (load ('proj_LATLON'), None, 'LATLON : nothing drawn'),
                       (load ('proj_POLAR_NORTH'), None, 'POLAR_NORTH : nothing drawn'), (load ('proj_MERCATOR'), None, 'MERCATOR : nothing drawn')])
sheet ('rough', [(load ('rough_off'), None, 'default : points on the edges'),
                 (load ('rough_on'), None, 'rough.on : nearest vertex of the edge')])
sheet ('polecap', [(load ('polecap'), None, 'T31 c2.4, far side of the grid'),
                   (load ('polecap'), (100, 250, 400, 400), 'the sections stop at the edge of the cap')])
sheet ('missing', [(load ('missing'), (1050, 250, 520, 560), 'missing values'),
                   (load ('missing_wire'), (1050, 250, 520, 560), 'same, wireframe')])

# 6. The VERTICAL tests of the test suite (reference images)
S = 'share/doc/glgrib/samples'
tests = [('glob025verticaltke', 'glob025verticaltke : TKE, 12 sections, 7 levels'),
         ('tempvertical1', 'tempvertical1 : closed path'),
         ('tempvertical2', 'tempvertical2 : two paths (9999 between them)'),
         ('tempvertical3', 'tempvertical3 : missing values'),
         ('tempvertical4', 'tempvertical4 : along the equator'),
         ('wirevertical', 'wirevertical : wireframe, default height'),
         ('roughvertical', 'roughvertical : rough.on, default height')]
sheet ('tests', [(Image.open (f'{S}/{t}/TEST_0000.png').convert ('RGB'), None, c) for t, c in tests], ncol = 3)

# 7. Effect of the decimation on the image (whole section, constant heights)
a = np.asarray (load ('decim_default')).astype (int)
b = np.asarray (load ('decim_all')).astype (int)
d = np.abs (a - b).max (axis = 2)
open (f'{OUT}/decimation.md', 'w').write (f'{(d > 0).sum ()} pixels differ out of {d.size}, by at most {d.max ()}\n')
