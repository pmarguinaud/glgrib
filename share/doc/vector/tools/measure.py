#!/usr/bin/env python3
# Real distance between the arrows chosen by Geometry*::sample, master and fixed (V1/V2),
# on Lambert grids and on a stretched rotated Gaussian grid
# usage (from the top of the tree) : measure.py OUTDIR
# writes OUTDIR/measure_lambert.png, OUTDIR/measure_stretched.png and prints a few values
import sys, json, subprocess, math
import numpy as np
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

OUT = sys.argv[1]
T = 'share/glgrib/testdata'
R = 6371.0 # km

def get (f, keys):
    out = subprocess.run (['grib_get', '-w', 'count=1', '-p', ','.join (keys), f],
                          capture_output = True, text = True).stdout.split ()
    return [float (x) for x in out]

def corners (f):
    """latitude, longitude of the first and of the last point"""
    out = subprocess.run (['grib_get_data', '-w', 'count=1', f], capture_output = True, text = True).stdout
    lines = out.strip ().splitlines ()
    a, b = lines[1].split (), lines[-1].split ()
    return float (a[0]), float (a[1]), float (b[0]), float (b[1])

# Lambert : the map scale is the same along x and y ; spacing = stride * Dx (Dy)
CACHE = {}
def lambert (f, level, fix):
    if f not in CACHE:
        CACHE[f] = get (f, ['Nx', 'Ny', 'DxInMetres', 'DyInMetres']), corners (f)
    (Nx, Ny, Dx, Dy), (la1, lo1, la2, lo2) = CACHE[f]
    Dlat, Dlon = math.radians (la2 - la1), math.radians (lo2 - lo1)
    lat = math.radians (la1 + la2) / 2
    lat_stride = max (1, int ((Ny * math.pi) / (level * Dlat)))
    if fix:
        lon_stride = max (1, round (lat_stride * Dy / Dx))
    else:
        lon_stride = max (1, int ((lat_stride * Dlat) / (Dlon * math.cos (lat))))
    return lon_stride * Dx / 1000, lat_stride * Dy / 1000

lam = [('AROME 2.5 km (aro2.5)', f'{T}/aro2.5/S090WIND.U.PHYS.grb'),
       ('AROME 1.3 km (aro1.3)', f'{T}/aro1.3/CLSVENT.ZONAL.grb'),
       ('small domain 2.5 km (aro_small)', f'{T}/aro_small/S041WIND.U.PHYS.grb'),
       ('8 km, southern hemisphere (aro_lambert)', f'{T}/aro_lambert/SURFTEMPERATURE.grb')]

fig, axs = plt.subplots (1, 2, figsize = (10, 3.8), sharey = True)
levels = np.arange (20, 2000, 2)
for ax, fix, title in ((axs[0], False, 'master'), (axs[1], True, 'fixed')):
    for name, f in lam:
        r = np.array ([lambert (f, l, fix) for l in levels])
        ax.plot (r[:, 1], r[:, 0] / r[:, 1], label = name, lw = 1.2)
    ax.axhline (1.0, color = 'grey', lw = 0.8, ls = ':')
    ax.set_xscale ('log')
    ax.set_xlabel ('N-S distance between arrows (km)')
    ax.set_title (title, fontsize = 10)
    ax.set_ylim (0, 1.6)
    ax.spines[['top', 'right']].set_visible (False)
axs[0].set_ylabel ('E-W distance / N-S distance')
axs[0].legend (frameon = False, fontsize = 8, loc = 'lower right')
fig.tight_layout ()
fig.savefig (f'{OUT}/measure_lambert.png', dpi = 150)

print ('Lambert, E-W / N-S distance (master -> fixed)')
for name, f in lam:
    for l in (100, 400, 1000):
        a, b = lambert (f, l, False), lambert (f, l, True)
        print (f'  {name:42s} level {l:5d}  N-S {a[1]:7.1f} km  E-W {a[0]:7.1f} -> {b[0]:7.1f} km'
               f'  ratio {a[0] / a[1]:4.2f} -> {b[0] / b[1]:4.2f}')

# Stretched rotated Gaussian grid : computational spacing times the map factor of the stretching
f = f'{T}/arpt1798_wind/+1.grb'
c = get (f, ['stretchingFactor'])[0]
pl = np.array (json.loads (subprocess.run (['grib_dump', '-j', '-w', 'count=1', '-p', 'pl', f],
               capture_output = True, text = True).stdout)['value'])
Nj = len (pl)
omc2, opc2 = 1 - 1 / c ** 2, 1 + 1 / c ** 2

def scale (lat):
    """real distance / distance in the computational grid"""
    s = math.sin (lat)
    return 1.0 / math.sqrt ((opc2 + s * omc2) ** 2 / (opc2 ** 2 - omc2 ** 2))

def latp (lat):
    """latitude, pole of stretching at the north"""
    s = math.sin (lat)
    return math.asin ((omc2 + s * opc2) / (opc2 + s * omc2))

def real (level):
    """V3 : rows and points chosen by real distance (GeometryGaussian::sample)"""
    lat_stride = max (1, int (Nj / level))
    dist = lat_stride * math.pi / Nj
    res, acc, last = [], dist, None
    for jlat in range (Nj):
        lat = math.pi * (0.5 - (jlat + 1) / (Nj + 1))
        step = math.pi / Nj * scale (lat)
        if jlat > 0:
            acc += step
        if acc + 0.5 * step < dist:
            continue
        acc = 0.0
        dx = 2 * math.pi / pl[jlat] * math.cos (lat) * scale (lat)
        lon_stride = max (1, round (dist / dx))
        d = R * (math.pi / 2 - latp (lat))
        if last is not None:
            res.append ((d, R * lon_stride * dx, d - last))
        last = d
    return np.array (res)

def stretched (level, fix):
    """distance from the pole of stretching, E-W and N-S distance between arrows (km)"""
    if fix == 'real':
        return real (level)
    lat_stride = max (1, int (Nj / level))
    res = []
    for jlat in range (0, Nj, lat_stride):
        lat = math.pi * (0.5 - (jlat + 1) / (Nj + 1))
        s = math.sin (lat)
        m = 1.0 / math.sqrt ((opc2 + s * omc2) ** 2 / (opc2 ** 2 - omc2 ** 2)) # physical / computational
        if fix:
            lon_stride = max (1, round (lat_stride * pl[jlat] / (2 * Nj * math.cos (lat))))
        else:
            lon_stride = max (1, int (lat_stride / math.cos (lat)))
        latp = math.asin ((omc2 + s * opc2) / (opc2 + s * omc2)) # latitude, pole of stretching at the north
        d = R * (math.pi / 2 - latp)
        res.append ((d, R * lon_stride * 2 * math.pi / pl[jlat] * math.cos (lat) * m,
                     R * lat_stride * math.pi / Nj * m))
    return np.array (res)

level = int (2 * 50 / (6.0 * math.radians (10.0))) # fov 10, as in sampling.py
target = R * math.pi / level
fig, axs = plt.subplots (1, 3, figsize = (13, 3.8), sharey = True)
for ax, fix, title in ((axs[0], False, 'master'), (axs[1], True, 'V1/V2 fix'), (axs[2], 'real', 'V3: real distance')):
    r = stretched (level, fix)
    ax.plot (r[:, 0], r[:, 1], label = 'E-W distance', color = 'C3')
    ax.plot (r[:, 0], r[:, 2], label = 'N-S distance', color = 'C0', ls = '--')
    ax.axhline (target, color = 'grey', lw = 0.8, ls = ':')
    ax.text (19000, target * 1.05, 'requested', fontsize = 8, color = 'grey', ha = 'right')
    ax.set_yscale ('log')
    ax.set_xlabel ('distance from the pole of stretching (km)')
    ax.set_title (title, fontsize = 10)
    ax.set_xlim (0, 20015)
    ax.spines[['top', 'right']].set_visible (False)
axs[0].set_ylabel ('distance between arrows (km)')
axs[0].legend (frameon = False, fontsize = 8, loc = 'upper left')
fig.suptitle (f'T1798c{c:g} (arpt1798_wind), density of a fov 10 view', fontsize = 10)
fig.tight_layout ()
fig.savefig (f'{OUT}/measure_stretched.png', dpi = 150)

print (f'Stretched T1798c{c:g}, requested distance {target:.0f} km')
for fix in (False, True, 'real'):
    r = stretched (level, fix)
    print ('  ' + {False: 'master', True: 'V1/V2 fix', 'real': 'V3: real distance'}[fix])
    for d in (0, 500, 1000, 2000, 5000, 10000, 15000, 19000):
        i = np.argmin (abs (r[:, 0] - d))
        print (f'    {r[i, 0]:7.0f} km from the pole : E-W {r[i, 1]:6.0f} km  N-S {r[i, 2]:6.0f} km')
