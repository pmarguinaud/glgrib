#!/usr/bin/env python3
# Random sections on 4 grids, and chained short sections (0.01 to 1 degree) : pieces per section, end points
# found, points that go backwards along the arc. Needs the debug output of the walk (9 decimals).
# usage (from the top of the tree) : walk_stress.py OUTDIR
# Random sections; check the points of each piece go forward along the arc, and the end points
import sys, os, subprocess, random, math
sys.path.insert (0, 'share/doc/vertical/tools')
from parse_debug import parse
S = sys.argv[1]
random.seed (2)
cases = {
  'glob025': ('share/glgrib/testdata/glob025/pl_1000_t.grib2', lambda: (random.randint (-720, 720) / 4, random.randint (-360, 360) / 4)),
  't479':    ('share/glgrib/testdata/t479/Z.grb', lambda: (round (random.uniform (-180, 180), 3), math.degrees (math.asin (random.uniform (-1, 1))))),
  't31c2.4': ('share/glgrib/testdata/t31c2.4/Z.grb', lambda: (round (random.uniform (-180, 180), 3), math.degrees (math.asin (random.uniform (-1, 1))))),
  'aro2.5':  ('share/glgrib/testdata/aro2.5/SURFTEMPERATURE.grb', lambda: (random.uniform (-12, 16), random.uniform (35, 56))),
  'short':   ('share/glgrib/testdata/glob025/pl_1000_t.grib2', None),
}
for name, (path, gen) in cases.items ():
    if gen is None:   # short sections, 0.01 to 1 degree, in pairs separated by 9999
        lo, la = random.uniform (-180, 180), random.uniform (-60, 60)
        lons, lats = [lo], [la]
        for i in range (100):
            d = 10 ** random.uniform (-2, 0); az = random.uniform (0, 2 * math.pi)
            lo, la = lo + d * math.sin (az) / math.cos (math.radians (la)), la + d * math.cos (az)
            lons.append (lo); lats.append (la)
    else:
        P = [gen () for i in range (201)]
        lons = [p[0] for p in P]; lats = [p[1] for p in P]
    log = f'{S}/stress_{name}.txt'
    cmd = ['./bin/glgrib', '--field[0].type', 'VERTICAL', '--field[0].vertical.debug.on',
           '--field[0].vertical.lon'] + [str (x) for x in lons] + ['--field[0].vertical.lat'] + [str (x) for x in lats] + \
          ['--field[0].path', path, path, '--render.offscreen.on', '--render.offscreen.frames', '1',
           '--render.offscreen.format', f'{S}/stress_%N.png']
    with open (log, 'w') as fh:
        subprocess.run (cmd, stdout = fh, stderr = subprocess.STDOUT)
    secs = parse (log, lons, lats)
    nsec = sum (1 for i in range (len (lons) - 1) if lons[i] < 999 and lons[i + 1] < 999)
    back = pieces = ends = 0
    for n, s in secs.items ():
        pieces += len (s['pieces'])
        T = math.acos (max (-1, min (1, float (sum (s['xyz1'] * s['xyz2'])))))
        for p in s['pieces']:
            ts = [q[0] * T for q in p]
            back += sum (1 for a, b in zip (ts[:-1], ts[1:]) if b < a - 1e-6)
            ends += sum (1 for q in p if q[2] == 'end')
    bad = [n for n, s in secs.items () if len (s['pieces']) != 1 or sum (1 for p in s['pieces'] for q in p if q[2] == 'end') != 2]
    print (f'{name}: sections {nsec}, walked {len (secs)}, pieces {pieces}, end points {ends}, steps backwards {back}; not 1 piece with 2 ends: {bad[:12]}')
