#!/usr/bin/env python3
# Usage: montage.py OUT.png COLS SIZE DIR:LABEL...  (DIR/TEST_0000.png, or a PNG file)
import sys, os
from PIL import Image, ImageDraw
out, cols, size = sys.argv[1], int (sys.argv[2]), int (sys.argv[3])
items = [a.split (':', 1) for a in sys.argv[4:]]
rows = (len (items) + cols - 1) // cols
W = Image.new ('RGB', (cols * size, rows * (size + 22)), 'white')
d = ImageDraw.Draw (W)
for i, (p, label) in enumerate (items):
    f = p if p.endswith ('.png') else sorted (f for f in os.listdir (p) if f.startswith ('TEST_'))[-1]
    if not p.endswith ('.png'):
        f = os.path.join (p, f)
    im = Image.open (f).convert ('RGB').resize ((size, size))
    x, y = (i % cols) * size, (i // cols) * (size + 22)
    W.paste (im, (x, y + 22))
    d.text ((x + 4, y + 4), label, fill = 'black')
W.save (out)
