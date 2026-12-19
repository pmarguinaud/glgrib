#!/usr/bin/env python3
# Frame time of LATLON / MERCATOR scenes, 3 passes (today) and 1 pass when the
# window is narrower than 180 degrees (prototype); values from tools/bench.sh
# Usage : passes.py OUT.png

import sys
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

cases = [
  # label, 3 passes, prototype, POLAR_NORTH (same scene)
  ('T1798 field, Europe, LATLON',    26.8, 20.5, 19.8),
  ('T1798 field, Europe, MERCATOR',  26.7, 20.5, 19.8),
  ('High-res land, Europe, LATLON',  22.1, 14.3, 13.8),
  ('High-res land, Europe, MERCATOR',23.3, 13.9, 13.8),
  ('Empty scene, LATLON',             8.7,  6.0, None),
  ('T1798 field, world, LATLON',     27.2, 27.1, None),
]

blue, orange = '#257de0', '#f47230'
ink, ink2, grid = '#1f1f1f', '#5c5c5c', '#e6e6e6'

fig, ax = plt.subplots (figsize = (9, 4.2), dpi = 150)
h = 0.36
for i, (label, a, b, ref) in enumerate (cases):
  y = len (cases) - 1 - i
  ax.barh (y + h / 2 + 0.01, a, height = h, color = blue,   edgecolor = 'white', linewidth = 1)
  ax.barh (y - h / 2 - 0.01, b, height = h, color = orange, edgecolor = 'white', linewidth = 1)
  ax.text (a + 0.3, y + h / 2, '%.1f' % a, va = 'center', fontsize = 9, color = ink)
  ax.text (b + 0.3, y - h / 2, '%.1f' % b, va = 'center', fontsize = 9, color = ink)
  if ref is not None:
    ax.plot ([ref, ref], [y - h - 0.05, y + h + 0.05], color = ink2, linewidth = 1, linestyle = '--')

ax.set_yticks (range (len (cases)))
ax.set_yticklabels ([c[0] for c in reversed (cases)], fontsize = 9, color = ink)
ax.set_xlabel ('Time per frame (ms), offscreen 100x100', fontsize = 9, color = ink2)
ax.set_xlim (0, 31)
ax.xaxis.grid (True, color = grid, linewidth = 0.8)
ax.set_axisbelow (True)
for s in ('top', 'right', 'left'):
  ax.spines[s].set_visible (False)
ax.spines['bottom'].set_color (ink2)
ax.tick_params (axis = 'both', colors = ink2, labelsize = 9, length = 0)

from matplotlib.patches import Patch
from matplotlib.lines import Line2D
ax.legend (handles = [Patch (color = blue, label = 'Today: 3 passes'),
                      Patch (color = orange, label = '1 pass when narrower than 180 degrees (prototype)'),
                      Line2D ([0], [0], color = ink2, linestyle = '--', label = 'Same scene in POLAR_NORTH')],
           loc = 'upper center', bbox_to_anchor = (0.5, 1.0), bbox_transform = fig.transFigure, ncol = 3, fontsize = 8, frameon = False)

fig.tight_layout (rect = (0, 0, 1, 0.97))
fig.savefig (sys.argv[1])
