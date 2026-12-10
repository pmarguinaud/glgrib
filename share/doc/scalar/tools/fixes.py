#!/usr/bin/env python3
# Figures of share/doc/scalar/FIXES.md : master against branch scalar-fixes.
# usage : fixes.py OLDDIR NEWDIR OUTDIR (OLDDIR, NEWDIR : images of tools/run.sh)
import sys, os
from PIL import Image, ImageDraw, ImageFont

OLD, NEW, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1500

def load (path):
    return Image.open (path).convert ('RGB')

def sheet (name, tiles, ncol = 2):
    """tiles : (directory, image name, caption)"""
    pad, cap = 10, 30
    tw = (ROW - (ncol + 1) * pad) // ncol
    imgs = []
    for d, n, c in tiles:
        im = load (f'{d}/{n}.png')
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

def pair (name, n, what = ''):
    sheet (name, [(OLD, n, f'master{what}'), (NEW, n, f'scalar-fixes{what}')])

pair ('ptype', 'pt_rough', ', thresholds 0 1 2 ... 9')
sheet ('nearest', [(NEW, 'pt_half', 'rough (interpolated value)'),
                   (NEW, 'pt_half_nearest', 'nearest.on'),
                   (OLD, 'pt_half_points', 'master, points.on'),
                   (NEW, 'pt_half_points', 'scalar-fixes, points.on')])
sheet ('fixed', [(OLD, 'fx_fixed', 'master, fixed palette'),
                 (NEW, 'fx_fixed', 'scalar-fixes, fixed palette'),
                 (NEW, 'fx_values', 'scalar-fixes, same colours, not fixed'),
                 (NEW, 'fx_isofill', 'ISOFILL, same levels')])
sheet ('bits', [(OLD, 'zbits8', 'pack.bits 8 (master default)'),
                (NEW, 'zbits16', 'pack.bits 16 (new default)'),
                (OLD, 'bits32', 'master, pack.bits 32'),
                (NEW, 'bits32', 'scalar-fixes, pack.bits 32')])
sheet ('constant', [(OLD, 'const', 'master, constant field 280 K, cold_hot'),
                    (NEW, 'const', 'scalar-fixes'),
                    (OLD, 'const_pal', 'master, palette min 270 max 290'),
                    (NEW, 'const_pal', 'scalar-fixes')])
pair ('missing', 'sst', ', SST around Brittany')
sheet ('discrete', [(OLD, 'my_integer', 'master, discrete.on + integer.on'),
                    (NEW, 'my_integer', 'scalar-fixes')])
pair ('light', 'relief_light', ', light from 60° W, 20° N')

# S11 : the mask, images of tools/mask.sh (OLDDIR/mask_*.png, NEWDIR/mask_*.png)
if os.path.exists (f'{OLD}/mask_0000.png'):
    tiles = []
    for f in (25, 50, 75):
        tiles += [(OLD, f'mask_{f:04d}', f'master, frame {f}'), (NEW, f'mask_{f:04d}', f'scalar-fixes, frame {f}')]
    sheet ('mask', tiles)

    import numpy as np
    import matplotlib
    matplotlib.use ('Agg')
    import matplotlib.pyplot as plt

    def shown (d):
        """Fraction of the map drawn at each frame (pixels that are not black)"""
        ref = (np.asarray (load (f'{d}/mask_0000.png')).sum (axis = 2) > 0)
        return [(np.asarray (load (f'{d}/mask_{f:04d}.png')).sum (axis = 2) > 0)[ref].mean () for f in range (100)]

    f = np.arange (100)
    fig, ax = plt.subplots (figsize = (6, 3.2))
    ax.plot (f, 1 - f / 100, label = 'expected: 1 - frame/100', color = '#1f77b4')
    ax.plot (f, shown (NEW), 'o', ms = 3, label = 'scalar-fixes', color = '#1f77b4')
    ax.plot (f, 1 - f / 200, label = 'master, first segment extended: 1 - frame/200', color = '#d62728', ls = '--')
    ax.plot (f, shown (OLD), 'o', ms = 3, label = 'master', color = '#d62728')
    ax.set_xlabel ('frame')
    ax.set_ylabel ('fraction of the map drawn')
    ax.legend (frameon = False, fontsize = 8)
    ax.spines[['top', 'right']].set_visible (False)
    fig.tight_layout ()
    fig.savefig (f'{OUT}/mask_curve.png', dpi = 150)

# S12 : points (mask, MPI view, discrete) and MPI view in plane projections,
# images of tools/points.sh (OLDDIR/mpi_*.png, NEWDIR/mpi_*.png)
if os.path.exists (f'{OLD}/mpi_xyz_points.png'):
    sheet ('points_mpi', [(OLD, 'mpi_xyz', 'triangles (unchanged)'),
                          (NEW, 'mpi_xyz_points', 'scalar-fixes, points.on'),
                          (OLD, 'mpi_xyz_points', 'master, points.on')], ncol = 3)
    sheet ('points_mask', [(OLD, 'mask', 'triangles (unchanged)'),
                           (NEW, 'mask_points', 'scalar-fixes, points.on'),
                           (OLD, 'mask_points', 'master, points.on')], ncol = 3)
    sheet ('points_discrete', [(OLD, 'discrete', 'triangles (unchanged)'),
                               (NEW, 'discrete_points', 'scalar-fixes, points.on'),
                               (OLD, 'discrete_points', 'master, points.on')], ncol = 3)
    sheet ('mpi_latlon', [(OLD, 'mpi_latlon', 'master, LATLON'),
                          (NEW, 'mpi_latlon', 'scalar-fixes, LATLON'),
                          (OLD, 'mpi_latlon_points', 'master, LATLON, points.on'),
                          (NEW, 'mpi_latlon_points', 'scalar-fixes, LATLON, points.on')])
    sheet ('mpi_plane', [(OLD, 'mpi_mercator', 'master, MERCATOR'),
                         (NEW, 'mpi_mercator', 'scalar-fixes, MERCATOR'),
                         (OLD, 'mpi_polar', 'master, POLAR_NORTH'),
                         (NEW, 'mpi_polar', 'scalar-fixes, POLAR_NORTH')])
