#!/usr/bin/env python3
"""Simplify the départements shapefile, keeping the shared boundaries consistent.

  simplify.py IN.geojson OUT.geojson TOLERANCE_KM

The rings are cut into arcs at the vertices where the set of neighbours changes
(as TopoJSON does): a boundary shared by two départements is one arc, simplified
once (Douglas-Peucker, distances in km on a local equirectangular projection),
so no gap or overlap appears between neighbours. Islands (rings that share no
arc) smaller than the tolerance squared are dropped; other rings that would
collapse keep their original points. Attributes are kept.

Input and output are GeoJSON (convert with ogr2ogr): the script needs only the
Python standard library.
"""

import json
import math
import sys

KM_PER_DEG_LAT = 110.574
KM_PER_DEG_LON = 111.320


def douglas_peucker (pts, tol):
  """Indices of the points kept; pts are (lon, lat) in degrees, tol in km"""
  n = len (pts)
  if n < 3:
    return list (range (n))
  lat0 = math.radians (sum (p[1] for p in pts) / n)
  kx, ky = KM_PER_DEG_LON * math.cos (lat0), KM_PER_DEG_LAT
  xy = [(p[0] * kx, p[1] * ky) for p in pts]
  keep = [False] * n
  keep[0] = keep[-1] = True
  stack = [(0, n - 1)]
  tol2 = tol * tol
  while stack:
    a, b = stack.pop ()
    if b <= a + 1:
      continue
    ax, ay = xy[a]
    bx, by = xy[b]
    dx, dy = bx - ax, by - ay
    d2 = dx * dx + dy * dy
    imax, dmax = -1, -1.0
    for i in range (a + 1, b):
      px, py = xy[i]
      if d2 == 0.0:
        e = (px - ax) ** 2 + (py - ay) ** 2
      else:
        t = max (0.0, min (1.0, ((px - ax) * dx + (py - ay) * dy) / d2))
        e = (px - ax - t * dx) ** 2 + (py - ay - t * dy) ** 2
      if e > dmax:
        imax, dmax = i, e
    if dmax > tol2:
      keep[imax] = True
      stack.append ((a, imax))
      stack.append ((imax, b))
  return [i for i in range (n) if keep[i]]


def ring_area_km2 (ring):
  n = len (ring)
  if n < 4:
    return 0.0
  lat0 = math.radians (sum (p[1] for p in ring) / n)
  kx, ky = KM_PER_DEG_LON * math.cos (lat0), KM_PER_DEG_LAT
  s = 0.0
  for i in range (n - 1):
    x0, y0 = ring[i][0] * kx, ring[i][1] * ky
    x1, y1 = ring[i+1][0] * kx, ring[i+1][1] * ky
    s += x0 * y1 - x1 * y0
  return abs (s) / 2.0


def main ():
  if len (sys.argv) != 4:
    sys.exit ("Usage: simplify.py IN.geojson OUT.geojson TOLERANCE_KM")
  src, dst, tol = sys.argv[1], sys.argv[2], float (sys.argv[3])

  data = json.load (open (src))

  # Rings : (feature, polygon, ring index) -> list of vertices (closed : first == last)
  rings = []
  for f in data['features']:
    g = f['geometry']
    polys = g['coordinates'] if g['type'] == 'MultiPolygon' else [g['coordinates']]
    f['_polys'] = []
    for p in polys:
      f['_polys'].append ([])
      for r in p:
        r = [tuple (v) for v in r]
        if r[0] != r[-1]:
          r.append (r[0])
        f['_polys'][-1].append (len (rings))
        rings.append (r)

  # Neighbours of each vertex over all rings : a vertex is a node (an end of arcs) if
  # it has more than two distinct neighbours
  neigh = {}
  for r in rings:
    m = len (r) - 1
    for i in range (m):
      v = r[i]
      s = neigh.setdefault (v, set ())
      s.add (r[i-1] if i > 0 else r[m-1])
      s.add (r[i+1])
  node = {v for v, s in neigh.items () if len (s) > 2}

  # Cut each ring into arcs at its nodes; a ring without a node starts at its smallest
  # vertex, so that a ring shared whole by two départements gives the same arc
  simplified = {}
  stats = {'arcs': 0, 'points_in': 0, 'points_out': 0, 'islands_dropped': 0, 'rings_kept_whole': 0}

  def simplify_arc (arc):
    key = arc if arc <= arc[::-1] else arc[::-1]
    if key not in simplified:
      idx = douglas_peucker (list (key), tol)
      simplified[key] = [key[i] for i in idx]
      stats['arcs'] += 1
    out = simplified[key]
    return out if key == arc else out[::-1]

  new_rings = []
  for r in rings:
    m = len (r) - 1
    cuts = [i for i in range (m) if r[i] in node]
    shared = bool (cuts)
    if not cuts:
      cuts = [min (range (m), key = lambda i: r[i])]
    start = cuts[0]
    rr = r[start:m] + r[:start] + [r[start]]
    pos = [i - start if i >= start else i - start + m for i in cuts] + [m]
    out = []
    for a, b in zip (pos[:-1], pos[1:]):
      arc = simplify_arc (tuple (rr[a:b+1]))
      out.extend (arc if not out else arc[1:])
    stats['points_in'] += m
    if (len (out) < 4) or (ring_area_km2 (out) == 0.0):
      if (not shared) and (ring_area_km2 (r) < tol * tol):
        new_rings.append (None)
        stats['islands_dropped'] += 1
        continue
      out = list (r)
      stats['rings_kept_whole'] += 1
    elif (not shared) and (ring_area_km2 (r) < tol * tol):
      new_rings.append (None)
      stats['islands_dropped'] += 1
      continue
    stats['points_out'] += len (out) - 1
    new_rings.append (out)

  # Polygons without their outer ring are dropped; holes dropped with them
  for f in data['features']:
    polys = []
    for p in f.pop ('_polys'):
      outer = new_rings[p[0]]
      if outer is None:
        continue
      polys.append ([[list (v) for v in outer]] + [[list (v) for v in new_rings[i]] for i in p[1:] if new_rings[i] is not None])
    f['geometry'] = {'type': 'MultiPolygon', 'coordinates': polys}

  json.dump (data, open (dst, 'w'))
  print ("tolerance %g km : %d arcs, %d points in, %d points out (%.1f times fewer), %d islands dropped, %d rings kept whole"
         % (tol, stats['arcs'], stats['points_in'], stats['points_out'], stats['points_in'] / max (1, stats['points_out']),
            stats['islands_dropped'], stats['rings_kept_whole']))


main ()
