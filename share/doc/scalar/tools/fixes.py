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
