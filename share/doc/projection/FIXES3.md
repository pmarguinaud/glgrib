---
title: "glgrib projections: one source for the grid formulas"
date: 2026-12-16
---

This report completes F7 of the projection study (`PROJECTION.pdf`): after the display formulas
(`FIXES2.pdf`), the formulas that place the points of the data grids (lat/lon, Gaussian, Lambert) are now
written once and shared by the shaders and the C++ code. A test program compares the two sides on every
point of six grids. "Before" is the head of branch `projection-fixes` before this change (`7d5fc1ea`), built
in a separate tree.

# Summary

- The grid formulas live in one file, `src/glGrib/shaders/include/grids.h`, included by the shaders and by
  the C++ code. About 20 copies are gone; the three GLSL grid files keep only their uniforms.
- A new program, `tools/gridcheck`, computes the position of every point of a grid both ways (C++, and the
  shader through a buffer) and gives the largest gap in metres.
- It found four defects of the stretched Gaussian grids, now fixed: with
  `--field[0].geometry.gencoords.on` (points placed by the GPU), the first and last rows of the rotated
  T1198 c2.2 grid collapsed onto one point and 7 points were NaN; the C++ code was 420 m off on the first
  row; the polynomial guess of the row of a point ran with 0 points (a wrong uniform name); and a stretched
  grid that is not rotated was drawn without its stretching.
- Test suite: 137 tests, all run. 41 give the same image as before; the others differ by isolated pixels and
  one-pixel edges (0.6 % of the pixels at most, outside the tests that vary from run to run), because the
  positions of the points move by a few metres. Nothing moves visibly.

# The shared file

`grids.h` is written like `formulas.h`: the subset of GLSL that is also C++ with glm, a macro `FORMULA`
(empty in GLSL, `inline` in C++), included by C++ through `src/glGrib/Formulas.h` (namespace
`glGrib::formulas`). The parameters of a grid are passed as a `struct`, which is written the same way in
both languages: the shaders build it from their uniforms, the C++ code from the geometry.

| Grid | Shared functions | Was in |
|---|---|---|
| lat/lon | `LatLonGrid`, `latlonGridLat`, `latlonGridLon`, `latlonGridLonLat` | `GeometryLatLon.cc` (4), `geometry/latlon.h` |
| Gaussian | `gaussianGridLon`, `gaussianGridLat` (Schmidt transform), `gaussianGridPos`, `gaussianGridRotate` (rotation of the pole) | `GeometryGaussian.cc` (4), `GeometryGaussian.h`, `geometry/gaussian.h` |
| Lambert | `LambertProj`, `LambertGrid`, `lambertGridXY` (index to position on the cone), `lambertLonLat`, `lambertGridLonLat` | `GeometryLambert.cc` (9), `GeometryLambert.h`, `geometry/lambert.h` |

The headers of `include/glGrib` are installed and cannot include `Formulas.h`, so:

- `GeometryLambert::proj_t::xy_to_latlon` and `GeometryGaussian::jlonlat2lonlat` are now defined in the
  `.cc` files; a new private method `GeometryLambert::gridXY (i, j)` replaces the nine copies of the
  position of a grid point.
- The C++ code builds the parameter structs on the fly (a few floats).

What stays in C++ only, because no shader needs it: the inverse Lambert projection (`latlonToXy`), and its
derivatives (`xy_to_latlon` on `xy_j_t`, used to turn the wind of a Lambert grid). They work in double
precision as before.

**Precision.** The C++ Lambert code used double precision; the shared function uses float, as the shader
always did. On the AROME 2.5 km and 1.3 km grids, the C++ positions move by 1.2 m at most (0.25 m on average),
a thousandth of a mesh. The lat/lon positions were computed in double and rounded; they now move by 2.9 m at
most on the EURAT01 grid (0.01°, 1.1 km). The positions of the unstretched Gaussian grid (T1798) do not
change at all.

# gridcheck

`share/doc/projection/tools/gridcheck.cc` (built and run by `gridcheck.sh`) links with the EGL library. For
each GRIB file it loads the geometry twice:

- with `geometry.gencoords.on` false: the C++ code fills the buffer of coordinates;
- with `geometry.gencoords.on` true: the new shader `GRIDCHECK.vs` calls `getVertexLonLat` for every point,
  as all the field shaders do, and writes the result to a buffer.

It also compares the buffer of the C++ code with `Geometry::index2latlon`, the other C++ path (used for
picking and for some fields). Option `--fit` uses the polynomial guess of the row of a Gaussian point;
`--dump` writes the coordinates, to compare two builds.

Results on an Intel GPU (Mesa), gap between the shader and the C++ code, in metres:

| Grid | Mesh | Before: max | Before: mean | After: max | After: mean |
|---|---|---|---|---|---|
| lat/lon 0.5° (`z500`) | 55 km | 0.76 | 0.35 | 0.76 | 0.22 |
| lat/lon 0.01° (`eurat01`) | 1.1 km | 2.9 | 0.45 | 2.9 | 0.17 |
| Gaussian T1798 | 11 km | 5.8 | 1.0 | 5.8 | 1.0 |
| Gaussian T1198 c2.2, rotated | 7 to 80 km | **101 000** | **1 262** (7 NaN) | 135 | 16 |
| Lambert AROME 2.5 km | 2.5 km | 22 | 14 | 22 | 14 |
| Lambert AROME 1.3 km | 1.3 km | 22 | 14 | 22 | 14 |

`index2latlon` now gives the same positions as the coordinate buffer on all six grids (it was 5 m off on
T1798 and 156 m on T1198 c2.2). The remaining gaps come from the arithmetic of the GPU (`sin`, `cos`, `pow`,
division), which is not correctly rounded: 1 or 2 units in the last place. They are well below a pixel.

# What was wrong on the stretched grid

The stretched Gaussian grids had four problems, three of them in arithmetic (shown on `t1198c2.2`,
stretching factor 2.2, pole at 46.5°N, 2.6°E):

1. **The Schmidt transform lost precision near the poles.** It was computed as
   `asin ((omc2 + s opc2) / (opc2 + s omc2))`, s being the sine of the latitude. Near a pole, s is within
   10^-7^ of 1, and in float a rounding of s moves the point by up to 420 m on the first row (where the
   ring around the stretching pole has a radius of 6 km). The same transform written with
   `tan (π/4 − φ/2)`, divided by the stretching factor, is exact to 3 m everywhere (both measured against
   double precision). `gaussianGridLat` uses this form. `schmidtSinLat` is kept for the view transform
   (`--view.zoom`), where the poles are not a problem.
2. **The latitude after the rotation used `asin (z)`.** It has the same problem near the geographic pole
   (1.1 km for the point of this grid closest to the North Pole), and the `asin` of the Mesa driver for
   Intel GPUs is a coarse approximation: 1 to 2.5 km over the whole grid. `gaussianGridRotate` computes the
   latitude as `atan (z, sqrt (x² + y²))`, which is accurate in both cases.
3. **The polynomial guess of the row ran with 0 points.** `setProgramParameters` set the uniform
   `geometry_gaussian_grid.numberOfPoints`, a name the shader does not have (it is
   `geometry_gaussian_numberOfPoints`, probably renamed by a search and replace). The guess then divided by 0,
   and the loops that correct it found the row from a wrong start: the rows were right, but found slowly.
   With this bug, `--fit` gave exactly the positions of the C++ code on the Gaussian grids, which a GPU
   should not do, and I have not found why; after the fix, both modes give the same positions (the table
   above).

![T1198 c2.2 as wireframe. Top: around the far side of the stretching pole (1.2°); bottom: around the stretching pole (0.06°). Before, the shader collapsed the last and the first rings onto one point; the C++ code made the first ring too wide](fig/grids_stretched.png)

4. **A stretched grid that is not rotated was drawn without its stretching.** The coordinates (C++ and
   shader) applied the Schmidt transform only when the grid was "rotated", and the test for that requires
   the longitude of the stretching pole to be other than 0; picking (`index2latlon`) always applied it. A
   grid stretched around a pole on the Greenwich meridian, or around the North Pole, was drawn
   unstretched. `gaussianGridLat` now takes the stretching factor alone, and leaves the latitude as it is
   when the factor is 1 (exactly, where `asin (sin (φ))` only gave φ to the rounding). No test file has
   such a grid.

Defects 2 and 3 show only with `--field[0].geometry.gencoords.on` (the default is to place the points on
the CPU); defects 1 and 4 also concerned the C++ coordinates.

# Not changed

Two things found on the way, left as they are:

- **`latOfPos` uses `asin`.** The display of `LATLON` and `MERCATOR` (`projection.h`) computes the latitude
  of every vertex with `asin`, so on Mesa/Intel the maps are drawn up to about 2 km off in latitude. All the
  layers move together, so the picture looks right, but the C++ code (picking, the position shown under the
  cursor) uses an exact `asin`. Writing `latOfPos` with `atan` would fix it, and would change the images of
  every plane projection slightly.
- **A pole on the Greenwich meridian is not rotated.** The same test (longitude of the stretching pole
  other than 0) decides whether the pole is rotated, so a grid whose pole is at 46°N 0°E would be drawn as
  if its pole were at the North Pole. It is now consistent everywhere (C++ and shaders), but still wrong;
  the test should be "pole other than the North Pole".

# Test suite

All the tests of `scripts/runtest.pl` (137 on this branch, of which 136 produce images) were run with the
build before this change and with the build after, one at a time, and compared image by image; each image
was also compared with its reference in `share/doc/glgrib/samples`.

**Before and after.** All tests run. 41 give the same image, pixel for pixel. Four vary from one run to the
next with the same build (`mpihalo`, `streammotion`, `stream_eurat01`, `stream_glob025`, `palette_values`,
`palette_values_grad`: their counts changed between two runs of the new build). The others differ by isolated pixels and one-pixel edges, as
the positions of the points move by a few metres:

| Grid | Tests that differ | Largest difference | Why |
|---|---|---|---|
| Gaussian T1198 c2.2 (stretched, rotated) | 27 | 3 090 px (0.5 %), `travelling`; `stream_t1198c22`: 14 135 (streamlines) | Schmidt transform with `tan`, latitude with `atan` (up to 420 m near the stretching pole, a few metres elsewhere) |
| lat/lon | 38, and `eurat01` (with T1198 c2.2) | 859 px (0.1 %), `wind_glob25`; `eurat01`: 1 180 | C++ positions computed in float instead of double (2.9 m at most) |
| Lambert | 10 | 3 791 px (0.6 %), `polynesie` | Same (1.2 m at most) |
| Gaussian T1798 (stretching factor 1) | 14 | 247 px, `contour3` | `jlonlat2xyz` (contours, isofill) took `asin (sin (φ))` and a longitude in double; it now takes φ itself and the shared longitude |
| satellite points (`ssmigeopoint*`, `oldarpege`) | 3 | 84 px | Read on the same grids |

The 41 identical tests are 20 on T1798 drawn as shading, arrows or points (whose positions do not change),
the 2 on octahedral grids, 3 on lat/lon and 1 on Lambert, and the tests without a field.

![Crops where the differences are densest: before, after, and the differing pixels in red](fig/grids_tests.png)

**References.** 4 tests have no reference image (`citylight`, `interpolation`, `mpitrans`,
`travelling`). Of the 132 others, the build before this change matches 17 references pixel for pixel, and
differs from 93 by more than 1 % of the pixels: the references predate the changes of pull requests #19 to
#26 and are not up to date on this branch. The build after matches 8. The 9 that the old build matched and
the new one does not are all lat/lon tests, off by 1 to 97 pixels (`contour5`, `contour9`, `precipeurope`,
`precipfixed`, `southamerica`, `sst`, `windaustralia2`, `windaustralia3`, `windlatlon`); for the other
tests, the distance to the reference changes by less than its own size, except `latlonstream` (14 px from
its reference before, 550 after: the streamlines of a lat/lon grid, shown above).
