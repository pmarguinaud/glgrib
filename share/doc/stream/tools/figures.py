#!/usr/bin/env python3
# Figures for share/doc/stream/STREAM.md
# Re-implements the triangle walk of FieldStream::computeStreamLineDir on a
# small structured triangulation, to show how it works and how accurate it is.

import sys
import numpy as np
import matplotlib
matplotlib.use ('Agg')
import matplotlib.pyplot as plt

out = sys.argv[1] if len (sys.argv) > 1 else 'fig'


def mesh (n, a = 1.0):
    # Square [-a,a]^2, n x n cells, each split along a diagonal
    x = np.linspace (-a, a, n + 1)
    P = np.array ([(xi, yj) for yj in x for xi in x])
    T = []
    for j in range (n):
        for i in range (n):
            p0 = j * (n + 1) + i
            p1 = p0 + 1
            p2 = p0 + n + 1
            p3 = p2 + 1
            T.append ((p0, p1, p3))
            T.append ((p0, p3, p2))
    T = np.array (T)
    edge = {}
    for it, t in enumerate (T):
        for k in range (3):
            e = tuple (sorted ((t[k], t[(k + 1) % 3])))
            edge.setdefault (e, []).append (it)
    return P, T, edge


def neighbour (edge, it, a, b):
    for jt in edge[tuple (sorted ((a, b)))]:
        if jt != it:
            return jt
    return -1


def cross (u, v):
    return u[0] * v[1] - u[1] * v[0]


def walk (P, T, edge, U, it, M, V, ea, eb, nmax = 100000):
    # Same scheme as glgrib: the direction is the velocity interpolated on the
    # entry edge, and stays constant until the line leaves the triangle
    path = [M.copy ()]
    seen = set ()
    while len (path) < nmax:
        if it < 0 or it in seen:
            break
        seen.add (it)
        t = T[it]
        best = None
        for k in range (3):
            a, b = t[k], t[(k + 1) % 3]
            if {a, b} == {ea, eb}:
                continue
            A, B = P[a], P[b]
            den = cross (V, B - A)
            if abs (den) < 1e-12:
                continue
            s = cross (A - M, V) / den      # position on the edge A + s (B - A)
            r = cross (A - M, B - A) / den  # M + r V
            if 0.0 <= s <= 1.0 and r > 1e-12:
                best = (a, b, s)
        if best is None:
            break
        a, b, s = best
        M = P[a] + s * (P[b] - P[a])
        V = U[a] + s * (U[b] - U[a])
        path.append (M.copy ())
        it, ea, eb = neighbour (edge, it, a, b), a, b
    return np.array (path)


def rotation (P):
    return np.stack ([-P[:, 1], P[:, 0]], axis = 1)


def first (P, T, U, it):
    # Seed: middle of the edge most perpendicular to the flow
    t = T[it]
    best = None
    for k in range (3):
        a, b = t[k], t[(k + 1) % 3]
        M = 0.5 * (P[a] + P[b])
        V = 0.5 * (U[a] + U[b])
        E = P[b] - P[a]
        c = abs (np.dot (E, V)) / (np.linalg.norm (E) * np.linalg.norm (V))
        if best is None or c < best[0]:
            best = (c, a, b, M, V)
    return best[1:]


def find_triangle (P, T, Q):
    for it, t in enumerate (T):
        A, B, C = P[t]
        d1 = cross (B - A, Q - A); d2 = cross (C - B, Q - B); d3 = cross (A - C, Q - C)
        if (d1 >= 0 and d2 >= 0 and d3 >= 0) or (d1 <= 0 and d2 <= 0 and d3 <= 0):
            return it
    return -1


# Figure 1 : schematic of the walk, a few triangles

P, T, edge = mesh (4)
U = rotation (P) + np.array ([0.0, 0.3])
it = find_triangle (P, T, np.array ([-0.3, -0.62]))
a, b, M, V = first (P, T, U, it)
# start in the triangle the velocity points into (as getFirstPoint does)
jt = neighbour (edge, it, a, b)
t = T[it]; c = [p for p in t if p not in (a, b)][0]
inside = np.dot (V, P[c] - M) > 0
it0 = it if inside else jt
path = walk (P, T, edge, U, it0, M, V, a, b, nmax = 12)

fig, ax = plt.subplots (figsize = (6.2, 5.2))
for t in T:
    q = P[list (t) + [t[0]]]
    ax.plot (q[:, 0], q[:, 1], color = '#bbbbbb', lw = 0.8)
ax.quiver (P[:, 0], P[:, 1], U[:, 0], U[:, 1], color = '#1f77b4', angles = 'xy',
           scale_units = 'xy', scale = 4.5, width = 0.004)
ax.plot (path[:, 0], path[:, 1], '-', color = '#d62728', lw = 2)
ax.plot (path[1:, 0], path[1:, 1], 'o', color = '#d62728', ms = 4)
ax.plot (path[0, 0], path[0, 1], 's', color = 'black', ms = 7)
ax.annotate ('seed: middle of the edge\nmost perpendicular to the flow', path[0],
             xytext = (path[0][0] - 0.05, path[0][1] - 0.45), fontsize = 8,
             arrowprops = dict (arrowstyle = '->', lw = 0.8))
ax.annotate ('edge crossing: velocity\ninterpolated on the edge,\nkept until the next edge', path[3],
             xytext = (path[3][0] + 0.3, path[3][1] - 0.35), fontsize = 8,
             arrowprops = dict (arrowstyle = '->', lw = 0.8))
ax.set_aspect ('equal'); ax.set_xlim (-1.05, 1.05); ax.set_ylim (-1.05, 1.05)
ax.set_xticks ([]); ax.set_yticks ([])
ax.set_title ('Triangle walk (forward half; blue: velocity at the grid points)', fontsize = 9)
fig.tight_layout ()
fig.savefig (f'{out}/walk.png', dpi = 150)

# Figure 2 : accuracy, solid rotation, exact streamlines are circles

fig, axs = plt.subplots (1, 2, figsize = (9, 4.6))
for ax, n in zip (axs, (8, 32)):
    P, T, edge = mesh (n)
    U = rotation (P)
    for t in T:
        q = P[list (t) + [t[0]]]
        ax.plot (q[:, 0], q[:, 1], color = '#dddddd', lw = 0.5)
    th = np.linspace (0, 2 * np.pi, 400)
    for r0 in (0.3, 0.6, 0.85):
        Q = np.array ([r0 + 1e-3, 1e-3])
        it = find_triangle (P, T, Q)
        a, b, M, V = first (P, T, U, it)
        jt = neighbour (edge, it, a, b)
        t = T[it]; c = [p for p in t if p not in (a, b)][0]
        it0 = it if np.dot (V, P[c] - M) > 0 else jt
        path = walk (P, T, edge, U, it0, M, V, a, b)
        r = np.linalg.norm (M)
        ax.plot (r * np.cos (th), r * np.sin (th), '--', color = 'black', lw = 0.8)
        ax.plot (path[:, 0], path[:, 1], '-', color = '#d62728', lw = 1.2)
        ax.plot (path[-1, 0], path[-1, 1], 'x', color = '#d62728', ms = 6)
    ax.set_aspect ('equal'); ax.set_xlim (-1, 1); ax.set_ylim (-1, 1)
    ax.set_xticks ([]); ax.set_yticks ([])
    ax.set_title (f'{n} x {n} cells: walk (red) vs exact circle (dashed)', fontsize = 9)
fig.tight_layout ()
fig.savefig (f'{out}/accuracy.png', dpi = 150)
