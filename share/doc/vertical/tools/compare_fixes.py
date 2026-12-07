#!/usr/bin/env python3
# Figures of FIXES.md : before | after pairs of the new tests, rendered by the previous build (OLD) and
# by this branch (NEW), and crops of the polar cap and of the relief.
# usage : compare_fixes.py OLD NEW OUTDIR
#   OLD, NEW : directories of <test>.png (the new tests of runtest.pl : verticalsingle, verticallight,
#              verticalhybrid, verticalcap); NEW also holds hybnops.png (verticalhybrid without surface
#              pressure); relief_hd.png : verticalrelief rendered at 2400 x 2400, view.lat 10, view.fov 18,
#              relief scale 0.03, top 0.015 (OLD : without geometry.height on the vertical field)
import sys, os
from PIL import Image, ImageDraw, ImageFont

old, new, out = sys.argv[1:4]
os.makedirs (out, exist_ok = True)
font = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 26)

def label (im, text):
    im = im.convert ('RGB')
    d = ImageDraw.Draw (im)
    d.rectangle ((0, 0, im.size[0], 40), fill = (255, 255, 255))
    d.text ((10, 6), text, fill = (0, 0, 0), font = font)
    return im

def pair (a, b, ta, tb, name, box = None, scale = 1.0):
    A, B = Image.open (a), Image.open (b)
    if box:
        A, B = A.crop (box), B.crop (box)
    if scale != 1.0:
        A = A.resize ((int (A.size[0] * scale), int (A.size[1] * scale)), Image.LANCZOS)
        B = B.resize ((int (B.size[0] * scale), int (B.size[1] * scale)), Image.LANCZOS)
    A, B = label (A, ta), label (B, tb)
    o = Image.new ('RGB', (A.size[0] + B.size[0] + 10, A.size[1]), 'white')
    o.paste (A, (0, 0))
    o.paste (B, (A.size[0] + 10, 0))
    o.save (f'{out}/{name}.png')

pair (f'{old}/verticalsingle.png', f'{new}/verticalsingle.png', 'Before : nothing', 'After : ribbon', 'single')
pair (f'{old}/verticallight.png', f'{new}/verticallight.png', 'Before : light ignored', 'After : lit wall', 'light',
      box = (300, 50, 800, 550))
pair (f'{new}/hybnops.png', f'{new}/verticalhybrid.png', 'Standard surface pressure', 'Surface pressure field (sfc_20_pres)',
      'hybrid', box = (100, 450, 760, 760), scale = 1.0)
pair (f'{old}/relief_hd.png', f'{new}/relief_hd.png', 'Before : wall in the relief', 'After : wall on the relief',
      'relief', box = (1000, 230, 1500, 430), scale = 1.6)
pair (f'{old}/verticalcap.png', f'{new}/verticalcap.png', 'Before : gap at the polar cap', 'After : cap bridged', 'cap')
