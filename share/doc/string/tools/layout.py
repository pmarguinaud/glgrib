#!/usr/bin/env python3
# Diagram of String::setup : letter quads, baseline, cap height and the nine alignment anchors
# (metrics of fonts/08.bmp); usage : layout.py OUTPUT.png
import sys
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt
import numpy as np
from PIL import Image
from matplotlib.patches import Rectangle

s, aspect, posb, posu = 1.0, 0.545, 0.241, 0.121
dx, dy = s * aspect, s
pb, pu = dy * posb, dy * posu
dym = dy - pu - pb
text = 'Fig'
n = len (text)
x0, y0 = 0.0, 0.0          # SW anchor : left end of the baseline
yy = y0 - pb               # bottom of the quads

# Glyph cells of fonts/08.bmp (cells delimited by the red lines, as Font::setup)
atlas = np.asarray (Image.open ('share/glgrib/fonts/08.bmp').convert ('RGB'))
H, W, _ = atlas.shape
red = (atlas[:,:,0] == 255) & (atlas[:,:,1] == 0) & (atlas[:,:,2] == 0)
gray = atlas[:,:,0].copy (); gray[red] = 255
ioff = [i + 1 for i in range (W) if red[1, i]]          # top row (image top-down)
joff = [j + 1 for j in range (H) if red[j, 1]]

def glyph (c):
    k = ord (c) - 32
    ix, iy = k % 16, k // 16                             # row from the top of the image
    return gray[joff[iy]:joff[iy+1]-1, ioff[ix]:ioff[ix+1]-1]

fig, ax = plt.subplots (figsize = (8, 4.6))
for i, c in enumerate (text):
    ax.add_patch (Rectangle ((x0 + i * dx, yy), dx, dy, fill = False, ec = 'tab:blue', lw = 1.2))
    ax.imshow (glyph (c), cmap = 'gray', vmin = 0, vmax = 255, alpha = 0.6,
               extent = (x0 + i * dx, x0 + (i + 1) * dx, yy, yy + dy), zorder = 0)
    ax.text (x0 + i * dx + 0.02, yy + 0.02, f'quad {i}\n(xx, yy, dx, dy)', fontsize = 7, color = 'tab:blue', va = 'bottom')

L = n * dx
ax.axhline (y0, color = 'tab:red', lw = 1, ls = '--'); ax.text (L + 0.45, y0 + 0.02, 'baseline', color = 'tab:red', va = 'center')
ax.axhline (y0 + dym, color = 'tab:green', lw = 1, ls = '--'); ax.text (L + 0.45, y0 + dym + 0.02, 'cap top', color = 'tab:green', va = 'center')
ax.annotate ('', (L + 0.02, yy), (L + 0.02, y0), arrowprops = dict (arrowstyle = '<->'))
ax.text (L + 0.05, yy + pb / 2, 'posb (from i)', va = 'center', fontsize = 8)
ax.annotate ('', (L + 0.02, y0 + dym), (L + 0.02, yy + dy), arrowprops = dict (arrowstyle = '<->'))
ax.text (L + 0.05, y0 + dym + pu / 2, 'posu (from F)', va = 'center', fontsize = 8)

# Anchors : the string is moved so that its anchor point falls on (x, y)
anchors = {'SW': (0, 0), 'S': (L / 2, 0), 'SE': (L, 0),
           'W': (0, dym / 2), 'C': (L / 2, dym / 2), 'E': (L, dym / 2),
           'NW': (0, dym), 'N': (L / 2, dym), 'NE': (L, dym)}
for k, (ax_, ay_) in anchors.items ():
    ax.plot (x0 + ax_, y0 + ay_, 'o', color = 'k', ms = 5)
    ax.text (x0 + ax_ - 0.04, y0 + ay_ + 0.03, k, fontsize = 9, ha = 'right', weight = 'bold')

ax.set_xlim (-0.3, L + 0.75); ax.set_ylim (yy - 0.1, yy + dy + 0.1)
ax.set_aspect ('equal'); ax.axis ('off')
ax.set_title ('String::setup : one quad per letter; anchor points of the nine alignments', fontsize = 10)
fig.tight_layout ()
fig.savefig (sys.argv[1], dpi = 130)
