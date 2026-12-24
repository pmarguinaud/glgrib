#!/usr/bin/env python3
# Usage: pixdiff.py A.png B.png : number of pixels that differ
import sys
from PIL import Image, ImageChops
a = Image.open (sys.argv[1]).convert ('RGB')
b = Image.open (sys.argv[2]).convert ('RGB')
d = ImageChops.difference (a, b).convert ('L').point (lambda v: 255 if v else 0)
print ('%s vs %s: %d pixels differ' % (sys.argv[1], sys.argv[2], d.histogram ()[255]))
