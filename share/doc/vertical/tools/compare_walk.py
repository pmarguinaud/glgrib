#!/usr/bin/env python3
# Figures of share/doc/vertical/WALK.md from the output of walk.sh.
# usage (from the top of the tree) : compare_walk.py DIR OUTDIR
import sys, os, re, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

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
            im = im.crop (crop)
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

def diff (n):
    """Difference map, pixels that differ, differ by more than 30, size, crop box around the largest differences."""
    A = np.asarray (load ('old', n)).astype (int)
    B = np.asarray (load ('new', n)).astype (int)
    d = np.abs (A - B).max (axis = 2)
    base = (0.35 * B.mean (axis = 2)).astype (np.uint8)
    img = np.stack ([base, base, base], axis = 2)
    img[d > 0] = [255, 150, 40]
    img[d > 30] = [255, 30, 30]
    # Crop : a window of 1/4 of the image around the densest red area
    H, W = d.shape
    w, h = W // 4, H // 4
    m = (d > 30).astype (float)
    if m.sum () == 0:
        m = (d > 0).astype (float)
    c = np.cumsum (np.cumsum (m, 0), 1)
    best, box = -1, (0, 0, w, h)
    for y in range (0, H - h, 10):
        for x in range (0, W - w, 10):
            s = c[y + h - 1, x + w - 1] - (c[y - 1, x + w - 1] if y else 0) - (c[y + h - 1, x - 1] if x else 0) + (c[y - 1, x - 1] if x and y else 0)
            if s > best:
                best, box = s, (x, y, x + w, y + h)
    return Image.fromarray (img), int ((d > 0).sum ()), int ((d > 30).sum ()), d.size, box

def time (v, n):
    try:
        t, m = open (f'{DIR}/{v}/{n}.time').read ().split ()[-2:]
        return float (t), int (m) / 1024
    except (OSError, ValueError):
        return None

rows = []
SCENES = [('glob025verticaltke', 'test `glob025verticaltke`'), ('tempvertical1', 'test `tempvertical1`'),
          ('tempvertical2', 'test `tempvertical2`'), ('tempvertical3', 'test `tempvertical3`'),
          ('tempvertical4', 'test `tempvertical4`'), ('wirevertical', 'test `wirevertical`'),
          ('roughvertical', 'test `roughvertical`'), ('verticallevel', 'test `verticallevel`'),
          ('verticalgeopotential', 'test `verticalgeopotential`'), ('verticalground', 'test `verticalground`'),
          ('verticaltkelevel', 'test `verticaltkelevel`'), ('lam', 'section across the AROME 2.5 km domain'),
          ('pole_latlon', 'across the North Pole, lat/lon 0.25°'), ('pole_t1798', 'across the North Pole, T1798')]
for n, label in SCENES:
    img, nd, nf, size, box = diff (n)
    rows.append ((n, label, nd, nf, size))
    sheet (f'walk_{n}', [(load ('old', n), None, 'scan (before)'), (load ('new', n), None, 'walk (after)'),
                         (img, None, f'differ: {nd} px; by more than 30 (red): {nf} px'),
                         (load ('old', n), box, 'scan, enlarged'), (load ('new', n), box, 'walk, enlarged'),
                         (img, box, 'difference, enlarged')], ncol = 3)

with open (f'{OUT}/walk.md', 'w') as fh:
    fh.write ('| Scene | Pixels | Differ | By more than 30 | Time before (s) | Time after (s) |\n|---|---:|---:|---:|---:|---:|\n')
    for n, label, nd, nf, size in rows:
        to, tn = time ('old', n), time ('new', n)
        fh.write (f'| {label} | {size:,} | {nd:,} ({100 * nd / size:.2f} %) | {nf:,} | '
                  f'{to[0] if to else ""} | {tn[0] if tn else ""} |\n')

# Cost : run time and peak memory against the number of sections
cost = {}
for v in ('old', 'new'):
    for line in open (f'{DIR}/{v}/cost.txt'):
        f, n, t, m = line.split ()
        cost.setdefault ((v, f), []).append ((int (n), float (t), int (m) / 1024))
fig, ax = plt.subplots (1, 2, figsize = (11, 4))
names = {'pl_1000_t.grib2': 'lat/lon 0.25° (1.0 M points)', 'S105TEMPERATURE.grb': 'T1798 (4.3 M points)'}
for (v, f), L in sorted (cost.items ()):
    L0 = [x for x in L if x[0] == 0][0]
    L = [x for x in L if x[0] > 0]
    style = dict (color = 'C0' if f.startswith ('pl') else 'C1', ls = '--' if v == 'old' else '-', marker = 'o')
    lab = f"{names[f]}, {'scan' if v == 'old' else 'walk'}"
    ax[0].plot ([x[0] for x in L], [x[1] for x in L], label = lab, **style)
    ax[1].plot ([x[0] for x in L], [x[2] for x in L], label = lab, **style)
    if v == 'new':
        ax[0].axhline (L0[1], color = style['color'], ls = ':', lw = 1)
        ax[1].axhline (L0[2], color = style['color'], ls = ':', lw = 1)
for a, t in zip (ax, ['run time (s)', 'peak memory (MB)']):
    a.set_xscale ('log', base = 2); a.set_xlabel ('number of sections'); a.set_ylabel (t); a.grid (alpha = 0.3)
ax[0].legend (fontsize = 8)
fig.tight_layout ()
fig.savefig (f'{OUT}/walk_cost.png', dpi = 130)

with open (f'{OUT}/walk_cost.md', 'w') as fh:
    fh.write ('| Sections | lat/lon 0.25°: scan (s) | walk (s) | scan (MB) | walk (MB) | T1798: scan (s) | walk (s) | scan (MB) | walk (MB) |\n')
    fh.write ('|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n')
    a = {x[0]: x for x in cost[('old', 'pl_1000_t.grib2')]}; b = {x[0]: x for x in cost[('new', 'pl_1000_t.grib2')]}
    c = {x[0]: x for x in cost[('old', 'S105TEMPERATURE.grb')]}; d = {x[0]: x for x in cost[('new', 'S105TEMPERATURE.grb')]}
    for n in sorted (a):
        lab = 'field alone' if n == 0 else str (n)
        fh.write (f'| {lab} | {a[n][1]:.2f} | {b[n][1]:.2f} | {a[n][2]:.0f} | {b[n][2]:.0f} | '
                  f'{c[n][1]:.2f} | {d[n][1]:.2f} | {c[n][2]:.0f} | {d[n][2]:.0f} |\n')

# Short sections : points found, from the debug output
def points (path):
    """For each section : list of pieces; each piece a list of (kind, xyz, A, B)."""
    secs, cur = [], None
    pts = re.compile (r'^\s*(\d+)\s*\|\s*(-?\d+)\s+(-?\d+)\s*\|\s*(\S+)\s*\|\s*\(\s*(\S+),\s*(\S+),\s*(\S+)\)\s*-\s*\(\s*(\S+),\s*(\S+),\s*(\S+)\)')
    for line in open (path):
        if re.match (r'^\s*n = \d+', line):
            cur = [[]]; secs.append (cur); continue
        if cur is None:
            continue
        if 'first' in line:
            if cur[-1]:
                cur.append ([])
            continue
        if 'Found' in line:
            cur[-1].append (('end', None, None, None)); continue
        m = pts.match (line)
        if m:
            a = float (m.group (4))
            A = np.array ([float (m.group (i)) for i in (5, 6, 7)]); B = np.array ([float (m.group (i)) for i in (8, 9, 10)])
            p = (1 - a) * A + a * B
            cur[-1].append (('pt', p / np.linalg.norm (p), A, B))
    return secs

def ll (x):
    return math.degrees (math.atan2 (x[1], x[0])), math.degrees (math.asin (max (-1, min (1, x[2]))))

SHORT = [((1, 45), (3, 45)), ((3.6, 45), (4.4, 45)), ((5.3, 45), (5.7, 45)), ((6.5, 45), (6.65, 45)), ((7.5, 45), (7.53, 45))]
old, new = points (f'{DIR}/old/short.log'), points (f'{DIR}/new/short.log')
# The scan drops the sections under 1° : it lists only the others, in order
oldmap, k = {}, 0
for i, (p1, p2) in enumerate (SHORT):
    if math.degrees (math.acos (min (1, math.sin (math.radians (p1[1])) ** 2 + math.cos (math.radians (p1[1])) ** 2 *
                                    math.cos (math.radians (p2[0] - p1[0]))))) >= 1.0:
        oldmap[i] = old[k] if k < len (old) else []; k += 1
fig, axs = plt.subplots (2, 2, figsize = (12, 6.5))
axs = axs.flatten ()
short_md = ['| Section | Length | Scan: points | Walk: points (crossings + ends) |', '|---|---:|---:|---:|']
for i, (p1, p2) in enumerate (SHORT):
    L = 111.2 * (p2[0] - p1[0]) * math.cos (math.radians (45))
    no = sum (1 for pc in oldmap.get (i, []) for q in pc) if i in oldmap else 0
    nn = sum (1 for pc in new[i] for q in pc)
    ne = sum (1 for pc in new[i] for q in pc if q[0] == 'end')
    short_md.append (f'| {p1[0]}E-{p2[0]}E, 45N | {L:.1f} km | {no if i in oldmap else "0 (dropped)"} | {nn} ({nn - ne} + {ne}) |')
    if i == 0:
        continue
    a = axs[i - 1]
    verts = set ()
    for pc in new[i]:
        for q in pc:
            if q[0] == 'pt':
                verts.add (ll (q[2])); verts.add (ll (q[3]))
    vx = np.array (sorted (verts))
    a.plot (vx[:, 0], vx[:, 1], '.', color = 'grey', ms = 4, label = 'grid points of the crossed edges')
    a.plot ([p1[0], p2[0]], [p1[1], p2[1]], '-', color = 'k', lw = 0.8, label = 'section')
    xs = [ll (q[1]) for pc in new[i] for q in pc if q[0] == 'pt']
    if xs:
        xs = np.array (xs); a.plot (xs[:, 0], xs[:, 1], 'o', color = 'C0', ms = 4, label = 'crossings (walk)')
    a.plot ([p1[0], p2[0]], [p1[1], p2[1]], 's', color = 'C3', ms = 5, label = 'end points (walk)')
    a.set_title (f'{L:.1f} km: {"dropped" if i not in oldmap else "kept"} by the scan', fontsize = 9)
    w = 0.25 * (p2[0] - p1[0])
    a.set_ylim (45 - w, 45 + w)
    a.ticklabel_format (useOffset = False)
    a.tick_params (labelsize = 7)
h, l = axs[0].get_legend_handles_labels ()
fig.legend (h, l, loc = 'lower center', ncol = 4, fontsize = 9)
fig.tight_layout (rect = (0, 0.06, 1, 1))
fig.savefig (f'{OUT}/walk_short.png', dpi = 130)
open (f'{OUT}/walk_short.md', 'w').write ('\n'.join (short_md) + '\n')
