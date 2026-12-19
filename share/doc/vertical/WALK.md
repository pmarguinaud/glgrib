---
title: "glgrib vertical sections: walking along the arcs"
subtitle: "Issue 1 of NEXT.md (V6 cost, V4 short sections), branch vertical-walk"
date: 2026-12-06
---

# Summary

`FieldVertical::setup` no longer scans the whole grid for each section. It follows the arc
from triangle to triangle, from the first end point to the second.

- **Cost (V6).** On T1798 (4.3 M points), one section went from 1.50 s to 0.39 s, and 32
  sections from 6.60 s to 0.46 s. That is now the cost of reading the field alone (0.44 s). Peak
  memory no longer grows with the number of sections: 160 MB instead of 274 MB for 32 sections.
- **Short sections (V4).** The 1° limit is gone. A 2.4 km section on AROME 1.3 km gives 6 points,
  where the scan gave nothing. Only identical or antipodal end points are refused, with a warning.
- **Pieces.** Each section now comes out in one piece, in order from its first point to its
  last. The scan split one section in four into two pieces.
- **End points.** The walk finds both end points of every section that starts and ends inside
  the domain. The scan missed them when they fell on a grid point: 280 out of 400 on the 0.25°
  grid.
- **Images.** The crossing points are the same as before. The images differ by 0 to 1 % of their
  pixels, for four reasons: the end points, the direction in which sections are traversed (it
  changes which points the thinning keeps), double precision, and aliasing on walls seen
  edge-on.

The reference images of the 11 vertical tests are updated. The new test `verticalshort`
draws four sections shorter than 1°.

# The walk

The section from `xyz1` to `xyz2` lies in the plane of normal `n = xyz1 × xyz2`. Each point
of the arc has an angle `t` from `xyz1`, between 0 and `T`, where `T` is the angle between
`xyz1` and `xyz2`. A triangle crossed by that plane has exactly two edges whose vertices lie on
either side of it: the arc enters by one edge and leaves by the other. Each crossing is computed
in double precision, together with its weight on the edge and its `t`.

1. **Find a triangle.** Take a point of the arc just after the start, at `t0 + 0.1 h`, and find
   its triangle with `Geometry::getTriangle`. Here `t0` is 0 at the start and `h` is half the
   median edge length of the grid. If that point is outside the domain, try again every `h`
   along the arc.
2. **Walk back** across the lower crossing, to the triangle that contains `xyz1`, or to the edge
   of the domain.
3. **Walk forward.** Push `xyz1`, or the point where the arc enters the domain. Then, in each
   triangle, push the exit crossing and move to the neighbour across that edge
   (`getTriangleNeighbours`). The walk stops in the triangle where the exit is beyond `T`, after
   pushing `xyz2`.
4. **Domain edge.** If there is no neighbour (the edge of a limited-area domain, or the polar cap
   of a Gaussian grid), close the piece with a marker. Then search again from step 1, past the
   exit.

The decimation is unchanged (`contour.fracdx`, `contour.skipmax`), and so are the markers and the
value interpolation. `Contour::processTriangles` is no longer used by `FieldVertical`.

**Cases that needed care.** The stress test below found each of these:

- *End point on a grid point.* Every triangle around that point then has a crossing at
  `t = 0`, so the direction of the walk is ambiguous. The search therefore starts a little past
  the end point, at `t0 + 0.1 h`.
- *Arc along a grid edge.* `getTriangle` may then return the triangle on the wrong side. The
  start triangle is the first one, searched breadth-first among the neighbours, whose crossings
  enclose the sample point.
- *Large triangles.* On the far side of a stretched grid, one triangle can span the point
  where `t` jumps from +π to −π. `t` is unwrapped along the walk.
- *Safety.* An exit behind the entry stops the piece. `seen` keeps the walk from visiting a
  triangle twice. Every loop is bounded by the number of triangles.

# Points

The 40 random sections of `gaps.py`, on three grids, compared crossing by crossing (same pair of
grid points):

| Grid | Crossings: scan | walk | only in the scan | only in the walk | Largest difference of edge weight |
|---|---:|---:|---:|---:|---:|
| t31c2.4 (stretched Gaussian) | 1544 | 1546 | 0 | 2 | 0.0001 |
| t479 (Gaussian) | 20005 | 20005 | 0 | 0 | 0.0013 |
| glob025 (lat/lon 0.25°) | 37822 | 37820 | 2 | 0 | 0.0006 |

These are the same crossings. The weights differ by at most 0.13 % of an edge: the scan computes
them in single precision. With the scan, 10 to 12 of the 40 sections came out in two pieces on
each grid; with the walk, all come out in one.

`walk_stress.py` draws more sections: 200 random sections on four grids, end points on grid
points for glob025, and a chain of 100 short sections (0.01° to 1°):

| Grid | Sections | Pieces: scan | walk | End points: scan | walk | Points walked backwards (walk) |
|---|---:|---:|---:|---:|---:|---:|
| glob025, end points on grid points | 200 | 260 | 201 | 120 | 400 | 0 |
| t479 | 200 | 250 | 200 | 396 | 400 | 0 |
| t31c2.4 | 200 | 237 | 204 | 393 | 396 | 0 |
| AROME 2.5 km (sections partly outside) | 200 | 193 | 193 | 291 | 305 | 0 |
| short sections, 0.01° to 1° | 100 | 0 | 100 | 0 | 200 | 0 |

The few sections that are not one piece with two end points are expected:

- *t31c2.4:* 8 sections cross or end in the polar cap of the stretched grid. Near 46° S, 178° W,
  that cap is about 10° wide (issue 8 of `NEXT.md`).
- *glob025:* one section starts exactly at the North Pole. There, the grid points of the first
  row are about 10⁻⁵ rad apart, so the first piece ends 50 m from the pole, and a second piece
  starts there.
- *AROME:* sections that start or end outside the domain have no end point there, and 7
  sections lie entirely outside it.

# Short sections

Five sections along 45° N on AROME 1.3 km. The scan drops the four shorter than 1°:

| Section | Length | Scan: points | Walk: points (crossings + ends) |
|---|---:|---:|---:|
| 1E-3E, 45N | 157.3 km | 244 | 244 (242 + 2) |
| 3.6E-4.4E, 45N | 62.9 km | 0 (dropped) | 101 (99 + 2) |
| 5.3E-5.7E, 45N | 31.5 km | 0 (dropped) | 52 (50 + 2) |
| 6.5E-6.65E, 45N | 11.8 km | 0 (dropped) | 21 (19 + 2) |
| 7.5E-7.53E, 45N | 2.4 km | 0 (dropped) | 6 (4 + 2) |

![The four short sections. Grey: grid points of the edges crossed; blue: crossings; red: end points.](fig/walk/walk_short.png)

The new test `verticalshort` draws sections of 0.9°, 0.6°, 0.3° and 0.1° along 10° E on the
0.25° grid. Master draws none of them:

![Test verticalshort: four sections shorter than 1°, seen on the limb.](../glgrib/samples/verticalshort/TEST_0000.png){ width=60% }

# Cost

`cost.sh`: run time and peak memory, two levels, *n* separate sections, each from (lon, 60° S) to (lon + 30°, 60° N), on 14 threads.

| Sections | lat/lon 0.25°: scan (s) | walk (s) | scan (MB) | walk (MB) | T1798: scan (s) | walk (s) | scan (MB) | walk (MB) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| field alone | 0.33 | 0.35 | 121 | 121 | 0.44 | 0.44 | 155 | 154 |
| 1 | 0.37 | 0.23 | 117 | 117 | 1.50 | 0.39 | 156 | 156 |
| 2 | 0.38 | 0.23 | 119 | 118 | 1.55 | 0.39 | 165 | 157 |
| 4 | 0.42 | 0.27 | 123 | 117 | 2.02 | 0.40 | 182 | 157 |
| 8 | 0.44 | 0.25 | 131 | 117 | 2.26 | 0.42 | 215 | 158 |
| 16 | 0.64 | 0.26 | 144 | 118 | 3.84 | 0.45 | 265 | 159 |
| 32 | 0.88 | 0.28 | 144 | 119 | 6.60 | 0.46 | 274 | 160 |

"Field alone" draws the field as `SCALAR`, which costs more than a wall. That is why a single
section is cheaper than the field alone. The scan also allocated one `seen` flag per triangle
for each section (8.6 MB on T1798). The walk keeps only the triangles it crosses.

![Run time and peak memory against the number of sections. Dashed: scan; solid: walk; dotted: the field alone.](fig/walk/walk_cost.png)

# Images

`walk.sh` renders each scene with the branch `vertical-heights` (the scan) and with this branch.
`compare_walk.py` compares the images pixel by pixel.

| Scene | Pixels | Differ | By more than 30 | Time before (s) | Time after (s) |
|---|---:|---:|---:|---:|---:|
| test `glob025verticaltke` | 960,000 | 5,133 (0.53 %) | 3,311 | 1.30 | 0.98 |
| test `tempvertical1` | 960,000 | 6,516 (0.68 %) | 2 | 1.24 | 0.94 |
| test `tempvertical2` | 640,000 | 4,887 (0.76 %) | 137 | 1.16 | 1.00 |
| test `tempvertical3` | 640,000 | 3,036 (0.47 %) | 236 | 0.70 | 0.50 |
| test `tempvertical4` | 960,000 | 1 (0.00 %) | 0 | 1.09 | 0.91 |
| test `wirevertical` | 640,000 | 4,999 (0.78 %) | 4,448 | 0.28 | 0.30 |
| test `roughvertical` | 640,000 | 4,374 (0.68 %) | 943 | 0.30 | 0.29 |
| test `verticallevel` | 960,000 | 1,577 (0.16 %) | 0 | 0.53 | 0.40 |
| test `verticalgeopotential` | 960,000 | 2,019 (0.21 %) | 1 | 0.64 | 0.51 |
| test `verticalground` | 960,000 | 9,970 (1.04 %) | 3 | 0.62 | 0.45 |
| test `verticaltkelevel` | 960,000 | 1,830 (0.19 %) | 1,082 | 1.18 | 0.96 |
| section across the AROME 2.5 km domain | 1,080,000 | 14 (0.00 %) | 13 | 0.50 | 0.32 |
| across the North Pole, lat/lon 0.25° | 1,080,000 | 199 (0.02 %) | 29 | 0.43 | 0.32 |
| across the North Pole, T1798 | 1,080,000 | 1,605 (0.15 %) | 51 | 1.59 | 0.45 |

The differences have four causes:

1. **End points.** The scan missed end points that fall on a grid point, which is common on
   regular grids. The wall then stopped one cell short. The walk draws that last column.
2. **Direction and thinning.** The scan traced each great circle from an arbitrary triangle,
   so some sections came out backwards. The thinning (`fracdx` 0.4, `skipmax` 3) keeps
   points depending on the order in which it meets them. In the wireframe test `wirevertical`,
   the diagonals of the quads change because different points are kept.
3. **Precision.** Crossings and edge weights are computed in double precision. They move by
   up to 0.13 % of an edge.
4. **Aliasing.** Walls seen nearly edge-on are drawn as thin stripes, and a small change of
   position changes which pixels they cover. With the thinning turned off in both builds
   (`contour.fracdx 0`), `glob025verticaltke` still differs by 1,848 pixels, all of them in
   such stripes.

![Test wirevertical: same wall, other quads kept by the thinning.](fig/walk/walk_wirevertical.png)

![Test glob025verticaltke: stripes of walls seen edge-on.](fig/walk/walk_glob025verticaltke.png)

![Test tempvertical3: end of the wall (red line) and small value changes.](fig/walk/walk_tempvertical3.png)

![Across the North Pole on T1798: the gap of the polar cap is still there, moved by one pixel.](fig/walk/walk_pole_t1798.png)

# Limits

- **Polar caps** of Gaussian grids are still not crossed: there is a gap at the pole, as with
  the scan (issue 8 of `NEXT.md`).
- **Re-entry search.** The walk looks for the next piece by sampling the arc every `h` (half the
  median edge). A detour outside a limited-area domain finds the domain again. A corner of the
  domain cut by less than about `h` can be missed.
- **Thinning.** The thinning is kept for now, so that the images stay close to the old ones.
  Removing it (issue 4) is a separate change.
- **Debug output.** `vertical.debug.on` now prints 9 decimals, plus the `t` of each crossing.
  The scripts in `tools/` read both formats.

# Reproducing

From the top of the tree, with a built tree of `vertical-heights` in `OLD`:

```sh
share/doc/vertical/tools/walk.sh $OLD OUT                  # images, times, cost.sh in both trees
python3 share/doc/vertical/tools/compare_walk.py OUT share/doc/vertical/fig/walk
python3 share/doc/vertical/tools/walk_stress.py OUT/stress  # pieces, end points, direction
python3 share/doc/vertical/tools/gaps.py OUT/gaps           # coverage of 40 random sections
```
