#!/usr/bin/env python3
# Figures of share/doc/vector/FIXES.md : before (master) and after (branch vector-fixes)
# usage : fixes.py BEFORE AFTER OUTDIR
#   BEFORE, AFTER : outputs of "tools/run.sh DIR sampling missing shared fixes" with each build,
#   AFTER also holds sampling_fix.png from tools/sampling.py
import sys, os
from PIL import Image, ImageDraw, ImageFont

B, A, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs (OUT, exist_ok = True)
FONT = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
MONO = ImageFont.truetype ('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', 20)
ROW = 1500

def load (d, name):
    """the image, or when glgrib failed, a panel with the end of its log and its exit code"""
    p = f'{d}/{name}.png'
    if os.path.exists (p) and os.path.getsize (p) > 0:
        return Image.open (p).convert ('RGB')
    im = Image.new ('RGB', (800, 800), (40, 40, 40))
    dr = ImageDraw.Draw (im)
    log = open (f'{d}/{name}.log', errors = 'replace').read ().strip ().splitlines ()[-4:]
    tim = open (f'{d}/{name}.time').read ()
    rc = 'exit code 134 (abort)' if 'status 134' in tim else tim.splitlines ()[0]
    y = 300
    for l in ['no image', ''] + [l[i:i + 60] for l in log for i in range (0, len (l), 60)] + ['', rc]:
        dr.text ((30, y), l, font = MONO, fill = (255, 120, 120))
        y += 30
    return im

def sheet (name, tiles, ncol = 2):
    """tiles : (image, caption)"""
    pad, cap = 10, 30
    tw = (ROW - (ncol + 1) * pad) // ncol
    imgs = [(im.resize ((tw, round (im.height * tw / im.width)), Image.LANCZOS), c) for im, c in tiles]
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

sheet ('fix_missing', [(load (B, 'fix_v15'), 'master: v missing in a box, 1.5° grid'),
                       (load (A, 'fix_v15'), 'fixed: same'),
                       (load (B, 'miss_v'), 'master: v missing in a box, EURAT01'),
                       (load (A, 'miss_v'), 'fixed: same (identical to u and v missing)')])
sheet ('fix_land', [(load (B, 'fix_land'), 'master: norm under the landscape'),
                    (load (A, 'fix_land'), 'fixed: norm over the landscape')])
sheet ('fix_shared', [(load (B, 'shared_mask'), 'master: norm after a masked scalar field'),
                      (load (A, 'shared_mask'), 'fixed: same'),
                      (load (B, 'shared_alone'), 'master: norm alone'),
                      (load (A, 'shared_alone'), 'fixed: norm alone')])

C = (200, 150, 400, 400)
def crop (d, name):
    im = load (d, name)
    return im.crop ((C[0], C[1], C[0] + C[2], C[1] + C[3]))
sheet ('fix_sampling', [t for g, label in (('EUR', '0.1° lat/lon, Europe (eurat01)'),
                                           ('T1798', 'reduced Gaussian T1798'),
                                           ('T499', 'reduced Gaussian T499'),
                                           ('G25', '0.25° lat/lon'))
                          for t in ((crop (B, f'samp_{g}'), f'master: {label}'),
                                    (crop (A, f'samp_{g}'), f'fixed: {label}'))])
import shutil
shutil.copy (f'{A}/sampling_fix.png', f'{OUT}/sampling_fix.png')
