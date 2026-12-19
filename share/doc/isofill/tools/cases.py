#!/usr/bin/env python3
# Diagrams of the isofill algorithm of glgrib (src/glGrib/FieldIsoFill.cc, master ed37a516).
# processTriangle2 is ported line by line, in the plane instead of on the sphere.
# usage : cases.py OUTDIR

import sys
import numpy as np
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon

OUT = sys.argv[1]

# ---- Port of FieldIsoFill.cc ----------------------------------------------------------

def processTriangle2 (v, p, levels):
    """Polygons (band, kind, points) of one triangle, as emitted by processTriangle2."""
    out = []
    ctx = {'I': -1, 'J': None, 'K': None}

    def emit (band, kind, pts):
        out.append ((band, kind, [np.asarray (q, float) for q in pts]))

    def close (band):
        i = int (np.argmax (v))
        j = (i + 1) % 3
        k = (j + 1) % 3
        if ctx['I'] == -1:
            emit (band, 'tri', [p[i], p[j], p[k]])
        elif ctx['I'] == i:
            emit (band, 'tri', [p[i], ctx['J'], ctx['K']])
        elif ctx['I'] == j:
            emit (band, 'quad', [p[i], ctx['K'], ctx['J'], p[k]])
        elif ctx['I'] == k:
            emit (band, 'quad', [ctx['K'], ctx['J'], p[i], p[j]])

    for ll, lev in enumerate (levels):
        b = [lev <= v[i] for i in range (3)]
        if not any (b):
            close (ll)
            return out
        for i in range (3):
            j = (i + 1) % 3
            k = (j + 1) % 3
            if (b[i] != b[j]) and (b[i] != b[k]):
                a_j = (lev - v[i]) / (v[j] - v[i])
                a_k = (lev - v[i]) / (v[k] - v[i])
                pj = p[j] * a_j + p[i] * (1 - a_j)
                pk = p[k] * a_k + p[i] * (1 - a_k)
                if ctx['I'] == -1:
                    if b[i]:
                        emit (ll, 'quad', [pj, p[j], p[k], pk])
                    else:
                        emit (ll, 'tri', [p[i], pj, pk])
                else:
                    if i == ctx['I']:
                        emit (ll, 'quad', [pj, ctx['J'], ctx['K'], pk])
                    elif j == ctx['I']:
                        emit (ll, 'penta', [p[k], pk, pj, ctx['K'], ctx['J']])
                    elif k == ctx['I']:
                        emit (ll, 'penta', [pj, p[j], ctx['K'], ctx['J'], pk])
                ctx['I'], ctx['J'], ctx['K'] = i, pj, pk
                break
    close (len (levels))
    return out

def homogeneous (v, levels):
    """processTriangle1 : True if the triangle is skipped (drawn by the first pass)."""
    if all (x < levels[0] for x in v):
        return True
    if all (x > levels[-1] for x in v):
        return True
    for i in range (1, len (levels)):
        if all (x > levels[i - 1] for x in v) and all (x < levels[i] for x in v):
            return True
    return False

def vertexBand (x, levels):
    """Colour index of a vertex in the first pass; None : not assigned (value on a level)."""
    if x < levels[0]:
        return 0
    if x > levels[-1]:
        return len (levels)
    for j in range (1, len (levels)):
        if (levels[j - 1] < x) and (x < levels[j]):
            return j
    return None

# ---- Drawing -------------------------------------------------------------------------

CMAP = plt.get_cmap ('RdYlBu_r')

def bandColor (band, n):
    return CMAP ((band + 0.5) / (n + 1))

def poly (ax, pts, fc, ec = 'k', lw = 0.6, alpha = 1.0, hatch = None):
    ax.add_patch (Polygon (np.array (pts), closed = True, fc = fc, ec = ec, lw = lw, alpha = alpha, hatch = hatch))

def figCases ():
    # One triangle crossed by four levels : tri, quad, penta, quad, tri
    p = [np.array ([0.0, 0.0]), np.array ([1.0, 0.15]), np.array ([0.35, 1.0])]
    v = [0.0, 10.0, 5.5]
    levels = [2.0, 4.0, 7.0, 9.0]
    polys = processTriangle2 (v, p, levels)
    fig, axs = plt.subplots (1, 2, figsize = (11, 4.6))
    ax = axs[0]
    for band, kind, pts in polys:
        poly (ax, pts, bandColor (band, len (levels)))
        c = np.mean (pts, axis = 0)
        ax.text (c[0], c[1], f'{kind}\nband {band}', ha = 'center', va = 'center', fontsize = 8)
    for q, x, name in zip (p, v, 'ijk'):
        ax.plot (*q, 'ko', ms = 4)
    ax.text (p[0][0] - 0.03, p[0][1] - 0.06, 'v = 0', fontsize = 9)
    ax.text (p[1][0] - 0.04, p[1][1] - 0.08, 'v = 10', fontsize = 9)
    ax.text (p[2][0] - 0.03, p[2][1] + 0.03, 'v = 5.5', fontsize = 9)
    ax.set_title ('Levels 2, 4, 7, 9 : 5 polygons, 5 bands', fontsize = 10)
    ax.set_xlim (-0.1, 1.1); ax.set_ylim (-0.15, 1.1); ax.set_aspect ('equal'); ax.axis ('off')

    # Table of the cases
    ax = axs[1]
    ax.axis ('off')
    rows = [
      ('first level crossing the triangle', ''),
      ('  lone vertex above the level', 'quad below the cut'),
      ('  lone vertex below the level', 'tri below the cut'),
      ('next level, same lone vertex', 'quad between the cuts'),
      ('next level, lone vertex changes', 'penta between the cuts'),
      ('level above the 3 values', 'close : rest of the triangle'),
      ('  (no cut before)', 'tri : whole triangle'),
      ('  (last lone vertex is the max)', 'tri'),
      ('  (last lone vertex is the min)', 'quad'),
      ('after the last level', 'close, in the last band'),
    ]
    y = 0.95
    for a, b in rows:
        ax.text (0.0, y, a, fontsize = 9, family = 'DejaVu Sans')
        ax.text (0.62, y, b, fontsize = 9, family = 'DejaVu Sans')
        y -= 0.085
    ax.set_title ('Polygons emitted by processTriangle2, level by level', fontsize = 10)
    fig.tight_layout ()
    fig.savefig (f'{OUT}/cases.png', dpi = 130)
    plt.close (fig)

def mesh (n, f, diag = None):
    """Regular n x n grid on [0,1]^2, each quad split along one diagonal."""
    x = np.linspace (0, 1, n)
    X, Y = np.meshgrid (x, x)
    V = f (X, Y)
    tris = []
    for j in range (n - 1):
        for i in range (n - 1):
            a, b, c, d = (j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)
            if (diag or 0) == 0:
                tris += [(a, b, c), (a, c, d)]
            else:
                tris += [(a, b, d), (b, c, d)]
    pts = lambda t: [np.array ([X[q], Y[q]]) for q in t]
    vals = lambda t: [V[q] for q in t]
    return [(pts (t), vals (t)) for t in tris], X, Y, V

def field (X, Y):
    return np.sin (3.1 * X + 0.4) * np.cos (2.3 * Y - 0.3) + 0.6 * X * Y

def figPasses ():
    levels = list (np.linspace (-0.8, 1.0, 7))
    nb = len (levels)
    tris, X, Y, V = mesh (9, field)
    fig, axs = plt.subplots (1, 3, figsize = (13.5, 5.3))
    n1 = n2 = 0
    kinds = {}
    for pts, v in tris:
        if homogeneous (v, levels):
            band = vertexBand (v[0], levels)
            for ax in (axs[0], axs[2]):
                poly (ax, pts, bandColor (band, nb), ec = 'k', lw = 0.3)
            n1 += 1
        else:
            for band, kind, q in processTriangle2 (v, pts, levels):
                kinds[kind] = kinds.get (kind, 0) + 1
                for ax in (axs[1], axs[2]):
                    poly (ax, q, bandColor (band, nb), ec = 'k', lw = 0.3)
            for ax in (axs[0],):
                poly (ax, pts, 'white', ec = '0.7', lw = 0.3)
            n2 += 1
    for pts, v in tris:
        if homogeneous (v, levels):
            poly (axs[1], pts, 'white', ec = '0.7', lw = 0.3)
    fine = np.linspace (0, 1, 400)
    FX, FY = np.meshgrid (fine, fine)
    axs[2].contour (FX, FY, field (FX, FY), levels = levels, colors = 'k', linewidths = 0.8, linestyles = 'dashed')
    axs[0].set_title (f'Pass 1 : {n1} triangles of one band\n(original triangles, colour index per vertex)', fontsize = 10)
    axs[1].set_title (f'Pass 2 : {n2} triangles split on the CPU\n' +
                      ', '.join (f'{v} {k}' for k, v in sorted (kinds.items ())), fontsize = 10)
    axs[2].set_title ('Both passes; dashed : isolines of the\nexact field (not of the linear interpolant)', fontsize = 10)
    for ax in axs:
        ax.set_xlim (0, 1); ax.set_ylim (0, 1); ax.set_aspect ('equal'); ax.set_xticks ([]); ax.set_yticks ([])
    fig.tight_layout ()
    fig.savefig (f'{OUT}/passes.png', dpi = 130)
    plt.close (fig)

def figDiagonal ():
    # Saddle : the choice of the diagonal decides which bands connect
    f = lambda X, Y: (X - 0.5) * (Y - 0.5) * 4 + 0.02
    levels = [0.0]
    fig, axs = plt.subplots (1, 2, figsize = (8.5, 4.4))
    for d, ax in enumerate (axs):
        tris, X, Y, V = mesh (2, f, diag = d)
        for pts, v in tris:
            for band, kind, q in processTriangle2 (v, pts, levels):
                poly (ax, q, bandColor (2 * band, 2), ec = 'k', lw = 0.4)
        for j in range (2):
            for i in range (2):
                ax.text (X[j, i], Y[j, i], f'{V[j, i]:+.2f}', ha = 'center', va = 'center', fontsize = 9,
                         bbox = dict (fc = 'white', ec = 'none', alpha = 0.8))
        ax.set_title (['diagonal (0,0)-(1,1)', 'diagonal (1,0)-(0,1)'][d], fontsize = 10)
        ax.set_xlim (-0.08, 1.08); ax.set_ylim (-0.08, 1.08); ax.set_aspect ('equal'); ax.axis ('off')
    fig.suptitle ('One grid cell, one level (0) : the split of the cell decides the topology', fontsize = 10)
    fig.tight_layout ()
    fig.savefig (f'{OUT}/diagonal.png', dpi = 130)
    plt.close (fig)

def figLevelEqual ():
    # Vertex values on a level : no colour index in pass 1
    levels = [1.0, 2.0, 3.0]
    p = [np.array ([0.0, 0.0]), np.array ([1.0, 0.0]), np.array ([0.5, 0.85])]
    cases = [([1.5, 1.6, 1.7], 'inside band 1 :\npass 1'), ([2.0, 1.6, 1.7], 'one vertex = level 2 :\npass 2 (whole triangle)'),
             ([2.0, 2.0, 2.0], 'all vertices = level 2 :\npass 2, and pass 1 if the\nundefined indices are equal')]
    fig, axs = plt.subplots (1, 3, figsize = (10, 3.4))
    for ax, (v, t) in zip (axs, cases):
        if homogeneous (v, levels):
            poly (ax, p, bandColor (vertexBand (v[0], levels), 3))
        else:
            for band, kind, q in processTriangle2 (v, p, levels):
                poly (ax, q, bandColor (band, 3))
        for q, x in zip (p, v):
            b = vertexBand (x, levels)
            ax.text (q[0], q[1] - 0.09 if q[1] < 0.5 else q[1] + 0.05, f'{x} : index {b if b is not None else "?"}',
                     ha = 'center', fontsize = 8)
        ax.set_title (t, fontsize = 9)
        ax.set_xlim (-0.25, 1.25); ax.set_ylim (-0.2, 1.05); ax.set_aspect ('equal'); ax.axis ('off')
    fig.tight_layout ()
    fig.savefig (f'{OUT}/level_equal.png', dpi = 130)
    plt.close (fig)

figCases ()
figPasses ()
figDiagonal ()
figLevelEqual ()
