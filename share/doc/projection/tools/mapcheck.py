#!/usr/bin/env python3
"""Checks of the plane projections (MAPS.md), about 30 s :
1. formulas (C++) against PROJ, and round trips;
2. shaders against the C++ code : the points of a graticule, placed by View, must be on its lines in the picture;
3. passes : a picture drawn with all the passes (View::isPassNeeded replaced) must be the same.
Usage, from the top of the source tree : python3 share/doc/projection/tools/mapcheck.py [BUILD, default: build]
BUILD holds bin/glgrib and lib/libglGrib.so. Needs PROJ (command proj), ImageMagick, numpy, Pillow."""

import concurrent.futures, os, random, subprocess, sys, tempfile
import numpy as np
from PIL import Image

TOP = os.getcwd()
BUILD = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else 'build')
HERE = os.path.dirname(os.path.abspath(__file__))
FIELD = 'share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb'
ENV = dict(os.environ, GLGRIB_PREFIX=TOP)
ENV.pop('DISPLAY', None)
W, H = 800, 600
failed = []

NOPASS = '''#include "glGrib/View.h"
#include <cstdio>
bool glGrib::View::isPassNeeded (int) const
{
  static bool said = false;
  if (! said) fprintf (stderr, "ALL PASSES\\n");
  return said = true;
}
'''


def check(ok, text):
    print('  ' + ('ok    ' if ok else 'FAILED') + ' ' + text)
    if not ok:
        failed.append(text)


def run(cmd, **k):
    return subprocess.run(cmd, capture_output=True, text=True, stdin=k.pop('stdin', subprocess.DEVNULL), **k)


def glgrib(png, args, env=ENV):
    return run([BUILD + '/bin/glgrib', '--render.offscreen.on', '--render.offscreen.metadata.off', '--render.antialiasing.off',
                '--render.offscreen.format', png] + args, env=env, cwd=TOP)


def table(text):
    return np.array([[float(x.replace('*', 'nan')) for x in l.split()] for l in text.splitlines()])


def formulas(tmp):
    # type, parallels, central meridian, PROJ, tolerance (relative beyond 1 Earth radius), tolerance of the round trip
    cases = [('LATLON', 45, 45, 10, 'eqc +lon_0=10', 1e-5, 1e-5),
             ('MERCATOR', 45, 45, 10, 'merc +lon_0=10', 1e-5, 1e-5),
             ('MOLLWEIDE', 45, 45, 10, 'moll +lon_0=10', 1e-5, 1e-5),
             ('ROBINSON', 45, 45, 10, 'robin +lon_0=10', 2.5e-3, 1e-5),   # Polynomials instead of a table
             ('COLLIGNON', 45, 45, 10, 'collg +lon_0=10', 1e-5, 1e-5),
             ('BONNE', 60, 60, 0, 'bonne +lat_1=60', 1e-5, 1e-5),
             ('BONNE', -30, -30, 20, 'bonne +lat_1=-30 +lon_0=20', 1e-5, 1e-5),
             ('LAMBERT', 43, 62, 10, 'lcc +lat_1=43 +lat_2=62 +lat_0=52.5 +lon_0=10', 1e-5, 1e-5),
             ('LAMBERT', -20, -50, 10, 'lcc +lat_1=-20 +lat_2=-50 +lat_0=-35 +lon_0=10', 1e-5, 1e-5),
             ('LAMBERT', 46.7, 46.7, 2, 'lcc +lat_1=46.7 +lat_0=46.7 +lon_0=2', 1e-5, 1e-5),
             ('LAMBERT_AZIMUTHAL', 52, 0, 10, 'laea +lat_0=52 +lon_0=10', 1e-4, 5e-3),  # Close to the antipode
             ('LAMBERT_AZIMUTHAL', 0, 0, 10, 'laea +lat_0=0 +lon_0=10', 1e-4, 5e-3)]
    print('Formulas against PROJ (sphere of radius 1)')
    for t, lat1, lat2, lonc, proj, tol, tolrt in cases:
        r = run([tmp + '/mapcheck', 'map', t, str(lat1), str(lat2), str(lonc)], env=ENV)
        m = table(r.stdout)
        q = table(subprocess.run(['proj', '-f', '%.9f', '+R=1'] + ('+proj=' + proj).split(), capture_output=True, text=True,
                                 input='\n'.join('%f %f' % (u, v) for u, v in m[:, :2])).stdout)
        e = np.nanmax(np.hypot(*(m[:, 2:4] - q).T) / np.maximum(1, np.hypot(*q.T)))
        rt = float(r.stderr.split()[-1])
        check(e < tol and rt < tolrt, f'{t:18s} {lat1:5} {lat2:5} error {e:.1e}, round trip {rt:.1e}')


def shaders(tmp):
    print('Shaders against the C++ code (points of the graticule on its lines, within 2 pixels)')
    views = ((0, 20, 45, 0, 0, 50, 60), (40, 45, 12, 25, 10, 45, 45), (-60, -30, 20, 0, -70, -30, -40))
    for t in ('LATLON', 'MERCATOR', 'POLAR_NORTH', 'MOLLWEIDE', 'ROBINSON', 'COLLIGNON', 'BONNE', 'LAMBERT', 'LAMBERT_AZIMUTHAL'):
        for v in views:
            lon, lat, fov, roll, lonc, lat1, lat2 = map(str, v)
            r = run([tmp + '/mapcheck', 'view', t, lon, lat, fov, roll, lonc, lat1, lat2, str(W), str(H)], env=ENV)
            n, e = r.stderr.split()[-2:]
            p = table(r.stdout)
            png = tmp + '/grid.png'
            glgrib(png, ['--render.width', str(W), '--render.height', str(H), '--landscape.off', '--grid.on', '--grid.dlat', '10',
                         '--grid.dlon', '10', '--grid.interval', '1', '--view.projection', t, '--view.lon', lon, '--view.lat', lat,
                         '--view.fov', fov, '--view.roll', roll, '--view.meridian.on', '--view.meridian.lon', lonc,
                         '--view.parallels.on', '--view.parallels.lat1', lat1, '--view.parallels.lat2', lat2])
            im = np.array(Image.open(png).convert('RGB')).astype(int)
            line = (im[:, :, 1] > 100) & (im[:, :, 0] < 100)
            x, y = p[:, 0], H - p[:, 1]
            inside = (x > 3) & (x < W - 4) & (y > 3) & (y < H - 4)
            # Points that are clipped
            la, dl = np.radians(p[:, 3]), np.radians(p[:, 2] - v[4])
            if t in ('LATLON', 'MERCATOR'):
                inside &= abs(p[:, 3]) < 85
            elif t == 'LAMBERT_AZIMUTHAL':
                l0 = np.radians(v[5])
                inside &= np.sin(l0) * np.sin(la) + np.cos(l0) * np.cos(la) * np.cos(dl) > np.cos(np.radians(149))
            elif t == 'LAMBERT':
                inside &= p[:, 3] * np.sign(v[5]) > -60
            elif t == 'POLAR_NORTH':
                inside &= p[:, 3] > -60
            on = [line[int(b) - 2:int(b) + 3, int(a) - 2:int(a) + 3].any() for a, b in zip(x[inside], y[inside])]
            check(all(on) and len(on) > 100 and float(e) < 0.05,
                  f'{t:18s} lon {lon:>4s} lat {lat:>4s} fov {fov:>3s} : {sum(on)}/{len(on)}, picking of {n} pixels within {float(e):.3f} pixel')


def passes(tmp):
    print('Passes : the same picture when none is skipped')
    random.seed(3)
    types = ['LATLON', 'MERCATOR', 'MOLLWEIDE', 'ROBINSON', 'COLLIGNON', 'BONNE', 'LAMBERT']
    views = []
    for i in range(105):
        t = types[i % len(types)]
        a = ['--view.projection', t, '--view.lon', random.randint(-179, 179), '--view.lat', random.randint(-80, 80),
             '--view.fov', random.choice([3, 8, 15, 30]), '--view.roll', random.choice([0, 0, 30, 90, 200])]
        if random.random() < 0.7:
            a += ['--view.meridian.on', '--view.meridian.lon', random.randint(-179, 179)]
        if t in ('BONNE', 'LAMBERT') and random.random() < 0.7:
            lat1, lat2 = random.choice([(20, 40), (45, 45), (60, 40), (-35, -60)])
            a += ['--view.parallels.on', '--view.parallels.lat1', lat1, '--view.parallels.lat2', lat2]
        views.append((i, [str(x) for x in a]))

    def one(v):
        i, a = v
        png = [f'{tmp}/{i}{c}.png' for c in 'ab']
        a = ['--render.width', '400', '--render.height', '300', '--field[0].path', FIELD, '--field[0].scale', '1', '--coast.on', '--grid.on'] + a
        r = [glgrib(png[0], a), glgrib(png[1], a, dict(ENV, LD_PRELOAD=tmp + '/nopass.so'))]
        d = run(['compare', '-metric', 'AE', *png, 'null:']).stderr
        return 'ALL PASSES' in r[1].stderr and not r[0].returncode and d.split()[:1] == ['0'], ' '.join(a[11:])

    with concurrent.futures.ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as ex:
        r = list(ex.map(one, views))
    for ok, a in r:
        if not ok:
            check(False, a)
    check(all(ok for ok, _ in r), f'{sum(ok for ok, _ in r)}/{len(r)} views')


with tempfile.TemporaryDirectory() as tmp:
    open(tmp + '/nopass.cc', 'w').write(NOPASS)
    for src, out, opt in ((HERE + '/mapcheck.cc', '/mapcheck', []), (tmp + '/nopass.cc', '/nopass.so', ['-shared', '-fPIC'])):
        subprocess.run(['g++', '-std=c++17', '-O2', '-I' + TOP + '/include', src, '-o', tmp + out] + opt
                       + ['-L' + BUILD + '/lib', '-lglGrib', '-Wl,-rpath,' + BUILD + '/lib'], check=True)
    formulas(tmp)
    shaders(tmp)
    passes(tmp)
print('Failed : %d' % len(failed))
sys.exit(1 if failed else 0)
