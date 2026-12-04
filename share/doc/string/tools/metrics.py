#!/usr/bin/env python3
# Font metrics as computed by glGrib::Font::setup : cells delimited by red lines (row h-2 and
# column 1 of the bitmap), descent posb (blank rows below 'i'), ascent gap posu (blank rows
# above 'F'), aspect of a cell; usage : metrics.py share/glgrib/fonts/*.bmp
import sys
import numpy as np
from PIL import Image

def cmap (c, nx):
    c = ord (c)
    ix = (c - 32) % 16
    iy = 5 - (c - 32) // 16
    return iy * nx + ix

print ('| Atlas | size | cells | cell (pixels) | aspect | posb | posu | cap height |')
print ('|---|---|---|---|---|---|---|---|')
for f in sys.argv[1:]:
    im = np.asarray (Image.open (f).convert ('RGB'))[::-1]     # bottom-up, as Bitmap ()
    h, w, _ = im.shape
    red = (im[:,:,0] == 255) & (im[:,:,1] == 0) & (im[:,:,2] == 0)
    ioff = [i + 1 for i in range (w) if red[h-2, i]]
    joff = [j + 1 for j in range (h) if red[j, 1]]
    nx, ny = len (ioff) - 1, len (joff) - 1
    rgb = im[:,:,0].copy ()
    rgb[red] = 255
    def gap (c, below):
        r = cmap (c, nx); ix = r % nx; iy = r // nx
        rows = range (joff[iy], joff[iy+1]) if below else range (joff[iy+1] - 1, joff[iy], -1)
        for j in rows:
            if (rgb[j, ioff[ix]:ioff[ix+1]] < 200).any ():
                return (j - joff[iy]) if below else (joff[iy+1] - 1 - j)
        return 0
    ch = joff[1] - joff[0]
    posb = gap ('i', True) / ch
    posu = gap ('F', False) / ch
    aspect = (w / nx) / (h / ny)
    print (f'| `{f.split("/")[-1]}` | {w} x {h} | {nx} x {ny} | {w/nx:.1f} x {h/ny:.1f} | {aspect:.3f} | {posb:.3f} | {posu:.3f} | {1-posb-posu:.3f} |')
