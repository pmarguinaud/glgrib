#!/usr/bin/env python3
# Figure fig/sun_error.png : error of the sub-solar point of glgrib against NOAA over 2025
# Usage : sunplot.py OUTPUT.png (run from tools/, imports sun.py)
import sys
import importlib.util
from datetime import datetime, timedelta
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

spec = importlib.util.spec_from_file_location ('sun', __file__.replace ('sunplot.py', 'sun.py'))
sun = importlib.util.module_from_spec (spec)
OUT = sys.argv[1]
spec.loader.exec_module (sun)

t, dlon, dlat = [], [], []
d = datetime (2025, 1, 1, 12)
while d.year == 2025:
    lg, ag = sun.glgrib (d)
    ln, an = sun.noaa (d)
    t.append (d)
    dlon.append (sun.wrap (lg - ln))
    dlat.append (ag - an)
    d += timedelta (days = 1)

fig, ax = plt.subplots (figsize = (8, 3.2))
ax.plot (t, dlon, color = '#1f77b4', label = 'longitude error (deg)')
ax.plot (t, dlat, color = '#d62728', label = 'latitude error (deg)')
ax.axhline (0, color = 'grey', lw = 0.5)
ax.set_ylabel ('glgrib - NOAA (deg)')
ax.legend (loc = 'lower left', frameon = False)
ax.grid (alpha = 0.3)
fig.autofmt_xdate ()
fig.tight_layout ()
fig.savefig (OUT, dpi = 120)
