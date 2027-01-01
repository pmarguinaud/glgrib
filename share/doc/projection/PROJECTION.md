---
title: "glgrib projections: implementation, findings and proposals"
date: 2026-12-12
---

This report describes every projection that glgrib uses, how each is implemented, what works, what does
not, and what could be improved. It follows the coordinates report (`share/doc/coordinates`), which
redesigned the plane projections (branch `map2d`, merged into master as `ed37a516`). That report is not
repeated here; this one looks at the projections themselves.

All pictures come from `tools/run.sh` and all timings from `tools/bench.sh` (offscreen, 100×100 pixels,
(61 frames − 1 frame) / 60, best of 3 runs, Mesa Intel GL 4.6). The code examined is that of branch
`vector-fixes` (`febe17b9`); for the projection code it is identical to master.

# Summary

glgrib uses four kinds of projection:

| Kind | Where | Values |
|---|---|---|
| Display projection | `--view.projection` | `XYZ` (globe), `LATLON`, `MERCATOR`, `POLAR_NORTH`, `POLAR_SOUTH` |
| Transform of the frame, before the display projection | `--view.zoom`, `--view.trans`, `--view.meridian` | Schmidt stretching, any rotation, fixed central meridian |
| Projection of the data grid | GRIB grid template | regular lat/lon (0), Lambert (30, 33), Gaussian, also rotated and stretched (40–43) |
| Projection of the landscape image | `--landscape.projection` | `LONLAT`, `WEBMERCATOR` |

**Fixed since this study (branch `projection-fixes`):** F1 (`FIXES.pdf`); F2, F5, F6 and F7 (`FIXES2.pdf`); the grid formulas of F7, with a test comparing the C++ code and the shaders (`FIXES3.pdf`); latitudes computed with asin on the GPU, and stretching poles on the Greenwich meridian (`FIXES4.pdf`); F3 and F4 (`GeometryProjected`, branch `grib_grids`: rotated lat/lon, Mercator, polar stereographic, Lambert conformal and azimuthal grids).

The display projections work well since the map2d redesign: same scale for the same `fov` in every
projection, correct date line, picking, sizes in pixels. The main findings:

| # | Finding | Effect | Proposal |
|---|---|---|---|
| F1 | `LATLON` and `MERCATOR` always draw everything three times | +35 % frame time for a T1798 field over Europe, +60 % for high-resolution land | P1: one pass when the window spans less than 180° (prototype: same images, cost of `POLAR_NORTH`) |
| F2 | Line widths in `LATLON` depend on the direction | N–S lines twice as thick as E–W lines at 75°N | P5: build widths in the map plane, as for the arrows (V6) |
| F3 | A standard Lambert grid (template 30) is accepted and silently not drawn | Lambert files from other centres cannot be displayed | P3: read the standard Lambert keys |
| F4 | Mercator grids are refused, including `testdata/aro_mercator` (template 13) | AROME overseas files cannot be displayed | P4: a Mercator geometry; then polar stereographic and rotated lat/lon |
| F5 | An unknown projection name silently gives the globe | `--view.projection POLAR` shows a globe | P2: reject unknown names |
| F6 | Polar maps stop at 60° in the other hemisphere, a fixed constant | Zoomed out, the map is mostly the other hemisphere, 15 times enlarged | P7: make the limit an option |
| F7 | Each formula exists 2 to 6 times (C++ and GLSL) | Nothing checks that the copies agree | P8: one source, and a test |
| F8 | Rotations need a raw 3×3 matrix | Oblique stereographic and rotated lat/lon work, but are hard to ask for | P6: options giving the centre or the pole |
| F9 | Small defects in code and tests | No visible effect today | P9 |

# 1. Display projections

## 1.1 The chain of coordinates

Each point goes through the same steps, in `View.cc` on the CPU and in `shaders/include/projection.h` on
the GPU:

1. **Geographic:** a unit vector, x towards (0°E, 0°N), z towards the North Pole.
2. **Frame:** the Schmidt stretching (`--view.zoom`), then the rotation (`--view.trans`). Both are optional;
   the CPU versions are `View::toFrame` and `View::fromFrame`.
3. **Projection:**
   - `XYZ`: the frame point itself, seen by a 3D camera (perspective or orthographic).
   - Plane projections: map coordinates (X, Y) in Earth radii (`Projection::map`, GLSL `compMapPos`).
     The map lies in the plane x = 0 of the 3D world; x only orders the layers by depth.
4. **Screen:** for plane projections, a 2D affine transform: centre of the view, rotation `view.roll`,
   half-height `k(φc) · H0`. `H0` is the half-height the globe would show with the same `fov` and
   `distance`, so `fov` gives the same scale at the centre in every projection.

Picking (`getXYZFromScreenCoords`) runs the chain backwards: inverse affine transform, `Projection::unmap`,
`fromFrame`.

## 1.2 Formulas

λc is the central meridian. It follows `view.lon` in `LATLON` and `MERCATOR`; in polar projections it is
taken from the centre of the view at start-up, or fixed by `--view.meridian.lon`.

| Projection | X | Y | Scale factor k | Conformal |
|---|---|---|---|---|
| `LATLON` | λ − λc | φ | 1 along meridians, 1/cos φ along parallels | no |
| `MERCATOR` | λ − λc | ln tan(π/4 + φ/2), φ ≤ 89.9° | 1/cos φ | yes |
| `POLAR_NORTH` | 2 tan(c/2) sin(λ − λc) | −2 tan(c/2) cos(λ − λc) | 2/(1 + sin φ) | yes |
| `POLAR_SOUTH` | same, from the South Pole, X mirrored | | 2/(1 − sin φ) | yes |

c is the angular distance to the pole. The polar projections are stereographic with scale 1 at the pole;
the central meridian points down from the pole.

How much the scale changes across a map:

| Latitude | 85° | 75° | 60° | 45° | 30° | 0° | −30° | −60° |
|---|---|---|---|---|---|---|---|---|
| `MERCATOR`: k | 11.5 | 3.86 | 2.00 | 1.41 | 1.15 | 1.00 | 1.15 | 2.00 |
| `LATLON`: E–W stretch | 11.5 | 3.86 | 2.00 | 1.41 | 1.15 | 1.00 | 1.15 | 2.00 |
| `POLAR_NORTH`: k | 1.00 | 1.02 | 1.07 | 1.17 | 1.33 | 2.00 | 4.00 | 14.9 |

`MERCATOR` and `POLAR_*` keep shapes and only change the scale. `LATLON` stretches shapes east–west by
1/cos φ: a circle at 60°N is drawn twice as wide as high.

## 1.3 Clipping

Each vertex shader writes four `gl_ClipDistance` values (`compMapPos`):

- **Polar projections:** points closer than 30° to the opposite pole are dropped (`polarDmin` in `View.cc`),
  so `POLAR_NORTH` stops at 60°S.
- **`LATLON` and `MERCATOR`:** the map stops at 90° − `view.clip.dlat` (5° by default), and objects that cross
  the date line are drawn in three passes (`Scene::render`, `View::setMVP`):

| Pass | X computed in | Range drawn | Primitives dropped (closer than 81°) |
|---|---|---|---|
| 0 | [−π, π[ | [−π/2, π/2] | near the cut at X = ±π |
| 1 | [0, 2π[ | [π/2, π] | near X = 0 |
| 2 | [0, 2π[, shifted by −2π | [−π, −π/2] | near X = 0 |

A triangle that crosses X = ±π is dropped by pass 0 and drawn whole by pass 1 or 2, where it does not
cross the cut. The map ends exactly at ±180°.

## 1.4 Sizes

Lengths given in pixels (line widths, arrows, points, labels) are converted with
`pixelToDistAtNadir`, which gives radians at the centre of the view. In the shaders, `scalingFactor` is the
scale of the projection relative to the centre, and `proj_ndc` the number of screen units per Earth radius.
Labels are drawn in front of the map, and polar labels are turned towards the pole.

## 1.5 Gallery

The 1000 hPa temperature on the 0.25° grid, with coastlines and a 10° grid, centred on 10°E:

![Globe and polar projections (polar maps down to the equator, fov 46)](fig/gallery_globe.png)

![LATLON and MERCATOR, whole world](fig/gallery_cyl.png)

The same `fov` over Europe gives the same scale at the centre in every projection:

![Europe, fov 8, in each projection](fig/europe.png)

# 2. Transforms of the frame

Three options change the frame before the display projection. They work with every projection.

- **`--view.zoom`** applies the Schmidt transform around (`zoom.lat`, `zoom.lon`), as in the stretched
  ARPEGE grids: the region is enlarged and the rest shrunk. The formula is the same as for stretched
  Gaussian grids.
- **`--view.trans`** applies a rotation, given as 9 numbers (`View::calcCoordm` checks that the matrix is
  orthogonal). With `LATLON` it gives a rotated lat/lon map; with `POLAR_NORTH`, a stereographic projection
  centred anywhere (oblique stereographic).
- **`--view.meridian`** fixes the central meridian of every plane projection.

![view.trans: frame rotated so that France (46.5°N, 2°E) is at the centre (LATLON) or at the pole (POLAR_NORTH). The grid stays geographic.](fig/rotated.png)

![view.zoom: Schmidt transform around France, stretch 0.3](fig/schmidt.png)

The two rotation matrices above were computed by hand (`Ry(46.5°) · Rz(−2°)` and `Ry(−43.5°) · Rz(−2°)`).
This is the main obstacle to using rotated maps (F8).

# 3. Projections of the data grids

`Geometry::load` chooses the class from the GRIB grid template. Each class computes the longitude and
latitude of grid points both in C++ (picking, sampling, frames) and in GLSL (`shaders/include/geometry/`),
so that coordinates do not need to be stored on the GPU.

| Template | gridType | Class | Notes |
|---|---|---|---|
| 0 | `regular_ll` | `GeometryLatLon` | global or regional |
| 30 | `lambert` | `GeometryLambert` | **not drawn**, see F3 |
| 33 | `lambert_lam` | `GeometryLambert` | Météo-France LAM, with extension zone |
| 40–43 | `regular_gg`, `reduced_gg`, rotated, stretched | `GeometryGaussian` | Schmidt and rotation in the shader |
| no file | | `GeometryGaussian` | grid of the landscape (`landscape.grid.number_of_latitudes`) |
| any other | | | refused: "Unexpected gridDefinitionTemplateNumber" |

The Lambert code follows the Météo-France convention: a tangent cone at `LaD`, the grid centred on
(`LaD`, `LoV`), with `Nux` × `Nuy` points in the C+I zone. It does not read `Latin1`, `Latin2` or the first
grid point. The Earth is a sphere of radius 6,371,229 m.

The AROME domain shown in each display projection (frame of the grid drawn with
`--field[0].geometry.frame.on`):

![AROME 2.5 km (Lambert, tangent at 46.7°N) in each projection](fig/arome.png)

An oblique stereographic projection centred on the domain (last picture, `view.trans`) is very close to the
native Lambert projection: the domain is almost a rectangle.

# 4. Projections of the landscape image

The landscape image is looked up per fragment from the 3D position of the fragment
(`LANDSCAPE.fs`), either as a lon/lat image (`LONLAT`) or as a Web Mercator image (`WEBMERCATOR`), so it
works the same in every display projection. Nothing to report.

# 5. Findings

## F1: LATLON and MERCATOR always draw everything three times

`View::getNumberOfPasses` returns 3 for cylindrical projections, whatever the view. Pass 0 alone draws
X in [−π/2, π/2], and the centre of the view is always at X = 0 (the central meridian follows the
centre). So a window less than 180° wide needs only pass 0; passes 1 and 2 run every vertex shader again
and every primitive is clipped away.

| Scene (fov 10 over Europe, 100×100) | `XYZ` | `POLAR_NORTH` | `LATLON` | `MERCATOR` |
|---|---|---|---|---|
| T1798 field (4.3 million points) | 19.9 ms | 19.8 ms | 26.8 ms | 26.7 ms |
| High-resolution land (GSHHS `h`) | 11.3 ms | 13.8 ms | 22.1 ms | 23.3 ms |
| Empty scene (landscape only) | 5.5 ms | | 8.7 ms | |

The world views cost the same in all plane projections (T1798: 20.3 ms in `POLAR_NORTH`, 27.2 ms in
`LATLON`), because there all three passes are useful.

I measured P1 with a prototype (`getNumberOfPasses` returns 1 when the half-diagonal of the window, in map
units, plus the offset of the centre, is less than π/2); it was then removed:

![Frame time with three passes and with the prototype](fig/passes.png)

`LATLON` and `MERCATOR` then cost what `POLAR_NORTH` costs. The 13 `LATLON` and `MERCATOR` pictures of this
report are identical pixel for pixel with and without the prototype.

## F2: line widths in LATLON depend on the direction

Lines with a width (contours, the frame of a domain, streamlines) are widened on the sphere, by
`width / scalingFactor` along the normal to the line, and then projected. In `LATLON`, `scalingFactor` is 1,
but the east–west scale is 1/cos φ, so a north–south line is widened 1/cos φ times more than an east–west
line. The other plane projections are conformal and are not affected.

![Contours of Z500 with width 6 at 75°N](fig/widths.png)

Measured on the pictures above (10th percentile of the stroke widths): in `LATLON`, 11 pixels across
north–south strokes and 6 pixels across east–west strokes; in `POLAR_NORTH`, 6 and 6; in `XYZ`, 5 and 5.
The arrows had the same problem in `LATLON`; it was fixed in V6 of the vector report by building them in
the map plane (`posInMap` in `VECTOR.vs`).

## F3: a standard Lambert grid is not drawn

Template 30 is the standard GRIB 2 Lambert grid, used by most centres. `GeometryLambert` handles it like
template 33, but template 30 has no `Nux` and `Nuy` keys: `codes_get_long` fails, nothing is reported, and
both stay uninitialised. To test this, I converted the AROME 2.5 km file to template 30 with
`grib_set -s gridDefinitionTemplateNumber=30`; ecCodes keeps all the other values, so the new file describes
the same grid (first point 37.34°N, 351.67°E, tangent at 46.7°N):

![The same grid as template 33 and as template 30](fig/lambert30.png)

Nothing is drawn and nothing is printed. Even with `Nux` and `Nuy` set, a standard Lambert grid would be
misplaced: its position is given by the first grid point, not by the centre, and `Latin1` ≠ `Latin2`
(secant cone, common outside Météo-France) is not supported.

## F4: Mercator and other grids are refused

The test data has an AROME Mercator file (`testdata/aro_mercator/SURFTEMPERATURE.grb`, `mercator_lam`,
template 13), used by no test. glgrib refuses it:

    Cannot load field : Unexpected gridDefinitionTemplateNumber 13

The same happens for regular Mercator (10), polar stereographic (20) and rotated lat/lon (1) grids. The
display side already has the Mercator formula six times (F7), so a Mercator geometry is mostly a copy of
`GeometryLambert` with simpler formulas.

## F5: an unknown projection name gives the globe

`Projection::typeFromString` returns `XYZ` for any name it does not know, and the option itself is a free
string. `--view.projection POLAR` (instead of `POLAR_NORTH`) silently shows the globe:

![--view.projection POLAR](fig/typo.png){width=30%}

The same is true for `--view.transformation` (anything but `ORTHOGRAPHIC` is `PERSPECTIVE`). An unknown
`--landscape.projection` is ignored: the image is drawn without its projection settings.

## F6: polar maps stop at 60° in the other hemisphere

The limit is a constant (`polarDmin` in `View.cc`). Zoomed out to it, a north polar map is dominated by the
southern hemisphere, enlarged up to 15 times; the whole northern hemisphere fits in the central sixth of the
disk:

![POLAR_NORTH down to the equator and down to its limit](fig/polar_limit.png)

The limit is right for zoomed views (it removes the far side, where the projection explodes), but a user
wanting the northern hemisphere only, or a little more than 60°, cannot choose it. `view.clip.dlat` does the
same job for `LATLON` and `MERCATOR`.

## F7: each formula exists several times

| Formula | Copies |
|---|---|
| Mercator Y | 6: `Projection.cc`, `View.cc`, `projection.h`, `LANDSCAPE.fs`, `GeometryLatLon.cc` (2), `GeometryGaussian.cc` |
| Plane projections and their scale factor | 2: `Projection.cc` and `projection.h` / `scale.h` |
| Schmidt transform | 4: `schmidt.h`, `View.cc`, `geometry/gaussian.h`, `GeometryGaussian.cc` |
| Lambert grid | 2: `GeometryLambert.cc` and `geometry/lambert.h` |
| Lat/lon and Gaussian grids | 2 each: C++ and `geometry/*.h` |

The copies agree today (the pictures and picking match), but nothing checks it, and every change must be
made in each copy.

## F8: rotations need a raw matrix

Rotated lat/lon and oblique stereographic maps already work (section 2), but only through
`--view.trans.matrix` and 9 numbers in column order. Nobody will compute them by hand. The two existing tests
use the same matrix (a 45° rotation).

## F9: small defects

- In `compProjedPos`, `XYZ` with `isflat` applies `applySchmidt` twice. The result is overwritten by
  `scalePosition`, so it has no visible effect (already noted in the coordinates report).
- `ProjectionSet` hard-codes the number of projections (`nproj = 5`) and rebuilds its pointers by hand in
  its copy operator.
- `view.pitch` and `view.yaw` are silently ignored on maps.
- Tests: no test uses `POLAR_SOUTH`, template 13 or 30, or `view.trans` with another matrix; the Mercator
  test file is unused.

# 6. Proposals

In order of value for the effort.

**P1: one pass when it is enough (F1).** In `View::getNumberOfPasses`, return 1 for cylindrical
projections when the half-diagonal of the window plus the offset of the centre is less than π/2. Ten lines,
measured above: −24 % frame time for a T1798 field over Europe, −35 % for high-resolution land, identical
images.

**P2: reject unknown names (F5).** `typeFromString` should fail with the list of valid names, for
`view.projection`, `view.transformation` and `landscape.projection`. A few lines.

**P3: standard Lambert grids (F3).** For template 30, read `Latin1`, `Latin2`, `LoV`, `La1`/`Lo1` and
the scanning mode; compute the cone constant n = ln(cos φ1 / cos φ2) / ln(tan(π/4 + φ2/2) / tan(π/4 + φ1/2))
(n = sin φ1 when tangent), and place the grid from its first point. Keep the template 33 path as it is. Stop
with an error if a key is missing instead of using uninitialised values. A test file can be made with
`grib_set`, as here; a real file from another centre would be better.

**P4: Mercator grids, then other templates (F4).** A `GeometryMercator` for templates 10 and 13, with the
`aro_mercator` file as test. Then polar stereographic (20) and rotated lat/lon (1), which are common in
regional models. Each is a new geometry class with a C++ and a GLSL version (or one version, with P8).

**P5: widths in the map plane (F2).** In plane projections, compute the offset of wide lines from the
projected end points, as `posInMap` does for arrows. Widths become exact in every projection, and
`scalingFactor` is no longer needed for lines.

**P6: centre or pole instead of a matrix (F8).** Add `--view.trans.lat` and `--view.trans.lon`, and build
the matrix in `View::calcCoordm`:

- with `POLAR_NORTH`, the given point goes to the pole: an oblique stereographic map centred on a domain,
  close to its Lambert projection;
- with `LATLON` or `MERCATOR`, the given point goes to (0°, 0°): a rotated lat/lon map, like the grid of a
  rotated model.

`trans.matrix` stays for other uses. This also covers most of the need for a native Lambert display
projection, which I do not recommend adding for now.

**P7: polar limit as an option (F6).** For example `--view.clip.polar`, the latitude of the other
hemisphere where polar maps stop (default 60°, so pictures do not change).

**P8: one source for the formulas (F7).** GLSL and glm share most of their syntax (`vec3`, `atan`,
`clamp`, `mod`). The formulas can live in headers included both by the shaders and by the C++ code, with
a few macros for the differences. A small test program would then evaluate the C++ side and a shader
(transform feedback) on the same points and compare. This is the largest change and the most useful
before P3 and P4, which add new formulas.

**P9: tests and small fixes (F9).** Tests for `POLAR_SOUTH`, the Mercator grid, a standard Lambert grid,
`LATLON` widths and P6; remove the double `applySchmidt`; derive `nproj` from the enum; warn when `pitch`
or `yaw` is given on a map.

# Files

- `tools/run.sh OUTDIR section...`: the pictures (sections `gallery`, `europe`, `polarlimit`,
  `rotated`, `schmidt`, `dateline`, `pole`, `arome`, `lambert30`, `widths`, `typo`).
- `tools/bench.sh OUTFILE [case...]`: the frame times.
- `tools/passes.py OUT.png`: the frame time chart.
- `tools/render.sh`: one picture (copied from the vector report).
