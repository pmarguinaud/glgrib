#!/usr/bin/env python3
# Random sections on several grids : number of pieces per section, uncovered parts of the arc.
# usage (from the top of the tree) : gaps.py OUTDIR
import sys, os, subprocess, random, math
sys.path.insert (0, os.path.dirname (__file__))
from parse_debug import parse, coverage

OUT = sys.argv[1]
GRIDS = {
  't31c2.4 (stretched gaussian)': 'share/glgrib/testdata/t31c2.4/Z.grb',
  't479 (gaussian)':              'share/glgrib/testdata/t479/Z.grb',
  'glob025 (lat/lon 0.25)':       'share/glgrib/testdata/glob025/pl_1000_t.grib2',
}
random.seed (1)
lons = [round (random.uniform (-180, 180), 2) for i in range (41)]
lats = [round (math.degrees (math.asin (random.uniform (-1, 1))), 2) for i in range (41)]

res = {}
md = ['| Grid | Sections | 1 piece | 2 pieces | Arc not covered |', '|---|---:|---:|---:|---|']
for name, path in GRIDS.items ():
    log = f'{OUT}/gaps_{os.path.basename (os.path.dirname (path))}.txt'
    cmd = ['./bin/glgrib', '--field[0].type', 'VERTICAL', '--field[0].vertical.debug.on',
           '--field[0].vertical.lon'] + [str (x) for x in lons] + ['--field[0].vertical.lat'] + [str (x) for x in lats] + \
          ['--field[0].path', path, path, '--render.offscreen.on', '--render.offscreen.frames', '1',
           '--render.offscreen.format', f'{OUT}/gaps_%N.png']
    with open (log, 'w') as fh:
        subprocess.run (cmd, stdout = fh, stderr = subprocess.STDOUT)
    secs = parse (log, lons, lats)
    rows = []
    for n in range (len (lons) - 1):
        s = secs.get (n)
        if s is None:
            rows.append ((n, 0, None))
            continue
        g = coverage (s)
        rows.append ((n, len (s['pieces']), sum (b - a for a, b in g)))
    res[name] = rows
    np_ = [r[1] for r in rows]
    gp = [r[2] for r in rows if r[2] is not None]
    bad = [(n, round (g, 3)) for n, k, g in rows if (g is not None) and (g > 1e-4)]
    md.append (f'| {name} | {len (rows)} | {np_.count (1)} | {np_.count (2)} | ' +
               (', '.join (f'section {n} : {100 * g:.0f} %' for n, g in bad) if bad else 'none') + ' |')
    print (f'{name}: sections {len (rows)}, pieces 1:{np_.count (1)} 2:{np_.count (2)} >2:{sum (1 for x in np_ if x > 2)}, '
           f'with uncovered part: {sum (1 for x in gp if x > 1e-4)}, max uncovered fraction {max (gp):.4f}')

open (f'{OUT}/gaps.md', 'w').write ('\n'.join (md) + '\n')
