# Largest distance (degrees) between the points of a polygon of a GSHHG file and
# the bounds of its header ; longitudes stored from 0 to 360, polygons crossing
# Greenwich have west < 0 and their points beyond east stand for x - 360
# python3 -I bbox.py FILE.b ... : prints FILE DEVIATION
import sys, struct
import numpy as np
for f in sys.argv[1:]:
    data = open(f, 'rb').read()
    pos = 0; worst = 0
    while pos < len(data):
        h = struct.unpack('>11i', data[pos:pos+44]); pos += 44
        n = h[1]; w, e, s, no = h[3:7]
        p = np.frombuffer(data[pos:pos+8*n], dtype='>i4').reshape(n, 2).astype(np.int64); pos += 8*n
        x = p[:,0]; y = p[:,1]
        if w < 0:
            x = np.where(x > e, x - 360000000, x)
        worst = max(worst, w - x.min(), x.max() - e, s - y.min(), y.max() - no)
    print(f.split('/')[-1], worst / 1e6)
