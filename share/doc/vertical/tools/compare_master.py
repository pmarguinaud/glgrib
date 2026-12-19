#!/usr/bin/env python3
# Figures of share/doc/vertical/DIFFS.md from the images of compare_master.sh.
# usage : compare_master.py DIR OUTDIR
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

DIR, OUT = sys.argv[1], sys.argv[2]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
ROW = 1800

def load (v, n):
    p = f'{DIR}/{v}/{n}.png'
    return Image.open (p).convert ('RGB') if os.path.exists (p) else None

def blank (like, text):
    im = Image.new ('RGB', like.size, (235, 235, 235))
    dr = ImageDraw.Draw (im)
    F = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', max (16, like.width // 30))
    dr.multiline_text ((like.width // 12, like.height // 2 - like.width // 20), text, font = F, fill = 'black')
    return im

def diff (A, B):
    """Difference map; pixels that differ, and differ by more than 30 levels."""
    a = np.asarray (A).astype (int)
    b = np.asarray (B).astype (int)
    d = np.abs (a - b).max (axis = 2)
    base = (0.35 * b.mean (axis = 2)).astype (np.uint8)
    img = np.stack ([base, base, base], axis = 2)
    img[d > 0] = [255, 150, 40]
    img[d > 30] = [255, 30, 30]
    return Image.fromarray (img), int ((d > 0).sum ()), int ((d > 30).sum ()), d.size

def sheet (name, tiles, ncol = 3):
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

# Zooms (x, y, width, height in the images of glgrib)
CROPS = {'verticallight': (440, 250, 220, 300), 'verticalrelief': (310, 40, 200, 90),
         'verticalhybrid': (240, 530, 300, 110), 'tempvertical3': (500, 0, 260, 380),
         'verticalcap': (440, 340, 300, 330)}

TESTS = [l.split ()[0] for l in open (f'{DIR}/tests.list')]
rows = []
for t in TESTS:
    new = load ('new', t)
    old = load ('old', t)
    tiles = []
    if old is not None:
        img, nd, nf, size = diff (old, new)
        rows.append ((t, 'same options', nd, nf, size))
        tiles = [(old, None, 'master'), (new, None, 'PR #23'),
                 (img, None, f'differ: {nd:,} px ({100 * nd / size:.2f} %); by > 30 (red): {nf:,}')]
    typed = load ('old', t + '_typed')
    if typed is not None:
        err = open (f'{DIR}/old/{t}.log').read ().strip ().splitlines ()[-1]
        err = err.replace ('Failed to parse options : ', '')
        unknown = err.replace ('Unknown option ', '').split ('.')[-2:]
        unknown = '.'.join (unknown)
        if typed.size == new.size:
            img, nd, nf, size = diff (typed, new)
            rows.append ((t, 'heights typed by hand in master', nd, nf, size))
            tiles += [(typed, None, f'master: {unknown} unknown, heights typed by hand'), (new, None, 'PR #23'),
                      (img, None, f'differ: {nd:,} px ({100 * nd / size:.2f} %); by > 30 (red): {nf:,}')]
    if t in CROPS:
        tiles += [(im, CROPS[t], c.split (';')[0].replace ('differ', 'zoom, differ') if c.startswith ('differ') else 'zoom, ' + c)
                  for im, crop, c in tiles[:3]]
    sheet (t, tiles)

with open (f'{OUT}/diffs.md', 'w') as fh:
    fh.write ('| Test | Master run with | Pixels | Differ | By more than 30 |\n|---|---|---:|---:|---:|\n')
    for t, how, nd, nf, size in rows:
        fh.write (f'| `{t}` | {how} | {size:,} | {nd:,} ({100 * nd / size:.2f} %) | {nf:,} |\n')
