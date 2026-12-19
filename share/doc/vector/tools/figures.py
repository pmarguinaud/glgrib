#!/usr/bin/env python3
# Figures of share/doc/vector/VECTOR.md from the images of tools/run.sh
# usage : figures.py INDIR OUTDIR  (INDIR also holds sampling.png, from tools/sampling.py)
import sys, os, shutil
from PIL import Image, ImageDraw, ImageFont

IN, OUT = sys.argv[1], sys.argv[2]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1500

def load (name, crop = None, zoom = 1):
    """crop : (x, y, w, h) in the image ; zoom : enlargement, nearest neighbour"""
    im = Image.open (f'{IN}/{name}.png').convert ('RGB')
    if crop:
        x, y, w, h = crop
        im = im.crop ((x, y, x + w, y + h))
    if zoom != 1:
        im = im.resize ((im.width * zoom, im.height * zoom), Image.NEAREST)
    return im

def sheet (name, tiles, ncol = 2):
    """tiles : (image, caption)"""
    pad, cap = 10, 30
    tw = (ROW - (ncol + 1) * pad) // ncol
    imgs = []
    for im, c in tiles:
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

sheet ('zoom', [(load ('dens_xyz_10'), 'fov 10'),
                (load ('dens_xyz_3'), 'fov 3'),
                (load ('dens_ll_10'), 'LATLON, fov 10'),
                (load ('dens_xyz_10', (300, 300, 200, 200), 4), 'fov 10, centre enlarged 4 times')])

C = (200, 150, 400, 400)
sheet ('sampling_maps', [(load ('samp_G25', C), '0.25° lat/lon'),
                         (load ('samp_EUR', C), '0.1° lat/lon, Europe (eurat01)'),
                         (load ('samp_T499', C), 'reduced Gaussian T499'),
                         (load ('samp_T1798', C), 'reduced Gaussian T1798')], ncol = 4)
shutil.copy (f'{IN}/sampling.png', f'{OUT}/sampling.png')

sheet ('stretched', [(load ('rot_france'), 'near the pole of stretching (France)'),
                     (load ('rot_antipode'), 'at the antipode (New Zealand)')])
sheet ('rotation', [(load ('rot_zoom'), 'off Brittany, both grids at every grid point')], ncol = 1)

sheet ('latlon', [(load ('seam_ll'), 'LATLON, whole map'),
                  (load ('seam_ll', (250, 5, 500, 110), 3), 'top of the map, enlarged 3 times')], ncol = 1)

B = (330, 330, 130, 130)
sheet ('barbs', [(load ('jet_barb', B, 4), 'default levels (0 5 10 15 20 25)'),
                 (load ('jet_barb_lev4', B, 4), 'levels 0 10 20 30'),
                 (load ('jet_barb_lev8', B, 4), 'levels 0 5 ... 35'),
                 (load ('barb_calm', (0, 0, 200, 200), 3), 'weak winds (950 hPa)')], ncol = 4)
sheet ('zoom_grid', [(load ('jet_barb'), 'fov 2'),
                     (load ('jet_zoom'), 'fov 0.6 (grid 0.5°)')])

sheet ('missing', [(load ('miss_uv'), 'u and v missing in the box')], ncol = 1)
sheet ('norm', [(load ('norm_cbar'), 'norm, palette cold_hot'),
                (load ('norm_landscape'), 'same, with --landscape.on'),
                (load ('shared_alone'), 'norm alone, frame 5'),
                (load ('shared_mask'), 'same, after a scalar field with a mask, frame 5')])

K = (300, 300, 150, 150)
sheet ('kinds', [(load ('kind0', K, 4), 'kind 0 (default)'),
                 (load ('kind1', K, 4), 'kind 1'),
                 (load ('kind2', K, 4), 'kind 2'),
                 (load ('kind1_fill', K, 4), 'kind 1, fill.on'),
                 (load ('kind0_head', K, 4), 'kind 0, head_size 0.3'),
                 (load ('kind0_fixed', K, 4), 'kind 0, fixed.on')], ncol = 3)
