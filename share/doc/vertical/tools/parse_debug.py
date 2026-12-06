#!/usr/bin/env python3
# Parse the output of --field[0].vertical.debug.on : section points, pieces, endpoints.
import re, sys, math
import numpy as np

def lonlat2xyz (lon, lat):
    lon, lat = math.radians (lon), math.radians (lat)
    return np.array ([math.cos (lon) * math.cos (lat), math.sin (lon) * math.cos (lat), math.sin (lat)])

def parse (path, lons, lats):
    """Return, for each section n : dict with xyz1, xyz2, pieces (list of lists of (t, xyz, kind))."""
    secs = {}
    cur = None
    pts = re.compile (r'^\s*(\d+)\s*\|\s*(-?\d+)\s+(-?\d+)\s*\|\s*(\S+)\s*\|\s*\(\s*(\S+),\s*(\S+),\s*(\S+)\)\s*-\s*\(\s*(\S+),\s*(\S+),\s*(\S+)\)')
    for line in open (path):
        m = re.match (r'^\s*n = (\d+)', line)
        if m:
            n = int (m.group (1))
            x1 = lonlat2xyz (lons[n], lats[n]); x2 = lonlat2xyz (lons[n + 1], lats[n + 1])
            cur = secs[n] = {'xyz1': x1, 'xyz2': x2, 'pieces': [[]]}
            continue
        if cur is None:
            continue
        if 'first' in line:
            if cur['pieces'][-1]:
                cur['pieces'].append ([])
            continue
        if 'Found #1' in line:
            cur['pieces'][-1].append ((0.0, cur['xyz1'], 'end', None, None))
            continue
        if 'Found #2' in line:
            cur['pieces'][-1].append ((1.0, cur['xyz2'], 'end', None, None))
            continue
        m = pts.match (line)
        if m:
            a = float (m.group (4))
            A = np.array ([float (m.group (i)) for i in (5, 6, 7)])
            B = np.array ([float (m.group (i)) for i in (8, 9, 10)])
            p = (1 - a) * A + a * B
            p /= np.linalg.norm (p)
            x1, x2 = cur['xyz1'], cur['xyz2']
            t = math.acos (np.clip (np.dot (x1, p), -1, 1)) / math.acos (np.clip (np.dot (x1, x2), -1, 1))
            cur['pieces'][-1].append ((t, p, 'pt', A, B))
    for s in secs.values ():
        s['pieces'] = [p for p in s['pieces'] if p]
    return secs

def coverage (sec):
    """Largest gap of [0, 1] not covered by the pieces (intervals between consecutive points)."""
    iv = []
    for p in sec['pieces']:
        ts = [q[0] for q in p]
        for a, b in zip (ts[:-1], ts[1:]):
            iv.append ((min (a, b), max (a, b)))
    iv.sort ()
    gaps = []
    x = 0.0
    for a, b in iv:
        if a > x + 1e-6:
            gaps.append ((x, a))
        x = max (x, b)
    if x < 1 - 1e-6:
        gaps.append ((x, 1.0))
    return gaps

def decimate (piece, fracdx = 0.4, skipmax = 3):
    """Replay the selection of FieldVertical (vertical_helper::push) : True for kept points."""
    kept = []
    last = None
    lastdx = 0.0
    skip = 0
    for q in piece:
        if q[2] == 'end':
            kept.append (True)
            last = q[1]
            continue
        dx = np.linalg.norm (q[1] - last) if last is not None else 0.0
        if (dx >= lastdx * fracdx) or (skip > skipmax):
            kept.append (True)
            last = q[1]
            lastdx = dx
            skip = 0
        else:
            kept.append (False)
            skip += 1
    return kept
