#!/usr/bin/env python3
# Spacing of the arrows chosen by Geometry*::sample (same formulas as the C++ code), for the
# grids of the study ; usage (from the top of the tree) : sampling.py OUTDIR
# writes OUTDIR/sampling.png and prints the spacing at a few latitudes
import sys, json, subprocess, math
import numpy as np
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

OUT = sys.argv[1]
W = 'share/glgrib/testdata/wind+temp'
# density 50, view fov 10, distance 6 : npts = 2 * 50 / (6 * fov * pi / 180), as FieldVector::reSample
level = int (2 * 50 / (6.0 * math.radians (10.0)))

def get (f, keys):
    out = subprocess.run (['grib_get', '-p', ','.join (keys), f], capture_output = True, text = True).stdout.split ()
    return [float (x) for x in out]

def pl (f):
    out = subprocess.run (['grib_dump', '-j', '-p', 'pl', f], capture_output = True, text = True).stdout
    return np.array (json.loads (out)['value'])

def gaussian (f):
    """GeometryGaussian::sample ; returns latitudes, E-W and N-S spacing in degrees of great circle"""
    p = pl (f)
    Nj = len (p)
    lat_stride = max (1, int (Nj / level))
    res = []
    for jlat in range (0, Nj, lat_stride):
        lat = math.pi * (0.5 - (jlat + 1) / (Nj + 1))
        lon_stride = max (1, int (lat_stride / math.cos (lat)))
        res.append ((math.degrees (lat), lon_stride * 360.0 / p[jlat] * math.cos (lat), lat_stride * 180.0 / Nj))
    return np.array (res)

def latlon (f):
    """GeometryLatLon::sample"""
    Ni, Nj, la1, la2, lo1, lo2 = get (f, ['Ni', 'Nj', 'latitudeOfFirstGridPointInDegrees',
                                          'latitudeOfLastGridPointInDegrees',
                                          'longitudeOfFirstGridPointInDegrees',
                                          'longitudeOfLastGridPointInDegrees'])
    Ni, Nj = int (Ni), int (Nj)
    Dlat, Dlon = math.radians (la1 - la2), math.radians (lo2 - lo1)
    dlat = Dlat / (Nj - 1)
    dlon = math.radians ((lo2 - lo1) % 360.0) / (Ni - 1)       # true spacing of the grid
    lat_stride = max (1, int ((Nj * math.pi) / (level * Dlat)))
    res = []
    for jlat in range (0, Nj, lat_stride):
        lat = math.radians (la1) - dlat * jlat
        lon_stride = max (1, int (abs (2 * (lat_stride * Dlat) / (Dlon * math.cos (lat)))))
        res.append ((math.degrees (lat), math.degrees (lon_stride * dlon) * math.cos (lat),
                     math.degrees (lat_stride * dlat)))
    return np.array (res)

grids = [('0.25° lat/lon (glob025)', latlon (f'{W}/glob025/P900WIND.U.PHYS.grb')),
         ('0.1° lat/lon, Europe (eurat01)', latlon (f'{W}/eurat01/H020WIND.U.PHYS.grb')),
         ('reduced Gaussian T499', gaussian (f'{W}/t0499/S105WIND.U.PHYS.grb')),
         ('reduced Gaussian T1798', gaussian (f'{W}/t1798/S105WIND.U.PHYS.grb'))]

fig, ax = plt.subplots (figsize = (6.5, 3.6))
for name, r in grids:
    ax.plot (r[:, 0], r[:, 1] / r[:, 2], label = name)
ax.axhline (1.0, color = 'grey', lw = 0.8, ls = ':')
ax.set_xlabel ('latitude (°)')
ax.set_ylabel ('E-W spacing / N-S spacing')
ax.set_yscale ('log')
ax.set_xlim (-90, 90)
ax.legend (frameon = False, fontsize = 8)
ax.spines[['top', 'right']].set_visible (False)
fig.tight_layout ()
fig.savefig (f'{OUT}/sampling.png', dpi = 150)

print (f'level = {level}')
for name, r in grids:
    for lat in (0, 30, 45, 60, 70):
        i = np.argmin (abs (r[:, 0] - lat))
        if abs (r[i, 0] - lat) < 3:
            print (f'{name:32s} lat {r[i, 0]:6.1f}  E-W {r[i, 1]:5.2f}°  N-S {r[i, 2]:5.2f}°  ratio {r[i, 1] / r[i, 2]:5.2f}')
