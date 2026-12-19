---
title: "glgrib projections: latitude on the GPU, and stretching poles on the Greenwich meridian"
date: 2026-12-16
---

This report fixes the two problems left open by `FIXES3.pdf`: latitudes computed with `asin` on the GPU,
and stretched grids whose stretching pole is on the Greenwich meridian. "Before" is the head of branch
`projection-fixes` before this change (`884bf8e3`), built in a separate tree.

# Summary

- **Latitude.** `latOfPos` (`formulas.h`) now computes the latitude of a point p as
  `atan (p.z, sqrt (p.x² + p.y²))` instead of `asin (p.z)`. The view stretching (`view.zoom`) is now
  computed with `tan` instead of `sin`/`asin`, through a new shared function `schmidtLat`. The fragment
  shaders of the landscape, the grid and the frame, the picking (`View.cc`), and the inverse stretching of
  the Gaussian grids now use these functions too. No `asin` of a latitude is left, except in the first
  guess of the row of a Gaussian grid point (`guess_jlat.h`), which is refined afterwards.
- **Stretching pole on Greenwich.** A Gaussian grid is now rotated when GRIB says so (grid type
  `reduced_stretched_rotated_gg`), unless its pole is the North Pole. Before, it was rotated only when the
  longitude of its pole was other than 0, so a grid stretched around 46.5°N 0°E was drawn unrotated, with
  its field in the wrong place. A new test, `gauss_greenwich`, draws such a grid.
- **Test suite.** 137 tests, all run (and the new one). 48 give the same image. The others change
  slightly: the Earth texture is now looked up about 1 km more accurately, and lines move by less than a
  pixel. Nothing moves visibly.

# Latitude on the GPU

## The problem

In float, `asin (z)` loses precision near the poles, where a small change of z gives a large change of
latitude. On top of that, the `asin` of the GPU driver used here (Mesa, Intel) is coarse: about 1e-4
rad, so 1 km on average and up to 52 km near the poles. This latitude places every point on `LATLON` and
`MERCATOR` maps, and the C++ side (picking, the position under the cursor) computes it exactly, so the
two sides disagreed. The view stretching (`view.zoom`) took `asin` twice.

## The fix

For a point p of the sphere, `atan (p.z, sqrt (p.x² + p.y²))` is the same latitude, accurate everywhere,
and it stays right when p is not of norm 1. This matters in the fragment shaders, where p is interpolated
between vertices and is slightly shorter than 1. Before, `asin (p.z)` returned a latitude slightly too
close to the equator there.

The view stretching uses the form of `FIXES3.pdf`: `tan (π/4 − φ/2)` is divided by the stretching factor.
It is now one function, `schmidtLat (lat, c)` in `formulas.h`, used by the view (shader `schmidt.h` and
C++ `View.cc`, the inverse with 1/c) and by the Gaussian grids (`gaussianGridLat`, `latlon2coordxy`,
`conformal2xyz`). The uniforms `schmidt_omc2` and `schmidt_opc2` are replaced by `schmidt_stretch`.

## Measures

`gridcheck` now also measures these functions on the GPU. For the position p of every point of six grids,
the shader computes the latitude with `asin (p.z)` and with `latOfPos (p)`. It also applies the view
stretching of the test `zoomschmidt1` (factor 0.2) to p, with the old and the new formula. All are
compared with the same computation in double precision.

| Grid | Latitude, `asin`: max (mean) | Latitude, `latOfPos`: max (mean) | View stretching, old: max (mean) | View stretching, new: max (mean) |
|---|---|---|---|---|
| lat/lon 0.5° | 26 km (1.3 km) | 21 m (6 m) | 132 km (2.9 km) | 108 m (16 m) |
| lat/lon 0.01° | 2.5 km (1.3 km) | 21 m (6 m) | 7.6 km (2.6 km) | 122 m (18 m) |
| Gaussian T1798 | 52 km (877 m) | 19 m (6 m) | 264 km (2.1 km) | 128 m (16 m) |
| Gaussian T1198 c2.2 | 52 km (937 m) | 21 m (6 m) | 262 km (2.4 km) | 131 m (16 m) |
| Lambert AROME 2.5 km | 1.3 km (655 m) | 21 m (7 m) | 3.1 km (1.2 km) | 129 m (20 m) |
| Lambert AROME 1.3 km | 1.3 km (654 m) | 21 m (7 m) | 3.1 km (1.2 km) | 129 m (20 m) |

The largest errors of `asin` are near the poles. For the view stretching, the pole is the centre of the
view, so that is where the worst errors were. The gaps between the shader and the C++ grid coordinates
do not change (table of `FIXES3.pdf`).

# Stretching pole on the Greenwich meridian

## The problem

The test that decided whether a Gaussian grid is rotated was

```cpp
(lat != 90 && lon != 0) || (lat != 0 && lon != 0)
```

which is the same as `lon != 0`: the latitude of the pole played no part. The test had a purpose: the
stretched grids that are not rotated (grid type `reduced_stretched_gg`, such as the T1798 test files)
read their pole as 0°N 0°E, a value that ecCodes gives without its meaning anything. Testing the
longitude kept these grids unrotated, but it also kept unrotated any grid whose pole is on the Greenwich
meridian.

## The fix

The grid type that GRIB gives decides: a grid is rotated when its type contains `rotated`, unless its
pole is the North Pole (where there is nothing to rotate; three test files have a pole at 90°N 0°E). The
rotation itself works for any longitude.

## Check

The T1198 c2.2 grid was copied with its pole moved from 2.58°E to 0°E, and to ±0.001°E (`grib_set`):

- **Continuity:** the points of the grid with the pole at 0°E are 84 m (mean) and 114 m (max) from those
  with the pole at ±0.001°E. That is the size of 0.001° of longitude (111 m at the equator).
- **Shader and C++:** `gridcheck` gives the same gaps on the three grids as on the original (16 m mean).
- **Pictures:** the same field on the smaller T149 c2.2 grid of the test data, pole moved to 0°E. Before,
  the grid was drawn as if its pole were the North Pole: the cold air of Greenland lands on Scandinavia.
  After, the picture matches the one with the pole at 0.001°E (which was right before too), up to the
  111 m shift.

![Grid T149 c2.2 with its stretching pole at 46.5°N 0°E, drawn as wireframe](fig/grids_greenwich.png)

This grid is added to the test data (`testdata/wind+temp/t0149c2.2_greenwich`, 123 kB), with a test,
`gauss_greenwich`, and its reference image.

# Test suite

All the tests of `scripts/runtest.pl` were run with the build before this change and with the build
after, one at a time, and compared image by image. All run. 48 give the same image. Six vary from one run
to the next with the same build (`mpihalo`, `streammotion`, `stream_eurat01`, `stream_glob025`,
`palette_values`, `palette_values_grad`). The others differ as follows:

| Tests | Number | Largest difference | Why |
|---|---|---|---|
| With the Earth texture (`landscape`) | 52 | `cities`: 47 % of pixels, but by 18 levels at most; `tickslabels`: 2 % by more than 8 levels | The texture is looked up with `latOfPos`: about 1 km closer to the right place, a fraction of a texel. Colors change slightly where the texture has detail (Sahara, southern Africa, coasts) |
| `LATLON` and `MERCATOR` maps | 12 | `latlonstream`: 14 % | Every point moves by up to 1 km: lines move by less than a pixel, and their edges change |
| View stretching (`zoomschmidt1`) | 1 | 26 %, of which 2.2 % by more than 8 levels | Up to 260 km before near the centre of the view: the coastlines move by about a pixel |
| Grid lines and frame | 15 | 212 px | The dashes of the grid lines are placed with the latitude |
| Others | 2 | `optionsfile` (same scene as `background`), `tharmonic4` 144 px | |

The new pictures are not shifted by a whole pixel: `latlonstream` and `windaustralia3` have the fewest
differences with no shift; shifted by one pixel up or down, they differ two to three times more.

![Crops where the differences are densest: before, after, and the pixels changed by more than 8 levels
in red, less in orange](fig/grids_asin.png)

The 48 identical tests are those with no texture, no plane projection and no grid: globes of fields,
contours, isofill, wireframes, vertical sections, coastlines.

The reference images of `share/doc/glgrib/samples` predate pull requests #19 to #26 (see `FIXES3.pdf`):
the build before this change matched 8 of them, the build after matches 4, plus the new `gauss_greenwich`.
