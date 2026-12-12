#!/usr/bin/env python3
# Frame time before and after the fix of F1 : 3 runs of tools/bench.sh each (old : master behaviour)
# Usage : f1_bench.py OUT.png

import sys
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Patch
from matplotlib.lines import Line2D

cases = [
  ('T1798 field, Europe, LATLON',           [27.1, 26.6, 26.7], [14.5, 15.7, 19.8]),
  ('T1798 field, off-centre map, LATLON',   [27.4, 26.7, 26.6], [13.9, 14.6, 19.9]),
  ('High-res land, Europe, LATLON',         [18.6, 22.1, 21.5], [11.7, 12.9, 12.9]),
  ('High-res land, world, LATLON (3 passes)',[18.5, 20.4, 17.2], [18.1, 19.0, 18.1]),
]

blue, orange = '#257de0', '#f47230'
ink, ink2, grid = '#1f1f1f', '#5c5c5c', '#e6e6e6'

def med (v):
  return sorted (v)[len (v) // 2]

fig, ax = plt.subplots (figsize = (9, 3.6), dpi = 150)
h = 0.36
for i, (label, a, b) in enumerate (cases):
  y = len (cases) - 1 - i
  for v, c, dy in ((a, blue, + h / 2 + 0.01), (b, orange, - h / 2 - 0.01)):
    ax.barh (y + dy, med (v), height = h, color = c, edgecolor = 'white', linewidth = 1)
    ax.plot ([min (v), max (v)], [y + dy, y + dy], color = ink, linewidth = 1)
    ax.text (max (v) + 0.4, y + dy, '%.1f' % med (v), va = 'center', fontsize = 9, color = ink)

ax.set_yticks (range (len (cases)))
ax.set_yticklabels ([c[0] for c in reversed (cases)], fontsize = 9, color = ink)
ax.set_xlabel ('Time per frame (ms), offscreen 100x100: median of 3 runs, line = range', fontsize = 9, color = ink2)
ax.set_xlim (0, 31)
ax.xaxis.grid (True, color = grid, linewidth = 0.8)
ax.set_axisbelow (True)
for s in ('top', 'right', 'left'):
  ax.spines[s].set_visible (False)
ax.spines['bottom'].set_color (ink2)
ax.tick_params (axis = 'both', colors = ink2, labelsize = 9, length = 0)
ax.legend (handles = [Patch (color = blue, label = 'Before: 3 passes always'),
                      Patch (color = orange, label = 'After: only the passes in the window')],
           loc = 'upper center', bbox_to_anchor = (0.5, 1.0), bbox_transform = fig.transFigure,
           ncol = 2, fontsize = 8, frameon = False)
fig.tight_layout (rect = (0, 0, 1, 0.95))
fig.savefig (sys.argv[1])
