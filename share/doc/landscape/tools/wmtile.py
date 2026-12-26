# Web Mercator tiles with stripes, for check.sh (G11 : texture coordinates in double precision)
# wmtile.py make DIR LON LAT L : a tile of level L at (LON, LAT) with vertical (.v.png) and horizontal
#   (.h.png) stripes of 16 texels ; prints the file prefix and the centre of the tile (lon, lat)
# wmtile.py measure IMG v|h LAT L : largest distance (m) of the stripe edges from a regular grid
# wmtile.py centre IMG LAT L : distance (m) between the centre of the tile and the centre of the image
import sys
import math
import numpy as np
from PIL import Image
if sys.argv[1] == 'make':
    d, lon, lat, L = sys.argv[2], float (sys.argv[3]), float (sys.argv[4]), int (sys.argv[5])
    N = 2 ** L
    ix = int ((lon + 180) / 360 * N)
    iy = int ((1 - math.log (math.tan (math.pi / 4 + math.radians (lat) / 2)) / math.pi) / 2 * N)
    a = np.zeros ((256, 256, 3), 'uint8'); a[:] = (255, 255, 255)
    for i in range (0, 256, 32):
        a[:, i:i+16] = (255, 0, 0)
    f = '%s/WebMercator_%05d_%05d_%05d_%05d_%05d' % (d, L, iy, ix, iy, ix)
    Image.fromarray (a).save (f + '.v.png')
    Image.fromarray (a.transpose (1, 0, 2).copy ()).save (f + '.h.png')
    lonc = (ix + 0.5) / N * 360 - 180
    latc = math.degrees (math.atan (math.sinh (math.pi * (1 - 2 * (iy + 0.5) / N))))
    print (f, repr (lonc), repr (latc))
    sys.exit (0)
im = np.asarray (Image.open (sys.argv[2]).convert ('RGB')).astype (int)
if sys.argv[1] == 'centre':
    lat, L = math.radians (float (sys.argv[3])), int (sys.argv[4])
    y, x = np.nonzero (im[:, :, 0] > 128)
    # The tile is 2 pi a cos (lat) / 2^L wide
    mpx = 2 * math.pi * 6371229 * math.cos (lat) / 2 ** L / (x.max () - x.min () + 1)
    cx, cy = (x.max () + x.min () + 1) / 2, (y.max () + y.min () + 1) / 2
    print ('%.2f' % (math.hypot (cx - im.shape[1] / 2, cy - im.shape[0] / 2) * mpx))
    sys.exit (0)
lat, L = math.radians (float (sys.argv[4])), int (sys.argv[5])
if sys.argv[3] == 'h':
    im = im.transpose (1, 0, 2)
red = (im[:, :, 0] > 128) & (im[:, :, 1] < 128)
tile = (im[:, :, 0] > 128)
rows = [r for r in range (im.shape[0]) if tile[r].sum () > 0.9 * tile.sum (axis = 1).max ()][5:-5]
E = []
for r in rows:
    c = np.nonzero (tile[r])[0]
    E.append (np.nonzero (np.diff (red[r, c[0]:c[-1]+1].astype (int)))[0] + c[0])
n = min (len (e) for e in E)
E = np.array ([e[:n] for e in E], float)
# 16 texels between two edges ; a texel = 2 pi a cos (lat) / 2^L / 256
mpx = (2 * math.pi * 6371229 * math.cos (lat) / 2 ** L / 256) * 16 / np.diff (E.mean (axis = 0)).mean ()
# Edge j of row r against a bilinear fit a + b j + c r + d r j (a regular grid seen in perspective)
J, Y = np.meshgrid (np.arange (n, dtype = float), np.array (rows, float))
A = np.stack ([np.ones (J.size), J.ravel (), Y.ravel (), (J * Y).ravel ()], axis = 1)
c = np.linalg.lstsq (A, E.ravel (), rcond = None)[0]
print ('%.2f' % (np.abs (E.ravel () - A @ c).max () * mpx))
