#!/usr/bin/env python3
# Lat/lon box of the points of the first field of a GRIB file, as expected from
# --coast.lines.fit.on : computed here from all the grid points (grib_get_data),
# independently of glgrib (which uses the grid parameters or the boundary).
# Prints the options --coast.lines.lonmin/lonmax/latmin/latmax with the margin,
# or "none" for a global grid.
#
# fieldbox.py FILE [MARGIN] [PREFIX]

import subprocess
import sys

path = sys.argv[1]
margin = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0
prefix = sys.argv[3] if len(sys.argv) > 3 else '--coast.lines'

out = subprocess.run(['grib_get_data', '-w', 'count=1', path], capture_output=True, text=True, check=True).stdout
lat, lon = [], []
for line in out.splitlines()[1:]:
    w = line.split()
    if len(w) < 3:
        continue
    lat.append(float(w[0]))
    lon.append(((float(w[1]) + 180.0) % 360.0) - 180.0)

latmin, latmax = min(lat), max(lat)
lon = sorted(set(lon))
gap, west = lon[0] + 360.0 - lon[-1], lon[0]
for a, b in zip(lon, lon[1:]):
    if b - a > gap:
        gap, west = b - a, b
alllon = gap < 5.0
south, north = max(-90.0, latmin - margin), min(90.0, latmax + margin)
alllon = alllon or (360.0 - gap + 2 * margin >= 360.0)
if alllon and south <= -90.0 and north >= 90.0:
    print('none')
    sys.exit(0)
if alllon:
    lonmin, lonmax = -180.0, 180.0
else:
    lonmin, lonmax = west - margin, west + 360.0 - gap + margin
print('%s.lonmin %.4f %s.lonmax %.4f %s.latmin %.4f %s.latmax %.4f'
      % (prefix, lonmin, prefix, lonmax, prefix, south, prefix, north))
