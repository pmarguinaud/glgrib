---
title: "glgrib streamlines"
subtitle: "Algorithm, performance and implementation of FieldStream"
date: 2026-12-02
---

# 1. Summary

glgrib draws streamlines of a wind field (`--field[0].type STREAM`, two GRIB
files U and V). The lines are computed once, on the CPU, when the field is
loaded (`FieldStream::setup`), then drawn every frame by the `STREAM` shader
program as instanced segments.

Main findings:

- **Algorithm.** A streamline is a walk from triangle to triangle of the grid
  triangulation. In each triangle the line is a straight segment whose
  direction is the wind interpolated at the entry point; the direction is
  re-evaluated only when the line crosses an edge. This is a first-order
  (Euler-like) scheme with a step equal to the triangle size. It is simple
  and fast, but it drifts: around a vortex, lines spiral outwards instead of
  closing (section 3.4).
- **Density.** Seeds are a regular sub-sample of the triangles. There is no
  control of the distance between lines and no length limit: lines run until
  they leave the domain or come back into a triangle they have already
  crossed. Lines converge into bundles and leave gaps; on the global 0.25°
  test, each crossed triangle is crossed **5 times on average**, and one line
  has 38,398 points.
- **Performance.** Computing the lines takes 3 ms to 0.52 s with 14 threads
  (0.009 s to 2.3 s with 1 thread) on the test cases. Parallel scaling is
  poor: the work is split into 16 fixed chunks, so the time is at least that
  of the largest chunk. A per-line `std::set` costs up to 40 % of the
  single-thread time; replacing it by flat marks (prototype, not committed)
  gives the same lines 1.2 to 1.7 times faster.
- **GPU.** 16 bytes per line point; the global 0.25° test uploads 113 MB and
  adds about 45 ms per frame on the integrated GPU of this laptop.
- **Defects.** The last instance of each draw reads one point past the end of
  the vertex buffer (harmless today, but rejected by WebGL2); a point of zero
  wind speed cuts its line; the meaning of `stream.density` depends on the
  grid type; Lambert winds are assumed relative to the grid.

Section 6 proposes improvements, the main one being evenly-spaced streamlines
(Jobard & Lefer); section 7 describes their implementation (option
`stream.even.on`) and compares them with the current algorithm; section 8
does the same for a second-order (midpoint) step (option
`stream.midpoint.on`). Since then the old algorithm has been removed
(section 10): glgrib now always draws evenly-spaced lines with the midpoint
step, and both options are gone.

# 2. Usage and options

```
--field[0].type STREAM
--field[0].path U.grb V.grb
--field[0].stream.density 1.0         # seeds; see 3.1
--field[0].stream.width 0.0           # 0: 1-pixel lines, > 0: wide lines (5 * width pixels)
--field[0].stream.motion.on           # animated waves moving along the lines
--field[0].stream.motion.timeaccel 10000
--field[0].stream.motion.nwaves 10    # waves over 1000 km at the maximum speed
```

Test cases in `scripts/runtest.pl`: `stream_t1198c22`, `stream_glob025`,
`stream_eurat01`, `stream_lambert`, `latlonstream`, `streammotion`.

![Global 0.25° lat/lon (`stream_glob025`): bundles of converging lines, gaps, and saturation where long lines wind around (grey lines; red arrows are the vector field).](fig/glob025.png){ width=55% }

![Regional lat/lon (`latlonstream`): lines bunch together where the flow converges and leave empty areas elsewhere; around the low, lines spiral.](fig/latlonstream.png){ width=80% }

# 3. Algorithm

Code: `src/glGrib/FieldStream.cc`, `include/glGrib/FieldStream.h`.

## 3.1 Seeds

`FieldStream::setup` (line 89):

1. loads U and V, and computes the speed and direction fields (`Loader::uv2nd`),
   used for the colour scale;
2. computes a sampling level
   `level = int (density * sqrt (number of grid points) / 40)` (line 124);
3. asks the geometry for a sub-sample of the triangles
   (`Geometry::sampleTriangle (sample, 1, level)`); each selected triangle is a
   seed.

Each geometry samples differently:

| Geometry | Sampling | Number of seeds |
|---|---|---|
| Gaussian (reduced, stretched, rotated) | every `level`-th latitude row, every `2 level`-th triangle in the row | about 1600 / density², whatever the resolution (1683 for t1198c2.2) |
| Lat/lon | row stride `level π / Δlat`, column stride `4 level Δlat / (Δlon cos φ)`, with Δlat, Δlon the domain extent in radians | depends on the domain extent and aspect ratio |
| Lambert | same formulas, extent taken from the corner latitudes and longitudes | same remark |

On Gaussian grids the strides are in grid points; on lat/lon and Lambert
grids they are scaled by the extent of the domain. A given `density`
therefore does not give the same spacing on a global and on a regional grid.

## 3.2 Starting a line

`getFirstPoint` (line 204) chooses, among the three edges of the seed
triangle, the one most perpendicular to the wind interpolated at its middle.
The line starts at the middle of that edge. The triangle on the side the wind
points to is the start of the forward walk; the triangle on the other side is
the start of the backward walk.

## 3.3 Triangle walk

`computeStreamLineDir` (line 284) walks in one direction (`sign = ±1`):

1. Coordinates are the **conformal coordinates of the geometry**
   (`getTriangleNeighbours (..., glm::vec2 P[3])`): Mercator coordinates of the
   computational sphere for Gaussian and lat/lon grids (with `fixPeriodicity`
   across the date line), projection coordinates in metres for Lambert. The
   map is conformal, so the direction of the wind components (u, v) is the
   direction of the flow in these coordinates, with no rotation. On stretched
   and rotated Gaussian grids, this is consistent with the raw u and v being
   relative to the computational sphere, as the vector layer also assumes
   (`GeometryGaussian::applyUVangle` rotates them for arrows).
2. From the current point M with direction V, the line M + λ V is intersected
   with the edges of the current triangle (`lineLineIntersect`, line 182),
   skipping the entry edge.
3. At the exit point, V is replaced by the linear interpolation of (u, v)
   between the two vertices of the exit edge; the point and the speed |V| are
   appended to the line.
4. The walk moves to the neighbour triangle across the exit edge.
5. Special case (`again_flag`, line 360): if the new V points back into the
   current triangle, the walk stays in it once more, starting from the exit
   edge.
6. Stop conditions: the exit edge is on the domain boundary, the next
   triangle has already been crossed **by this line** (set `seen`), or no exit
   edge is found.

![The walk: the direction is evaluated at each edge crossing and kept constant inside the triangle (Python re-implementation, `tools/figures.py`).](fig/walk.png){ width=60% }

`computeStreamLine` (line 394) concatenates the backward points (reversed) and
the forward points, converts them to (lon, lat) on the real sphere
(`conformal2xyz`), and appends a separator point (speed 0).

For each point, `streamline_data_t::push` (`FieldStream.h`) also stores the
cumulative `length = Σ ds / |V|` (distance on the unit sphere divided by the
speed), that is, the travel time along the line. It is used by the motion
mode.

## 3.4 Accuracy

The direction is frozen inside each triangle: this is an explicit Euler step
whose length is the size of a triangle. In a solid rotation, where the exact
streamlines are circles, the walk spirals outwards and never closes; the
error decreases only linearly with the mesh size.

![Solid rotation u = −y, v = x on a triangulated square: walk (red) against the exact circles (dashed). The drift is visible even at 32 × 32 cells.](fig/accuracy.png)

Consequences on real fields:

- around lows and highs, lines spiral instead of closing (`latlonstream`);
- two lines entering the same triangle at different points have different
  directions, so discrete lines can cross, which exact streamlines never do;
- lines are not stopped by an already crossed triangle unless they return
  exactly to it, so a drifting line can wind around many times.

## 3.5 Parallelism and output

The seeds are split into **16 fixed chunks** (`int N = 16`, line 114),
computed by an OpenMP loop (line 139); each chunk writes into its own
`streamline_data_t`, then becomes its own set of OpenGL buffers. The result is
deterministic (the order of the points does not depend on the number of
threads).

## 3.6 Rendering

Each chunk has three buffers: positions (lon, lat), speed, length. A segment
is an instance (`glVertexAttribDivisor (attr, 1)`); each instance reads three
consecutive points (`vertexLonLat0..2`), so that the joint with the next
segment can be drawn.

- `stream.width = 0`: `glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, n)`.
- `stream.width > 0`: `glDrawElementsInstanced (GL_TRIANGLES, 12, ...)`: a quad
  for the segment and a wedge for the joint (`linevertex.h`). The half-width
  is `width / scalingFactor`, multiplied by `max (0.5, 2 |V| / max |V|)`
  outside the motion mode: lines are wider where the wind is strong.
- Segments touching a separator (speed 0) get `alpha = 0` and are discarded
  in `STREAM.fs`.
- Colour: palette index from the speed. In motion mode, the colour is
  `(1 + sin ((R t_travel − timea · accelt) / tscale)) / 2`, with `t_travel`
  the travel time stored in `length` and `R = 6000 km`: waves that move along
  the lines at the local wind speed.
- Plane projections go through `compProjedPos` (2D map frame and seam clip
  distances, PR #16) like the other line layers.

# 4. Performance

## 4.1 Method

Laptop: Intel Core Ultra 7 155U (2 performance cores with hyper-threading,
8 efficiency cores, 2 low-power cores: 14 threads), integrated GPU (Mesa,
Intel Meteor Lake). glgrib master `ed37a516`, `bin/glgrib-egl` offscreen.
`FieldStream::setup` was temporarily instrumented (timers and counters, now
reverted). Times are wall-clock seconds of single runs.

## 4.2 Setup time and line statistics

Grids: `stream_t1198c22` Gaussian t1198 stretched c2.2; `stream_glob025`
global lat/lon 0.25°; `stream_eurat01` lat/lon 0.1° over Europe;
`stream_lambert` AROME Lambert 2.5 km; `latlonstream` small regional lat/lon.

| Test | Grid points | Triangles | `level` | Seeds | Line points | Max points / line |
|--------------|-------:|-------:|----:|----:|-------:|-------:|
| `stream_t1198c22` | 1,924,228 | 3,848,420 | 34 | 1,683 | 1,231,993 | 2,603 |
| `stream_glob025` | 1,038,240 | 2,073,600 | 25 | 543 | 7,068,370 | 38,398 |
| `stream_eurat01` | 386,061 | 769,600 | 15 | 518 | 245,257 | 1,365 |
| `stream_lambert` | 600,000 | 1,196,902 | 9 | 189 | 149,474 | 2,194 |
| `latlonstream` | 4,941 | 9,600 | 1 | 207 | 31,668 | 242 |

| Test | Lines, 14 threads | Lines, 1 thread | Load U, V | Speed/direction | GPU upload |
|---|---:|---:|---:|---:|---:|
| `stream_t1198c22` | 0.185 | 0.754 | 0.078 | 0.032 | 0.043 |
| `stream_glob025` | 0.524 | 2.281 | 0.041 | 0.006 | 0.047 |
| `stream_eurat01` | 0.034 | 0.073 | 0.026 | 0.004 | 0.016 |
| `stream_lambert` | 0.021 | 0.075 | 0.061 | 0.024 | 0.011 |
| `latlonstream` | 0.003 | 0.009 | 0.006 | 0.001 | 0.008 |

The line computation dominates the setup on large grids. Its cost is
proportional to the number of line points (one triangle crossing per point),
not to the grid size: `stream_glob025` has half as many grid points as
`stream_t1198c22` but 5.7 times more line points, because its lines are very
long.

## 4.3 Redundancy

| Test | Triangle crossings | Distinct triangles crossed | Crossed more than once | Crossings / distinct | Fraction of triangles crossed |
|---|---:|---:|---:|---:|---:|
| `stream_t1198c22` | 1,226,036 | 659,611 | 187,844 | 1.86 | 17 % |
| `stream_glob025` | 7,067,652 | 1,413,769 | 933,169 | 5.00 | 68 % |
| `stream_eurat01` | 243,683 | 144,560 | 39,093 | 1.69 | 19 % |
| `stream_lambert` | 148,880 | 106,650 | 18,535 | 1.40 | 9 % |
| `latlonstream` | 31,567 | 8,113 | 6,049 | 3.89 | 85 % |

Lines from different seeds share many triangles: they converge and then run
along each other. On `stream_glob025`, 80 % of the work is spent on triangles
already crossed by another line, and the picture is saturated.

## 4.4 Parallel scaling

The time with 14 threads is only 2 to 4.4 times shorter than with 1 thread.
Two reasons:

1. **16 fixed chunks.** The cost of a chunk depends on the length of its lines;
   on `stream_glob025` the largest chunk takes 0.2 to 0.27 s while the mean is
   0.14 s. With 8 or more threads, the time is that of the largest chunk.
2. **Heterogeneous cores.** On this processor, only 2 cores run at 4.8 GHz;
   the sum of the chunk times grows from 1.34 s (1 thread) to 2.27 s
   (14 threads), because threads land on slower cores and share memory
   bandwidth.

`stream_glob025`, line computation with the flat-mark prototype of 4.5:

| Threads | 1 | 2 | 4 | 6 | 8 | 14 |
|--------------|-------:|-------:|----:|----:|-------:|-------:|
| Time (s) | 1.345 | 0.740 | 0.496 | 0.493 | 0.360 | 0.360 |

## 4.5 Cost of the per-line set

`seen` is a `std::set<int>` per line: one allocation and a tree insertion per
crossed triangle. A prototype replaced it by a thread-local array of marks
(one `int` per triangle, stamped with a line number, plus the list of marked
triangles for the backtracking of `again_flag`). The lines are identical (same
number of points; images equal within the 0–21 pixel run-to-run noise of
these tests):

| Test | 1 thread, set | 1 thread, marks | 14 threads, set | 14 threads, marks |
|---|---:|---:|---:|---:|
| `stream_t1198c22` | 0.754 | 0.640 | 0.185 | 0.153 |
| `stream_glob025` | 2.281 | 1.345 | 0.524 | 0.360 |
| `stream_eurat01` | 0.073 | 0.049 | 0.034 | 0.021 |
| `stream_lambert` | 0.075 | 0.064 | 0.021 | 0.020 |
| `latlonstream` | 0.009 | 0.006 | 0.003 | 0.003 |

The prototype was not committed.

## 4.6 Rendering

Each line point takes 16 bytes on the GPU (lon, lat, speed, length):
`stream_glob025` uploads 7.07 M points, 113 MB, in 16 buffers and 16 draw
calls per frame. Offscreen, 101 frames of `stream_glob025` take 10.3 s with
the streamlines and 5.8 s with a scalar field only (both including the PNG
writing of each frame): about **45 ms per frame** for 7 M segments on this
integrated GPU. Wide lines (`width 1`) and 1-pixel lines (`width 0`) cost the
same.

# 5. Defects found

| # | Defect | Effect | Where |
|---|---|---|---|
| 1 | No spacing control, no length limit | bundles, gaps, saturation (4.3); long setup on global grids | `computeStreamLineDir` |
| 2 | Direction frozen per triangle (first order) | spirals around vortices, lines can cross (3.4) | `computeStreamLineDir` |
| 3 | Last instance reads point `n` of an `n`-point buffer (`vertexLonLat2` = point i + 2, `n − 1` instances) | out-of-range read, invisible today (segment discarded); WebGL2 rejects such draws | `streamline_t::setup`, `render` |
| 4 | A point of zero speed is pushed with `d = 0`, the separator value | the line is cut there (seen on `stream_lambert`: 190 separators for 189 seeds) | `streamline_data_t::push` |
| 5 | Sampling strides scaled by the domain extent on lat/lon and Lambert grids | `stream.density` gives different spacings depending on the grid | `sampleTriangle` |
| 6 | 16 fixed chunks | poor load balance (4.4) | `FieldStream::setup` |
| 7 | `std::set` per line | up to 40 % of the single-thread time (4.5) | `stream_seen_t` |
| 8 | Lambert u, v assumed relative to the grid | lines rotated by the meridian convergence for winds relative to the Earth; the GRIB flag (`resolutionAndComponentFlags`) is not read | `FieldStream`, `GeometryLambert` |
| 9 | Colour from the raw speed, palette range from the scaled speed | colours off by the map factor when `--field[0].geometry.gaussian.apply_norm_scale.on` is used on stretched grids | `FieldStream::setup`, `Loader::uv2nd` |
| 10 | Earth radius 6000 km in the motion shader | wave speed 5 % off | `STREAM.fs` |
| 11 | Lines computed once, in grid units | density does not follow the zoom | `FieldStream::setup` |
| 12 | Sampling stride 0 on small lat/lon grids | floating-point exception (fixed, section 8.4) | `GeometryLatLon::sampleTriangle` |

# 6. Proposals

In order of benefit:

1. **Evenly-spaced streamlines** (implemented, section 7) (B. Jobard, W. Lefer, *Creating
   evenly-spaced streamlines of arbitrary density*, 1997). Lines are grown one
   at a time; a line stops when it comes closer than `d_test` to an existing
   line; new seeds are taken at distance `d_sep` from existing lines. A grid
   of cells on the sphere (for instance the triangles grouped by the current
   sampling level, or bins of the unit-sphere coordinates) answers the
   "is there a line nearby" query. This removes the bundles, the gaps and the
   saturation (defects 1, 5), gives a `stream.density` in kilometres (or in
   pixels, if recomputed on zoom, defect 11), and reduces the number of
   points: on `stream_glob025`, 80 % of the current crossings would not be
   done. The algorithm is sequential; it can be parallelized by tiles with a
   halo, but the expected time is already low once redundancy is gone.
2. **Second-order integration** (implemented, section 8). Inside a triangle the field is linear
   (barycentric interpolation). A midpoint step per crossing (predict the
   exit point, evaluate the wind in the middle of the chord, recompute the
   exit) costs about twice as much and removes most of the drift. The exact
   solution in a linear field (Nielson & Jung, 1999) is the reference if
   lines must never cross.
3. **Limits**: maximum length (km) and minimum speed, to stop lines in calm
   areas and in loops.
4. **Performance**: flat marks instead of `std::set` (measured, 4.5); one task
   per seed with dynamic scheduling, results concatenated in seed order to
   stay deterministic (defects 6, 7); a single vertex buffer with one draw
   call.
5. **Small fixes**: draw `n − 2` instances or append one more point
   (defect 3); store a speed of `max (|V|, ε)` for real points so that 0
   only marks separators (defect 4); Earth radius 6371 km (defect 10); read
   the component flag for Lambert winds (defect 8); use the same speed for
   colour and palette (defect 9).

Items 3 to 5 are small and local. Items 1 and 2 change the pictures; the
reference images of the six stream tests would have to be regenerated.

# 7. Evenly-spaced streamlines (branch `stream-even`)

Proposal 1 is implemented behind a new option; the current algorithm stays
the default and is unchanged (same images as master, within the 0–24 pixel
run-to-run noise of these tests).

## 7.1 Options

```
--field[0].stream.even.on              # evenly-spaced streamlines
--field[0].stream.even.dsep 0          # distance between lines, km; 0: automatic
--field[0].stream.even.dtest 0.5       # a line stops closer than dtest * dsep to another line
--field[0].stream.even.minlen 1.0      # lines shorter than minlen * dsep are dropped
```

Automatic spacing: `dsep = density * sqrt (domain area) / 80` (the area is the
sum of the areas of the grid triangles). This is half the spacing of the
current seeds, and keeps the direction of the existing option: as for the
current algorithm, a **larger `density` gives fewer lines**, which is the
opposite of what the name says. A global grid gives `dsep` ≈ 280 km.

## 7.2 Implementation

`FieldStream::computeEvenStreamLines` (`FieldStream.cc`):

1. **Samples.** Every accepted line is sampled on the unit sphere (at least
   every `dtest / 2`); the samples are stored in a hash of 3D cells of size
   `dsep`, so that "is there a sample closer than r" only looks at 27 cells.
   Each sample keeps its line, its arc length, its tangent and its triangle.
2. **Growing a line.** From a seed inside a triangle (`getInteriorPoint`:
   barycentric weights, interpolated wind), the line is grown forwards and
   backwards with the existing triangle walk (`computeStreamLineDir`). A new
   hook (`accept_t`) is called for each new point: the line stops if a sample
   of another line is closer than `dtest`, or a sample of the same line that
   is more than `2 dsep` away along the line (this stops spirals and loops).
   A line shorter than `minlen` is dropped and its samples removed.
3. **Seeds.** Every `dsep / 2` along an accepted line, two candidate seeds are
   taken at distance `dsep` on both sides; a candidate is used if no sample is
   closer than `dsep`. `Geometry::locateTriangle`, starting from the triangle
   of the sample, finds the triangle of the candidate (or −1 outside the
   domain). New lines go into a queue, processed in order (breadth first).
4. **Coverage.** The current regular seeds are scanned in order; each one far
   enough from all lines starts a new family of lines. This covers regions
   that the families cannot reach (domain edges, calm areas).

The line computation is sequential and deterministic; only the area sum
(fixed chunks, added in order) is parallel. The lines are distributed over
the 16 vertex buffers; buffers left empty are now handled (the size was
`-1` as an unsigned integer).

## 7.3 Comparisons

Same command lines as the test cases, with `--field[0].stream.even.on` added
(`tools/compare.pl`); 14 threads available.

| Test | Current: lines | points | time (s) | Even: lines | points | time (s) |
|---|---:|---:|---:|---:|---:|---:|
| `stream_t1198c22` | 1,683 | 1,230,310 | 0.175 | 908 | 188,258 | 0.385 |
| `stream_glob025` | 543 | 7,067,827 | 0.570 | 275 | 202,430 | 0.236 |
| `stream_eurat01` | 518 | 244,739 | 0.016 | 817 | 103,906 | 0.104 |
| `stream_lambert` | 190 | 149,284 | 0.021 | 2,150 | 262,306 | 0.368 |
| `latlonstream` | 208 | 31,460 | 0.004 | 336 | 12,364 | 0.024 |

- Points (GPU memory, drawing time) drop by a factor 35 on the global grid,
  6.5 on t1198c2.2, 2.4 on EURAT01 and 2.5 on latlonstream.
- `stream_lambert` sets `density 0.5`, so `dsep` is half the automatic value
  over a small domain: 2,150 lines, many of them short, in the noisy surface
  wind over land.
- Time: the evenly-spaced lines are computed on one core; they are faster than
  the current algorithm on the global grid (fewer points) and slower elsewhere.
  On t1198c2.2, 0.26 s of the 0.385 s go to the lines, the rest to the area.
  The time is spent in the hash queries and in `conformal2xyz` for every new
  point.

![Global 0.25° (`stream_glob025`): bundles and saturation disappear.](fig/even-stream_glob025.png)

![Stretched Gaussian t1198c2.2 (`stream_t1198c22`): the spacing is uniform on the Earth, whatever the local grid resolution.](fig/even-stream_t1198c22.png)

![Regional lat/lon (`latlonstream`): the low is drawn with closed rings instead of a thick spiral.](fig/even-latlonstream.png)

![EURAT01 (`stream_eurat01`).](fig/even-stream_eurat01.png)

![AROME 2.5 km (`stream_lambert`, `density 0.5`): dense, short lines over land, where the surface wind is noisy; a minimum speed or length (proposal 3) would help.](fig/even-stream_lambert.png)

![Spacing `dsep` 50, 100, 200 km (`latlonstream`, `dtest 0.5`): 240, 100, 35 lines.](fig/even-dsep.png)

![Stop distance `dtest` 0.3, 0.5, 0.9 (`latlonstream`, `dsep 100`): small values give long lines that come close to each other; large values give short lines and more gaps.](fig/even-dtest.png)

Also checked: lines cross the date line on global lat/lon grids (LATLON view
centred on 180°), go across both poles, work in the polar stereographic view,
with wide lines (`width 1`) and with the motion mode.

## 7.4 Tests

Three test cases are added to `scripts/runtest.pl`, with reference images:
`stream_even_glob025`, `stream_even_t1198c22`, and `stream_even_latlon`
(`latlonstream` with `dsep 100`).

## 7.5 Not done

- Second-order integration (proposal 2): the lines still drift inside vortices,
  but the stop rule now cuts the spirals.
- Minimum speed and maximum length (proposal 3).
- A spacing in pixels recomputed on zoom.
- Parallel line computation.

# 8. Second-order integration (branch `stream-midpoint`)

Proposal 2 is implemented behind a new option, for both the current and the
evenly-spaced algorithms; without the option the lines are unchanged.

## 8.1 Option and method

```
--field[0].stream.midpoint.on          # midpoint step in each triangle
```

In each triangle, the walk now first predicts the exit point E with the wind
V at the entry point M (as before), evaluates the wind Vq at the middle of
the chord, Q = (M + E) / 2, by linear (barycentric) interpolation in the
triangle, and uses Vq as the direction from M (`midpointDirection`,
`FieldStream.cc`). If Vq turns back (Vq · V ≤ 0) or would leave through the
entry edge, the first-order direction is kept. The cost is one more
edge intersection and one interpolation per triangle crossing.

## 8.2 Accuracy on a synthetic vortex

`tools/vortex.pl` writes U and V GRIB files of a solid-body rotation of the
atmosphere around an axis through 47° N, 10° W, on the grid of
`advection_850.grib` (0.5°) or on the same domain at another spacing. The
exact streamlines are circles around that point. The drift of a line is the
range of its angular distance to the axis, in km, divided by the number of
turns (temporary instrumentation; evenly-spaced lines with `dsep 150`):

| Grid | Current | Current + midpoint | Even | Even + midpoint |
|---|---:|---:|---:|---:|
| 1° | 142.6 | 3.2 | 51.9 | 6.0 |
| 0.5° | 77.1 | 0.76 | 74.8 | 0.89 |
| 0.25° | 39.7 | 0.20 | 38.2 | 0.46 |

(mean drift in km per turn.) The first-order walk halves its drift when the
spacing is halved; the midpoint step divides it by about 4 (second order) and
is 100 to 200 times more accurate at 0.5° and 0.25°.

![Synthetic vortex, 0.5° grid (LATLON view, so the circles look like ellipses): the first-order lines spiral outwards; with the midpoint step they close.](fig/midpoint-vortex.png)

## 8.3 Real fields

| Test | Current: lines / points / s | + midpoint | Even | Even + midpoint |
|---|---|---|---|---|
| `stream_t1198c22` | 1,683 / 1,230,310 / 0.18 | 1,683 / 1,201,790 / 0.17 | 908 / 188,258 / 0.39 | 915 / 188,852 / 0.40 |
| `stream_glob025` | 543 / 7,067,827 / 0.54 | 543 / 7,108,846 / 0.48 | 275 / 202,430 / 0.23 | 277 / 207,493 / 0.25 |
| `stream_eurat01` | 518 / 244,739 / 0.022 | 518 / 242,212 / 0.016 | 817 / 103,906 / 0.10 | 851 / 105,003 / 0.12 |
| `stream_lambert` | 190 / 149,284 / 0.020 | 190 / 154,559 / 0.017 | 2,150 / 262,306 / 0.37 | 2,197 / 261,795 / 0.38 |
| `latlonstream` | 208 / 31,460 / 0.003 | 208 / 31,382 / 0.003 | 336 / 12,364 / 0.024 | 282 / 13,012 / 0.026 |

The midpoint step does not change the time measurably. On real fields the
difference is mostly in the cores of lows: with the first-order walk, the
outward drift balances the inward convergence of the real flow, and the lines
pile up on a ring around an empty core; with the midpoint step they spiral
in, as the converging flow at 850 hPa does.

![Cores of lows: `latlonstream` (top) and the southern low of `stream_glob025` (bottom).](fig/midpoint-crops.png)

![`latlonstream`, four variants.](fig/midpoint-latlonstream.png)

![`stream_glob025`, four variants.](fig/midpoint-stream_glob025.png)

![`stream_t1198c22`, four variants.](fig/midpoint-stream_t1198c22.png)

![`stream_eurat01`, four variants.](fig/midpoint-stream_eurat01.png)

![`stream_lambert`, four variants.](fig/midpoint-stream_lambert.png)

## 8.4 Other change and tests

- `GeometryLatLon::sampleTriangle` divided by zero (floating-point exception)
  on lat/lon grids small enough for the sampling level to be 0, for instance
  the 1° vortex (41 × 31 points). A stride of 0 is now replaced by 1; other
  strides are unchanged (they can be negative, for domains that cross
  longitude 0, and the modulo still works).
- New test cases: `stream_midpoint` (`latlonstream` with the midpoint step)
  and `stream_even_midpoint` (`stream_even_latlon` with the midpoint step).

## 8.5 Suggestion

The midpoint step costs nothing measurable and is much more accurate; it
could become the default (the reference images of the stream tests would
change). This was done, see section 10.

# 9. Reproducing

- Figures 3 and 4: `python3 share/doc/stream/tools/figures.py share/doc/stream/fig`.
- Synthetic vortex of section 8: `perl share/doc/stream/tools/vortex.pl --out DIR/vortex [--res 0.25]`.
- Comparisons of sections 7 and 8: `perl share/doc/stream/tools/compare.pl --out DIR`
  `[--variant 'label=options' ...]`, with glgrib built from commit 8b2c2d8f
  (branch `stream-midpoint`, before section 10: the options it compares no
  longer exist)
  (side-by-side images; the statistics need a temporary `STREAMSTATS` print
  in `FieldStream::setup`).
- Figures 1 and 2: `AUTO=1 NAME=stream_glob025 perl scripts/runtest.pl` (and
  `NAME=latlonstream`), images in `test.run/<name>/TEST_0000.png`.
- Measurements: temporary instrumentation of `FieldStream::setup` (timers
  around loading, `uv2nd`, sampling, line computation and buffer creation;
  per-triangle crossing counters), environment variable
  `GLGRIB_STREAM_STATS`, `OMP_NUM_THREADS` 1 to 14. Not committed.

# 10. Old algorithm removed

The evenly-spaced lines with the midpoint step are now the only algorithm:

- removed: the regular seeding with 16 parallel chunks
  (`FieldStream::computeStreamLine`, `getFirstPoint`), the first-order step,
  and the options `stream.even.on`, `stream.midpoint.on`,
  `stream.even.dtest` (now fixed at 0.5) and `stream.even.minlen` (now fixed
  at 1);
- `stream.even.dsep` becomes `stream.dsep` (km; 0, the default: from
  `stream.density` and the area of the domain, as in 7.1);
- `stream.density`, `stream.width` and `stream.motion.*` are unchanged;
- the test cases `stream_even_*`, `stream_midpoint` and
  `stream_even_midpoint` are removed; the remaining stream tests
  (`stream_t1198c22`, `stream_glob025`, `stream_eurat01`, `stream_lambert`,
  `latlonstream`, `streammotion`) have new reference images.

Check: `latlonstream` with `--field[0].stream.dsep 100` gives the same image
as the former `stream_even_midpoint` reference (0 pixels differ).

# 11. Limits, small fixes, performance (proposals 3 to 5)

## 11.1 Limits (proposal 3)

```
--field[0].stream.minspeed 0    # lines stop where the wind is slower (m/s); 0: no limit
--field[0].stream.maxlen 0      # maximum length of a line (km); 0: no limit
```

A seed slower than `minspeed` starts no line. `maxlen` is the total length:
the backward half gets what the forward half left. Both are off by default.
New test case: `stream_limits` (`latlonstream` with `minspeed 3`, `maxlen 1000`).

![`latlonstream`: defaults, `minspeed 3`, `maxlen 1000`.](fig/limits-latlonstream.png)

![`stream_lambert`: `minspeed 3` empties the calm areas of AROME.](fig/limits-stream_lambert.png)

![`stream_glob025`: `maxlen 1000` cuts the long zonal lines into pieces.](fig/limits-stream_glob025.png)

## 11.2 Small fixes (proposal 5)

| Defect | Fix |
|---|---|
| 3: last instance reads past the buffer | `n − 2` instances: the last point of a buffer is always a separator |
| 4: zero speed = separator | speeds stored as `max (speed, 10⁻⁶)` |
| 8: Lambert winds assumed grid-relative | `uvRelativeToGrid` read into `FieldMetadata`; Earth-relative Lambert winds are rotated to the grid (angle from `applyUVangle`, on copies of the cached buffers) |
| 9: colour from the raw speed | the line speed is `|(u, v)|` times the factor `data_n / |(u, v)|`, interpolated like the wind, so colours and palette use the same (map-factor scaled) speed |
| 10: Earth radius 6000 km in `STREAM.fs` | 6371.229 km |

Fix 9 matters by default: `gaussian.apply_norm_scale.on` is on, so on the
stretched `stream_t1198c22` grid the colours change (the lines do not).

![`stream_t1198c22`: reference, new, difference.](fig/fixes-t1198c22.png)

Fix 8 was checked with `tools/lambert_earth.pl`, which turns the AROME
grid-relative winds into Earth-relative ones (angle `−n (lon − LoV)`,
`n = sin Latin1`) and sets `uvRelativeToGrid = 0`. Rotated back by glgrib,
they give the reference lines (24,789 pixels differ, from the approximate
angle of the script and the sensitivity of the evenly-spaced lines);
grid-relative winds labelled Earth-relative give 309,922.

![AROME winds: grid-relative (reference); Earth-relative, rotated back by glgrib; grid-relative winds labelled Earth-relative.](fig/fixes-lambert.png)

## 11.3 Performance (proposal 4)

- `stream_seen_t` is a flat array of marks (one per triangle, allocated
  once), cleared in O(1) by a generation counter, instead of a `std::set` per
  line.
- One vertex buffer and one draw call instead of 16.

Line computation, best of 3 (seconds):

| Test | Before | After |
|---|---:|---:|
| `stream_t1198c22` | 0.3910 | 0.3767 |
| `stream_glob025` | 0.2459 | 0.2169 |
| `stream_eurat01` | 0.1078 | 0.0983 |
| `stream_lambert` | 0.3770 | 0.3546 |
| `latlonstream` | 0.0248 | 0.0239 |

The gain is small (3 to 12 %): with evenly-spaced lines, the lines are short
and the set was cheap. The remaining time is the sample hash and the walk.

## 11.4 Differences from the reference images

Pixels differing from the references of section 10 (run-to-run noise: 0 to
24 pixels): `stream_t1198c22` 68,377 (colours, fix 9), `stream_glob025` 7,
`stream_eurat01` 60, `stream_lambert` 134 (draw order in a single buffer),
`latlonstream` 0, `streammotion` about 205,000 per frame (Earth radius, fix 10:
the wave pattern is scaled by 6371/6000).
