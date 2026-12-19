---
title: "glgrib vertical sections (FieldVertical)"
subtitle: "How the algorithm works, what it does well and where it fails"
date: 2026-12-06
---

# Summary

A `VERTICAL` field draws walls standing on the globe along a path of great-circle arcs. The
wall shows one GRIB field per level (one file per level, `--field[0].path`), coloured by the
palette. The code is `src/glGrib/FieldVertical.cc` (532 lines) and the shaders `VERTICAL.vs`
and `VERTICAL.fs`.

The way the section points are found is sound: they are the exact crossings of the plane of
each great circle with the edges of the grid, and the values are interpolated linearly on
those edges. On 120 random sections over three grids, the arcs are covered without gaps, apart
from the polar caps of Gaussian grids, where the grid has no triangles.

The problems are elsewhere:

| | Problem | Effect |
|---|---|---|
| V1 | Without a height option, the wall gets an invented shape, `z (0.1 + x (1 − x))` | Default output is misleading |
| V2 | Heights are given in Earth radii (uniform step or a list), never from the data | No real vertical coordinate, no geopotential |
| V3 | Nothing is drawn in plane projections (LATLON, MERCATOR, POLAR) | The field silently disappears |
| V4 | Sections shorter than 1° (111 km) are dropped | Unusable on limited-area models |
| V5 | A single level draws nothing | Silent |
| V6 | Each section scans every triangle of the grid, on one thread | 1.1 s per section on a 4.3 M-point grid |
| V7 | Options `vertical.palette`, `vertical.path`, `vertical.scale` are never read | Documented but ignored |
| V8 | Discontinuity markers leave `gl_Position` unset in the vertex shader | Undefined behaviour, invisible so far |
| V9 | The light option is ignored | Minor |

Point decimation, a step that drops about 29 % of the points, has no visible effect at globe
scale and little use.

# The algorithm

## Input

- `--field[0].vertical.lon` and `--field[0].vertical.lat`: the corners of the path. Consecutive
  points make sections; a latitude ≥ 1440 (e.g. 9999) breaks the path (test `tempvertical2`).
- `--field[0].path`: one GRIB file per level, bottom to top; all must share the same grid.
- Height of the levels: `vertical.height.uniform.on` with `uniform.dz` (Earth radii per level),
  or `vertical.height.constant.on` with `constant.levels` (Earth radii), or neither (V1).

## Points of a section (`FieldVertical::setup`, lines 306-334)

For each section between `xyz1` and `xyz2`, glgrib computes the normal `n = xyz1 × xyz2` of the
plane of the great circle. The great circle is then the zero contour of the function
`dot (n, xyz)` over the grid. glgrib finds it with its generic contour tracer
(`Contour::processTriangles`, `include/glGrib/Contour.h`), the one used by `CONTOUR` fields:

1. The tracer visits every triangle of the grid, follows the contour from triangle to
   triangle through their shared edges, and calls `push` at each crossed edge AB with the
   fraction `a` of the crossing.
2. `push` places the point at `normalize ((1 − a) A + a B)`. Since the plane goes through the
   centre of the Earth, this is the exact crossing of the edge with the great circle.
3. The point is kept only if it lies on the minor arc between `xyz1` and `xyz2`: its
   coordinates in the basis `(xyz1, xyz2, n)` must be positive.
4. When the tracer enters or leaves the arc, `look4end` checks whether `xyz1` or `xyz2` lies
   in the current triangle, and adds it.
5. A point closer to the previous one than 0.4 times the previous spacing is dropped, unless
   three points in a row were dropped (`contour.fracdx`, `contour.skipmax`).

The tracer follows the whole great circle, not only the arc. When it starts in the middle of the
arc, the arc comes out in two pieces, separated by a discontinuity marker (a point with latitude
2π).

![The points of two sections on a coarse grid (T31, stretched), from the debug output (`vertical.debug.on`). Each point is the crossing of an edge of the grid (grey) with the great circle; the red crosses are the points dropped by the decimation.](fig/points.png)

## Values (lines 397-526)

For each level, each point takes `(1 − a) v(A) + a v(B)`. With `rough.on`, it takes the
nearest vertex instead. The two ends of a section use barycentric weights in their triangle.
If one of the vertices is missing, the point is missing.

The values are then normalised into (0, 1] over the min and max of all levels; 0 marks a
missing value.

## Drawing (`render`, `VERTICAL.vs`)

The points of all sections form one array of `Nx` points. The wall is drawn as
`(Nx − 1) × (Nz − 1)` instances of a quad. Each instance reads its 4 corners from shader
storage buffers (positions, values, heights) and draws two triangles. The vertex is pushed
out radially by the height of its level (`scale0 × (1 + z)`).

The fragment shader is the one of `SCALAR`. It discards fragments where the interpolated
missing flag is positive, which happens on quads touching a missing value or a marker.

![The wall: Nx points along the path, Nz levels; each quad is one instance. Quads next to a marker are discarded.](fig/wall.png)

![The VERTICAL tests of the test suite (reference images).](fig/tests.png)

# What works

## Coverage of the arcs

`tools/gaps.py` draws 40 random sections on three grids. It reads the debug output to check
whether the points cover each arc from end to end.

| Grid | Sections | 1 piece | 2 pieces | Arc not covered |
|---|---:|---:|---:|---|
| t31c2.4 (stretched Gaussian) | 40 | 30 | 10 | sections 18 (22 %) and 19 (7 %) |
| t479 (Gaussian) | 40 | 28 | 12 | none |
| glob025 (lat/lon 0.25°) | 40 | 28 | 12 | none |

A quarter of the arcs come in two pieces. The pieces join without a gap: they overlap at the
point where the tracer started.

The two cut sections end near (−169°, −41°). That point is the far side of the stretched
grid, where the cap around the pole of the grid has no triangles. `SCALAR` leaves the same
hole. On unstretched grids the cap is a fraction of a degree wide.

![A path through the far side of the T31 c2.4 grid: the sections stop at the edge of the uncovered cap around the pole of the grid.](fig/polecap.png)

## Rough mode

![rough.on puts each point on the nearest vertex of its edge: the wall follows the grid.](fig/rough.png)

## Missing values

![Missing values (test data atourx01miss): each quad touching a missing value is discarded, level by level.](fig/missing.png)

# Problems

## V1: the default height is an invented shape

Without `height.uniform.on` or `height.constant.on`, line 505 gives each point the height
`z (0.1 + (1 − x) x)`. Here `z = k / (Nz − 1)` is the rank of the level and `x` the position
along the section, from 0 to 1. The top of the wall is a bump that does not depend on the
data: 0.1 Earth radius at the ends, 0.35 in the middle. The tests `wirevertical` and
`roughvertical` use this mode.

## V2: no real vertical coordinate

The two other modes take heights in Earth radii: a constant step (`uniform.dz`, 0.05 by
default, i.e. 320 km per level) or a list (`constant.levels`). For pressure levels, the
user must convert them to heights and choose an exaggeration by hand. Below, the 12 levels
1000-100 hPa use the standard atmosphere heights exaggerated 50 times.

The heights cannot come from the data. Yet the geopotential is in the test data (`z` on 34
pressure levels of glob025), and the code already has a buffer for one height per point
(`heightbuffer`, `Nx × Nz`). In the default mode, that buffer is filled with the invented
shape of V1.

![The same section, 12 pressure levels, in the three height modes.](fig/modes.png)

## V3: nothing is drawn in plane projections

`scalePosition` moves the vertices of plane projections along the depth axis only. The wall
therefore collapses to a line of zero area, and nothing is drawn, without a warning.

![The same section in XYZ and in the plane projections.](fig/projections.png)

## V4: sections shorter than 1° are dropped

Line 317 skips a section when `|xyz1 × xyz2| < sin 1°`. A 0.8° section from (10E, 45N) gives
no point at all, while 1.5° gives 10. This also covers nearly antipodal points, where the
great circle is undefined. But 1° (111 km) is much longer than the grid spacing of limited-area
models, for which short sections are the most useful.

## V5: a single level draws nothing

With one file, `Nz − 1 = 0` instances are drawn. In the default mode, `z = k / (Nz − 1)` also
divides by zero. Nothing tells the user.

## V6: cost

Each section scans every triangle of the grid (`processTriangles`). Sections run in parallel,
but one section runs on a single thread. Run time and peak memory, two levels:

| Sections | lat/lon 0.25° (1.0 M points): time (s) | memory (MB) | T1798 (4.3 M points): time (s) | memory (MB) |
|---:|---:|---:|---:|---:|
| field alone (`SCALAR`) | 0.32 | 120 | 0.43 | 153 |
| 1 | 0.35 | 116 | 1.52 | 156 |
| 2 | 0.36 | 118 | 1.50 | 164 |
| 4 | 0.40 | 122 | 1.96 | 180 |
| 8 | 0.43 | 130 | 2.25 | 214 |
| 16 | 0.66 | 142 | 3.79 | 263 |
| 32 | 0.85 | 142 | 6.43 | 273 |

The regular lat/lon grid is cheap. On the Gaussian grid, one section costs 1.1 s, and 32
sections cost 6 s on 14 threads. A section of a few hundred points should cost almost nothing:
walking from triangle to triangle along the arc, starting from the triangle that contains
`xyz1`, visits only the triangles crossed.

![Run time and peak memory against the number of sections (2 levels); dotted: the field alone.](fig/cost.png)

## V7: three options are ignored

`vertical.palette`, `vertical.path` and `vertical.scale` are declared and documented in
`--help`, but the code reads `palette`, `path` and `scale` of the field.

## V8: markers leave the vertex position unset

For a marker (latitude 2π), `VERTICAL.vs` sets the missing flag but not `gl_Position`. The
triangles touching it are discarded by the fragment shader, so nothing has shown so far. But
an unset `gl_Position` is undefined, and a driver could rasterise those triangles anywhere.

## V9 and smaller points

- The light option (`--scene.light.on`) is ignored. A wall would also need the normal of its
  plane, not the radial normal used for the ground.
- The grid options of the field (`--field[0].geometry.*`) are ignored (`opts_geom` is a
  default `OptionsGeometry`).
- The values are packed into (0, 1] with `Nmax = 65536` on the CPU, but unpacked with
  `Nmax − 1` in the shader. The error is below 10⁻⁹ of the range: harmless, but the packing
  itself is useless with float buffers.

## Decimation

The decimation drops about 29 % of the points on all three grids. These are mostly points
very close to the previous one, where the arc passes near a vertex: see the peak near 0 km in
the histogram of the lat/lon grid. On the whole section above (12 levels, constant heights),
keeping every point (`contour.fracdx 0`) changes 126 pixels out of 1.08 million, by at most 3
colour levels.

The decimation saves vertices that are cheap anyway, and loses data when the user zooms in.
Removing only near-duplicate points, closer than a small fraction of the grid spacing, would
be enough.

![Distance between consecutive points, all crossings and after the decimation, 40 random sections.](fig/spacing.png)

# Proposals

1. **Heights (V1, V2).**
   - Make `uniform.on` the default and remove the invented shape.
   - Give heights in kilometres with an exaggeration factor, instead of Earth radii.
   - Add `vertical.height.path`: one geopotential (or height) file per level, interpolated like
     the values into the existing `Nx × Nz` height buffer.
2. **Walk along the arcs (V4, V6).** Find the triangle containing `xyz1`, then cross from
   triangle to triangle through the edge the arc leaves by, until the triangle containing
   `xyz2`. Each section gets its points in order, in one piece, at the cost of the points
   only. The 1° limit can then go, keeping only a test for antipodal points. A cheaper first
   step: test each triangle against all sections in a single scan.
3. **Plane projections (V3).** Either draw the path as a line with a warning, or open a 2D
   panel (distance × height). The panel is the usual way to show a cross-section on a map.
4. **Messages (V4, V5).** Warn about sections that are dropped and about single-level fields.
5. **Clean-up (V7, V8, decimation).**
   - Remove or connect the three unused options.
   - Give markers a position outside the clip volume.
   - Replace the decimation by the removal of near-duplicates.
   - Remove the value packing.
6. **Light (V9).** Use the normal of the plane of the section.

# Reproducing

From the top of the tree, with a build of master:

```
share/doc/vertical/tools/render.sh OUT        # scenes and debug output
python3 share/doc/vertical/tools/gaps.py OUT  # random sections, coverage
share/doc/vertical/tools/cost.sh OUT/cost.txt # run time and memory
python3 share/doc/vertical/tools/figures.py OUT share/doc/vertical/fig
```
