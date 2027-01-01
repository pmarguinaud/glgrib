---
title: "glgrib vector fields: fixes of V1 to V11"
subtitle: "branch vector-fixes, against master (ed37a516)"
date: 2026-12-12
---

# Summary

The study of `FieldVector` (VECTOR.pdf) found 11 problems. This branch fixes all of them. Each section shows images made with the build
before the fix and with the fix; the commands are in `tools/run.sh` (one section per fix).

| # | Problem | Fix |
|---|---------|-----|
| V1, V2 | arrows not evenly spaced on lat/lon and reduced Gaussian grids | real grid steps, real number of points per row |
| V3 | arrows 2.2 times too dense near the pole of a stretched grid | arrows chosen by real distance |
| V4 | arrows shrink to dots when zooming in; no scale for the speed | length from the real distance between arrows; `vector.arrow.ref`; reference arrow `--arrowkey.on` |
| V5 | heads too small to be read | `head_size` 0.2, `head_min` 4 pixels |
| V6 | LATLON stretches arrows east-west by 1/cos(lat) | arrows built in the map |
| V7 | barbs: 6 levels hard-coded, partial barbs, diamond for calm, shafts touching | any speed, half barbs, circle, shorter shaft; `barb.step`, `barb.pennant.step`, `barb.shaft` |
| V10 | every grid point drawn, 99.7 % of them as nothing | only the arrows chosen are drawn; `sample` returns their indices |
| V8 | v missing where u is valid: glgrib aborts | a point is missing when u or v is missing |
| V9 | norm hidden by the landscape or by a masked scalar field | drawn at the scale of the field; every uniform set |
| V11 | dead code | removed |

# V8: missing values

`Loader::uv2nd`, used by vector and stream fields, threw `"Inconsistent domain definition for
U/V"` where u was valid and v missing. The exception was thrown inside an OpenMP loop: it
cannot leave the parallel region and the program aborts (`terminate called...`, signal 6). It
also compared v with the missing value of u.

Now a point is missing when either component is missing, each compared with its own missing
value. The direction of missing points is set again after `applyUVangle`, which turns every
value. With v missing in a box, the image is pixel for pixel the image with u and v missing.

![Left: master. Right: this branch. Top: v missing in a box of the global 1.5° grid. Bottom: v missing in a box of EURAT01.](fig/fix_missing.png)

The 1.5° v field with a box missing is added to the test data
(`glob15/lfpw_0_2_3_pl_850_v_box.grib2`, 35 KB), with the test `vector_missing_v`.

# V9: norm and landscape

The norm was drawn at 0.99 times the scale of the field, so that arrows and streamlines at the
same scale were drawn over it. But the landscape is at scale 1, and the tests put the fields at
1.01: the norm, at 0.9999, was under the landscape, while a scalar field at 1.01 is over it.

The norm is now drawn at the scale of the field, like a scalar field, and its depth is pushed
back with `glPolygonOffset (1, 64)`: lines at the same scale (arrows, streamlines) still pass
the depth test over it, and the landscape at scale 1 is behind it.

*January 2027:* with the default scale of the fields (1.001 since then), the norm was hidden by the
landscape again: between the scales 1 and 1.001, the depths differ by about 67 units at the default
distance, and the norm is pushed back by 64 units and the slope. The landscape and the filled land are now
pushed back as much (`surfaceOffsetFactor`, `surfaceOffsetUnits` in `OpenGL.h`), so that the order of the
surfaces is that of their scales. Another scalar field just under the norm may still hide it: give
them scales which differ by more than 0.001.

![Global 0.25° wind, field scale 1.01, with the landscape. Left: master. Right: this branch.](fig/fix_land.png)

# V9: uniforms shared with scalar fields

The norm is drawn with the `SCALAR` program of the scalar fields, which `scalar_t::render` did
not set entirely: `useVertexMask`, `smoothed`, `lreverse`, `dinteger`, `RGBAM` and `frame` kept
the value of the last scalar field drawn. After a scalar field with `scalar.mask.on`, the norm
of the vector field (which has no mask) was masked out. They are all set now.

![Frame 5 of a scalar field with `mask.on` followed by the norm of a vector field. Top: master and this branch. Bottom: the norm alone, unchanged.](fig/fix_shared.png)

The test `vector_norm_mask` renders this case over 6 frames.

# V11: dead code

- `d.vscale = ... / (meta_n.valmax || 1.0f)`: `||` gives a boolean, so the division was by 1.
  The shader divides by the maximum of the norm itself. The division is removed.
- `vector_vs.alpha` was always 1, and its test in `VECTOR.fs` never discarded. Removed.

# V1, V2, V3: choice of the arrows

`Geometry*::sample` keeps one row out of `lat_stride`, and in these rows one point out of
`lon_stride`. The arrows should be as far apart along the rows as between them:
`lon_stride = lat_stride × (distance between rows) / (distance between points of the row)`.

| Geometry | master | fixed |
|----------|--------|-------|
| lat/lon | `2 × Dlat / (Dlon cos lat)`; `Dlon` < 0 when the grid crosses 0°; factor 2 right for global grids only | real steps `Dlat/(Nj−1)`, `Dlon/(Ni−1)`, `Dlon` in (0°, 360°] |
| Gaussian | `lat_stride / cos lat`, assumes `2 Nj` points per row | `lat_stride × pl / (2 Nj cos lat)` |
| Lambert | from the latitudes and longitudes of two corners | `lat_stride × Dy / Dx` (conformal projection) |
| all | `lon_stride` truncated | `lon_stride` rounded |

`tools/sampling.py` and `tools/measure.py` replay the choice of master and of the fix, and
measure the real distance between neighbouring arrows.

## Better: lat/lon and reduced Gaussian grids

![Ratio of the east-west to the north-south distance between arrows, density of a `fov 10` view.](fig/sampling_fix.png)

EURAT01 had arrows 3 times closer east-west than north-south (ratio 0.35); the reduced Gaussian
grids had arrows too far apart east-west away from the equator (2.7 times at 70°, 20 times near
the poles). All grids now have a ratio between 0.93 and 1.08; the remaining steps come from
integer strides.

![Arrows of fixed length seen from 60° N, fov 12: master (left) and fixed (right).](fig/fix_sampling.png)

![EURAT01 and two tests: master (left) and fixed (right).](fig/v12_latlon.png)

## Better: Lambert grids

On the AROME grids the old formula is almost right (ratio 1.01 to 1.015) and the images do not
change. But the truncation of a ratio just below 1 gives `lon_stride = lat_stride − 1`: on the
small domain `aro_small` (ratio 0.99) and on the 8 km southern-hemisphere grid `aro_lambert`
(0.99), the arrows are up to twice as close east-west when the strides are small.

![Ratio of the east-west to the north-south distance on the Lambert grids of the tests.](fig/measure_lambert.png)

![Master (left) and fixed (right). `aro_lambert` has no wind: its temperature is given as u and v, so that all arrows point north-east.](fig/v12_lambert.png)

## With V1/V2 only, worse: near the pole of stretching

The stretched grid T1798c2.2 (pole of stretching over France) is sampled in its computational
coordinates, where the points are evenly spaced (V3, not fixed). Near the pole of stretching
the grid is 2.2 times finer, and the arrows 2.2 times closer, than requested; near the
antipode, 2.2 times further apart.

On master, the extra `1/cos` used the computational latitude: near the pole of stretching it
thinned the arrows out east-west, and hid part of V3. Near France, master had arrows 91 km apart
north-south and 250 to 510 km apart east-west; they are now 91 km apart both ways. The pattern
is regular but more crowded than on master (requested: 211 km). Away from the pole the fix
is better: at 15,000 km, 400 km both ways, against 390 km and 950 km.

![Distance between arrows on T1798c2.2 against the distance from the pole of stretching (`tools/measure.py`).](fig/measure_stretched.png)

![T1798c2.2 in red over the 0.25° lat/lon grid in black: master (left), fixed (right).](fig/v12_stretched.png)

## V3: arrows chosen by real distance on stretched grids

`GeometryGaussian::sample` now works with real distances. The stretching is conformal, so the
ratio of the real distance to the distance in the computational grid is the same along and
across the rows; it depends on the computational latitude only:
`sqrt (opc2^2 − omc2^2) / (opc2 + sin (lat) omc2)` (`1/c` at the pole of stretching, `c` at the
antipode).

- Rows: the real distances between rows are added, and a row is kept when the sum reaches
  the requested distance (`lat_stride × pi / Nj`).
- In a kept row: `lon_stride = requested distance / real distance between the points of the row`,
  with that distance `2pi / pl × cos (lat) × ratio`.

Without stretching the ratio is 1 and the rows kept are one out of `lat_stride`, as before.
The latitudes of the rows are now the Gaussian latitudes (`latgauss`) instead of an
approximation: on T499 and T1798 a few arrows move (fewer than 2,000 pixels of the sampling
images), the lat/lon and Lambert grids are unchanged.

On T1798c2.2 the arrows are now 193 to 205 km apart everywhere, both ways (requested
distance 200 km, a whole number of rows); master had 91 to 6,151 km.

![Distance between arrows on T1798c2.2 against the distance from the pole of stretching: master, V1/V2, V3.](fig/measure_stretched.png)

![T1798c2.2 (red) over the 0.25° lat/lon grid (black), fixed number of arrows per screen area requested for both: master, V1/V2 and V3. With V3 both grids give the same density.](fig/v3_stretched.png)

The tests on stretched grids (`vector_t1798`, `wind_t1798`, `stream_t1198c22`, `wind_arp`)
change; the other tests give the images of the V1/V2 fix. `wind_arp` is a T31c2.4 grid: far from
the pole of stretching it has fewer points than arrows requested.

![Tests on stretched grids: master, V1/V2 and V3.](fig/v3_tests.png)

# V5: arrow heads

The head of an arrow was 10 % of its length, and arrows are 1-pixel lines: a 5-pixel arrow had
a head of half a pixel, and most arrows read as dashes. The head is now 20 % of the length
(`vector.arrow.head_size`, default 0.1 → 0.2) and at least `vector.arrow.head_min` pixels (new
option, default 4), but never more than half the arrow. The minimum is converted from pixels to a
distance on the sphere with `View::pixelToDistAtNadir`, which also works in plane projections.

![0.25° wind at 900 hPa over France, `fov 10`, actual size: old defaults (left), new defaults (right).](fig/v5_heads_1x.png)

![Same, enlarged 3 times: combinations of `head_size` and `head_min`.](fig/v5_heads.png)

In weak wind the arrows are 2 or 3 pixels long, and are almost all head: a minimum length
would belong to V4 (length of the arrows). With long arrows (`arrow.fixed.on`, large
`vector.scale`) the heads are now larger: `--field[N].vector.arrow.head_size 0.1
--field[N].vector.arrow.head_min 0` gives the old arrows.

# V4: arrow length

The length of an arrow of the maximum speed was `vector.scale × pi / npts`, the requested
distance between arrows. But `sample` keeps one row out of a whole number of rows: the real
distance is smaller than requested by up to a factor 2, and past the resolution of the grid
(one row out of one) the arrows are as far apart as the grid points, however small the requested
distance. Arrows and barbs then shrank to dots when zooming in.

- `Geometry::sample` now returns the real distance between the arrows it keeps
  (`lat_stride × dlat` on lat/lon grids, the real distance on Gaussian grids, `lat_stride × Dy`
  on Lambert grids), and the length of the arrows is that distance times `vector.scale`.
- New option `vector.arrow.ref`: a speed drawn as long as the distance between arrows; the same
  speed then has the same length on two fields or two dates. Default 0: the maximum of the
  field, as before.

![0.5° wind at 200 hPa over Australia, arrows and barbs at `fov 2` and `fov 0.6` (past the resolution of the grid): before (left) and after (right).](fig/v4_zoom_grid.png)

![0.25° wind at 900 hPa, zoom from `fov 10` to `fov 0.3`: before and after.](fig/v4_zoom_g25.png)

![Surface and 900 hPa winds on the 0.25° grid, each with its own maximum (before, after), and with `arrow.ref 20` (right): the same speed has the same length.](fig/v4_ref.png)

Barbs now have the length of the distance between them; their shafts would touch the next barb
along the wind, which V7 fixes.

## Reference arrow

`--arrowkey.on` draws, in the bottom right corner, an arrow of the reference speed of the first
vector field drawn with arrows of variable length (`vector.arrow.ref`, or the maximum of the
field), with its value. It is redrawn when zooming, since the length of the arrows changes with
the distance between them. Options: `arrowkey.units` (written after the value), `arrowkey.color`,
`arrowkey.background` (a box behind the arrow and its label, white by default; alpha 0 for none),
`arrowkey.font`, `arrowkey.position.x`, `arrowkey.position.y` (right end of the arrow). The key
is not drawn for fixed-length arrows and barbs, whose length says nothing about the speed.

![Reference arrow (`--arrowkey.on`): globe at `fov 10` and `fov 2`, LATLON, field maximum (26.1), 200 hPa jet with `arrow.ref 50` and `arrowkey.units m/s`; below, the corners enlarged.](fig/v4_key.png)

# V6: LATLON

The arrow was built on the sphere and then projected. MERCATOR and the polar projections are
conformal, and a factor corrected the length; LATLON stretches east-west by 1/cos(lat): at 70°N
an eastward arrow was 2.9 times longer than a northward one of the same speed.

On plane projections, the arrow is now built in the map: the shader maps the grid point and two
points a little away from it along the wind and across it; the arrow points along the image of
the wind (the direction of a streamline drawn in the map), with a length that depends only on
the speed (its length on the globe at the centre of the view), and its head and barbs are drawn
in the map, undistorted. The clip distances of the map edges are computed at each vertex, so
arrows are cut cleanly at the edges and at the date line.

On MERCATOR and polar projections, which are conformal, the images hardly change.

![0.25° wind at 900 hPa: LATLON at 60°N, LATLON at 70°N with arrows of fixed length (before, eastward arrows were 3 times longer), MERCATOR and POLAR_NORTH (almost the same).](fig/v6_latlon.png)

![The whole globe on LATLON: before, the arrows of high latitudes are stretched east-west; after, all have the same scale; arrows are cut at the edges.](fig/v6_world.png)

![Tests on LATLON: `windaustralia3` (37°S, arrows of fixed length 1.25 times shorter east-west) and `windaustralia2`.](fig/v6_tests.png)

# V7: barbs

The barb was built by the shader from `barb.levels` (one barb per level) and
`barb.pennant.levels`, but the list of vertices was hard-coded for 5 barbs and 2 pennants: other
levels lost pennants or barbs, or drew stray ticks. A barb grew continuously between two levels,
the calm "circle" was a diamond, and the shaft was as long as the distance between barbs, so
that shafts touched.

The barb is now drawn from two speeds:

- `barb.step` (default 5): the speed of a full barb; the speed is rounded to the nearest half
  barb, which is drawn half as long (the WMO convention: 10 and 5 knots, or here 5 and 2.5 m/s);
  a half barb alone is set back from the end of the shaft;
- `barb.pennant.step` (default 25): the speed of a pennant.

Any number of pennants is drawn (as many as the maximum of the field needs); the number of
vertices of an instance is computed from it, segment by segment (`glDrawArraysInstanced`), and
the shader no longer refers to hard-coded vertex numbers. From the end of the shaft: pennants,
full barbs, the half barb. When they do not fit, the shaft is lengthened.

- `barb.shaft` (default 0.75): the length of the shaft, as a fraction of the distance between
  barbs, so that a barb never reaches the next one; `barb.length` (0.35) and `barb.dleng`
  (0.13) are now fractions of the shaft;
- calm (`barb.circle.level`): a circle of 16 segments;
- `barb.levels` and `barb.pennant.levels` are removed (no test used them).

![Barbs on the 0.25° grid at 900 hPa (55°N, and weak winds at 30°N) and on the 200 hPa jet over Australia, before and after: shafts no longer touch.](fig/v7_barbs.png)

![Enlarged: on the jet, before, one pennant (25 m/s) then barbs growing continuously; after, one pennant, full barbs and a half barb (here 42.5 m/s); weak winds: diamonds become circles, a lone half barb is set back from the end.](fig/v7_detail.png)

![Other steps: before, `barb.levels 0 10 20 30` lost the pennant of the jet; after, any steps, here 10 and 30 (one pennant, then barbs of 10).](fig/v7_steps.png)

![The two tests with barbs: `windaustralia4` (globe) and `windgeop` (POLAR_NORTH).](fig/v7_tests.png)

# V10: cost

Every grid point was an instance of the arrow: `sample` set the direction of the points not
chosen to 0 (missing), and the shader collapsed them to the origin. On T1798 (4.3 million
points), 12,765 arrows are chosen at `fov 10`: 99.7 % of the instances drew nothing, but each
ran the vertex shader 5 to 32 times (22 vertices per barb on master, 32 since V7). On each zoom
step, `reSample` repacked the whole direction field to undo the previous choice, and `sample`
went over every point.

Now only the arrows chosen are drawn:

- `Geometry::sample` returns the indices of the points it keeps, visiting only them (rows
  `lat_stride` apart, points `lon_stride` apart in a row) instead of marking all the others;
  the direction field is no longer modified.
- `FieldVector` keeps the packed norm and direction (and the height, if it is another field) on
  the CPU, 1 byte per point each, read back once after packing; the direction buffer of the
  whole grid is no longer kept on the GPU.
- `FieldVector::compact` copies, for the arrows kept where the wind is defined, their index, norm,
  direction and height to small buffers, which are the instance attributes of the arrows. The
  shader computes the position from the index (`getVertexLonLat (vertexIndex)` instead of
  `gl_InstanceID`); when the geometry stores its coordinates (stretched grids, or
  `geometry.gencoords.off`), they are computed for the arrows by `index2latlon` (mapping the
  33 MB of stored coordinates of T1798 cost 25 ms).
- The norm field is unchanged: it is drawn as a scalar field, on every point.

The images are the same: the 25 tests with a vector or stream field give their references pixel
for pixel (`streammotion` excepted, which is not deterministic), with computed and with stored
coordinates. On T1798, with coordinates computed by `index2latlon` instead of read from the GPU,
34 pixels in 19 places of a 500 x 500 image move by one pixel (rounding).

Time per frame (`tools/bench.sh`: offscreen, 100 x 100 pixels, the time of 61 frames less the
time of one frame, divided by 60; the best of 3 runs; 900 hPa wind on the 0.25° grid and
surface wind on T1798, `fov 10`):

| Case | Before | After | Arrows or barbs (above the empty scene) |
|------|-------:|------:|------:|
| empty scene | 5.0 ms | 5.1 ms | |
| T1798, arrows | 22.2 ms | 6.0 ms | 17.2 ms → 0.9 ms |
| T1798, arrows, `density 200` | 22.0 ms | 7.9 ms | 17.0 ms → 2.8 ms |
| T1798, barbs | 100.0 ms | 6.6 ms | 95.0 ms → 1.5 ms |
| T1798, norm only | 22.2 ms | 21.8 ms | (not concerned) |
| 0.25°, arrows | 14.9 ms | 5.9 ms | 9.9 ms → 0.8 ms |
| 0.25°, arrows, LATLON | 21.0 ms | 5.5 ms | 16.0 ms → 0.4 ms |
| 0.25°, barbs | 29.1 ms | 6.6 ms | 24.1 ms → 1.5 ms |

![Time per frame, before and after V10.](fig/v10_frame.png)

The cost of the arrows is now proportional to their number, not to the size of the grid: a
scene with arrows of T1798 renders at the speed of an empty scene, barbs included (63 times
cheaper). The norm costs as much as before, since it is drawn on every point.

Each zoom step chooses the arrows again (`reSample`). Measured inside glgrib:

| Grid, view | Arrows | Before (repack + sample) | After (sample + compact) |
|------------|-------:|-------:|-------:|
| T1798, `fov 10` | 12,765 | 26.6 ms | 0.65 ms |
| T1798, `fov 2` | 477,102 | 26.8 ms | 9.0 ms |
| 0.25°, `fov 10` | 13,564 | 5.0 ms | 0.40 ms |
| 0.25°, `fov 2` | 713,742 | 6.4 ms | 8.8 ms |

Zooming in on a large grid is smoother too; only at `fov 2` on the 0.25° grid, where the whole
globe is sampled densely (700,000 arrows, most of them out of the view), is the copy a little
slower than the old pass. Memory: the packed norm and direction stay on the CPU (2 bytes per
point, 8.6 MB for T1798) and the GPU no longer holds the direction of the whole grid (1 byte per
point).

With `no_value_pointer.on`, the values of the field are dropped after loading, and the arrows
were never chosen again when zooming; they now are, from the packed copies.

# Tests

With the new head defaults (V5) and lengths (V4), the 21 tests with arrows changed, and their
references were updated (`streammotion`, not deterministic, excepted).

With V6 and V7, the 25 tests with a vector or stream field give the same images as with V1 to V5,
except 6: the 4 tests on plane projections (`windaustralia2` and `windaustralia3` on LATLON,
12.5 % and 27.5 % of pixels changed; `joachim` and `wind4` on POLAR_NORTH, 0.4 % and 0.02 %),
and the 2 tests with barbs (`windaustralia4`, `windgeop`). The reference arrow is off by default. With V10, the 25 tests give the same images.

The list below is about V8, V9 and V11.

The 23 tests with a vector or stream field were run with master and with this branch:

- 15 give the same images (`streammotion` is not deterministic: two runs of the same build
  differ).
- In 8 tests with `--landscape.on`, the norm was hidden by the landscape on master. With the
  fix it would cover the landscape and the arrows; `--field[N].vector.norm.off` is added to
  these tests (`stream_eurat01`, `stream_glob025`, `stream_lambert`, `vector_glob25`,
  `vector_t1798`, `wind_arp`, `wind_glob25`, `wind_t1798`), and they give the images of master.
- In 4 tests without a landscape (`arome13`, `height_vector`, `small_aro`, `vector`), the norm
  is now 1 % larger, the size of the globe: textured areas move by about a pixel. Their
  references are updated.
- Two tests are added: `vector_missing_v` (V8) and `vector_norm_mask` (V9).

The other fields do not use `uv2nd`, the `VECTOR` program or the norm of a vector field.
