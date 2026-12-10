---
title: "glgrib vector fields: fixes of V1 to V5, V8, V9 and V11"
subtitle: "branch vector-fixes, against master (ed37a516)"
date: 2026-12-10
---

# Summary

The study of `FieldVector` (VECTOR.pdf) found 11 problems. This branch fixes the three small
ones: V8 (an abort on missing values), V9 (the norm hidden by the landscape or by a masked
scalar field) and V11 (dead code). The images are made with both builds by
`tools/run.sh DIR missing shared fixes`, and assembled by `tools/fixes.py`.

| # | Problem | Fix | Evidence |
|---|---------|-----|----------|
| V8 | v missing where u is valid: glgrib aborts | a point is missing when u or v is missing, each compared with its own missing value; no exception | figure 1, test `vector_missing_v` |
| V9 | norm drawn at 0.99 times the scale of the field, under the landscape | drawn at the scale of the field, its depth pushed back by `glPolygonOffset` so that lines at the same scale stay in front | figure 2 |
| V9 | uniforms of `SCALAR` not reset: a masked scalar field hides the norm | every uniform of the shared program is set | figure 3, test `vector_norm_mask` |
| V11 | `(valmax || 1.0f)`, `vector_vs.alpha` | removed | the 23 vector and stream tests |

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

Barbs now have the length of the distance between them, and their shafts touch the next barb
along the wind (V7, not fixed). No reference arrow is drawn on the screen yet.

# Tests

With the new head defaults (V5) and lengths (V4), the 21 tests with arrows change, and their
references are updated (`streammotion`, not deterministic, excepted). The list below is about V8, V9 and V11.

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
