#!/usr/bin/env python3
# Pictures of master against the final version of the text work (text-unicode).
# usage : results.py DIR OUTDIR, where DIR holds M/ and F/ rendered by results.sh
# Each figure is a grid of tiles, two per row (crops of the rendered images, magnified), with captions.

import sys
from PIL import Image, ImageDraw, ImageFont

DIR, OUT = sys.argv[1], sys.argv[2]
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)

ROW = 1500  # Width of a row (pixels)

# Figure : list of tiles (version, scene, crop (x, y, w, h) or None, caption)
FIGURES = {
  'unicode'  : [('M', 'unicode', None, 'master'),
                ('F', 'unicode', None, 'final')],
  'large'    : [('M', 'large', (20, 40, 420, 220), 'master'),
                ('F', 'large', (20, 40, 420, 220), 'final')],
  'small'    : [('M', 'small', (0, 100, 200, 100), 'master'),
                ('F', 'small', (0, 100, 200, 100), 'final')],
  'default'  : [('M', 'default', (0, 0, 520, 360), 'master'),
                ('F', 'default', (0, 0, 520, 360), 'final')],
  'grid'     : [('M', 'default', (480, 520, 320, 200), 'master'),
                ('F', 'default', (480, 520, 320, 200), 'final')],
  'hilo'     : [('M', 'hilo', (409, 272, 40, 30), 'master'),
                ('F', 'hilo', (409, 272, 40, 30), 'final')],
  'cities'   : [('M', 'cities', (150, 200, 450, 320), 'master'),
                ('F', 'cities', (150, 200, 450, 320), 'final')],
  'halo'     : [('M', 'halo', (150, 200, 450, 320), 'master : box'),
                ('F', 'halo', (150, 200, 450, 320), 'final : halo')],
  'collision': [('M', 'europe', None, 'master'),
                ('F', 'europe', None, 'final, collision off (default)'),
                ('F', 'collision', None, 'final, collision on')],
  'window'   : [('M', 'window400', None, 'master, 400 px'),
                ('M', 'window1200', None, 'master, 1200 px'),
                ('F', 'window400', None, 'final, 400 px'),
                ('F', 'window1200', None, 'final, 1200 px')],
  'pole'     : [('M', 'pole', (250, 80, 300, 200), 'master'),
                ('F', 'pole', (250, 80, 300, 200), 'final')],
}

pad, cap = 10, 30
for name, tiles in FIGURES.items ():
    n = min (2, len (tiles))  # Two tiles per row
    tw = (ROW - (n + 1) * pad) // n
    imgs = []
    for v, s, crop, c in tiles:
        im = Image.open (f'{DIR}/{v}/{s}.png').convert ('RGB')
        if crop is not None:
            x, y, w, h = crop
            im = im.crop ((x, y, x + w, y + h))
        # Magnify with NEAREST (pixels visible), reduce with LANCZOS
        k = tw / im.width
        im = im.resize ((tw, round (im.height * k)), Image.NEAREST if k > 1 else Image.LANCZOS)
        imgs.append ((im, c))
    th = max (im.height for im, c in imgs)
    nrow = (len (imgs) + n - 1) // n
    row = Image.new ('RGB', (ROW, nrow * (pad + th + cap)), 'white')
    dr = ImageDraw.Draw (row)
    for i, (im, c) in enumerate (imgs):
        X = pad + (i % n) * (tw + pad)
        Y = (i // n) * (pad + th + cap)
        row.paste (im, (X, Y + pad))
        dr.text ((X, Y + pad + th + 4), c, font = FONT, fill = 'black')
    row.save (f'{OUT}/results_{name}.png')
