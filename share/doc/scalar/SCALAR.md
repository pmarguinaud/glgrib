---
title: "glgrib scalar fields: how FieldScalar works, and its problems"
subtitle: "Study of master (ed37a516)"
date: 2026-12-07
---

# Summary

`FieldScalar` draws a field as a coloured surface: one vertex per grid point, the triangles of the
grid, and a palette lookup in the fragment shader. It is the default field type, and the one most
plots use. This study reads the code (`FieldScalar.cc`, `Field.cc`, `Palette.cc`, the `SCALAR`
and `SCALAR_POINTS` shaders, `enlight.h`) and checks each finding with images rendered by master.

The continuous case works well: values are interpolated linearly in each triangle and coloured per
fragment, so the colour boundaries are exact piecewise-linear isolines, the same as `ISOFILL`.
The problems are in the less common paths: fixed palettes, categorical fields, packing options,
constant fields, points, light, masks.

| # | Problem | Seen with | Severity | Fix |
|----|------------------------------------------|----------------------|----------|----------------|
| S1 | A value equal to a threshold of a fixed palette takes the colour of the class below; the colour bar shows the class above | integer fields (precipitation type: rain disappears) | high | one character |
| S2 | Fixed palette: the colour index, not the value, is interpolated; class boundaries are staircases | `fixedpalscalrough`, `fixedpalscalsmooth` | medium | small: look up the thresholds in the shader |
| S3 | Categorical fields: interpolation invents classes along every boundary; `discrete` draws a one-cell band instead | precipitation type, MPI tasks | medium | medium: nearest-point colouring |
| S4 | Points with a fixed palette: nothing is drawn | `points.on` with `fixed.on` | high, rare | one argument |
| S5 | `pack.bits 32`: one colour everywhere | `pack.bits 32` | high, rare | small |
| S6 | Default 8-bit packing: 254 levels over the whole range of the field; steps show with a narrow palette | any zoom on a narrow palette range | medium | trivial: 16 bits by default |
| S7 | Constant field: division by zero when packing; `cold_hot` palette all red, whatever `min`/`max` | zero precipitation, empty masks | medium | small |
| S8 | Missing values: every triangle with one missing corner is dropped; the valid area shrinks by up to one cell | SST, limited areas | low | medium |
| S9 | `discrete.integer` with a value palette rounds the packed value (0 or 1): boundaries take the first or last colour | MPI tasks | low | small |
| S10 | Light ignores the relief: the normal is that of the sphere | `geometry.height` with light | low | medium |
| S11 | `scalar.mask`: the interpolation in `mask.x`/`mask.y` never leaves the first segment | masks with more than two points | low | small |
| S12 | Code: variable-length array of `std::set` (GCC only); `packUnpack` unused and inconsistent; relief from colour indices with fixed palettes | — | low | small |

Run time is not an issue: setup takes 0.2 to 0.7 s for grids of 73,000 to 4.3 million points, and
region widening (`widen`) adds at most 0.4 s.

# How a scalar field is drawn

## Setup (`FieldScalar<N>::setup`)

`N`, the number of bits per value, is chosen by `scalar.pack.bits` (8 by default, 16 or 32) when
the field is created (`Field.cc`). Then:

1. The field is loaded as floats, with its minimum, maximum and missing value.
2. The palette is built from the options and from the minimum and maximum of the field.
3. The geometry (grid points and triangles) is loaded.
4. Each value is stored in an OpenGL buffer of `N`-bit integers, `colorbuffer`:
   - **Usual palette:** packed, `b = 1 + round ((2^N − 2) (v − min) / (max − min))`, 0 for a
     missing value. The shader reads `b / (2^N − 1)` (normalised attribute) and unpacks it.
   - **Fixed palette** (`palette.fixed.on`): the CPU computes the colour index of each point,
     `getColorIndex (v)`, 1 to the number of colours, 0 for missing; the attribute is not
     normalised.
   - Before packing, optional region widening and merging (`scalar.widen`).
5. Optional relief (`geometry.height`), mask (`scalar.mask`), MPI view (`mpiview`).

## Render

Two programs:

- **`SCALAR`** (default): the triangles of the grid. The vertex shader places each grid point
  (projection, scale, relief, MPI displacement) and passes the packed value. The fragment receives
  the value interpolated linearly in the triangle, plus the value of the provoking vertex
  (`flat`). `enlightFragment` then:
  - discards the fragment if a corner is missing;
  - in `discrete` mode, uses the missing colour (or discards) where the interpolated value differs
    from the flat one, i.e. in every triangle whose corners differ;
  - looks up the colour: with a usual palette, unpacks the value and maps it to the palette
    (nearest colour, or linear blend with `smooth.on`); with a fixed palette, rounds (or blends)
    the interpolated colour index;
  - applies the light.
- **`SCALAR_POINTS`** (`scalar.points.on`): one square per grid point (instanced), coloured with
  the value of the point.

![The triangles of a T224 grid: each colour boundary is a straight segment in each triangle.](fig/triangles.png)

# S1. Values on the thresholds of a fixed palette

`Palette::getColorIndex`, used for the map, puts a value in class *i* when
`v <= values[i+1]`. `Palette::getColor` and the colour bar use `v < values[i+1]`. For a
continuous field the difference is invisible. For an integer field with integer thresholds, every
value falls on a threshold and takes the colour of the class below.

The figure shows the precipitation type (`ptype.grib`: 0 none, 1 rain, 5 snow, 6 wet snow, 7 mixed,
8 ice pellets) with one colour per class and thresholds 0, 1, 2, ..., 9. The 4,034 rain points of
this view take colour 0, which is transparent: rain disappears. Snow is drawn cyan (class 4),
wet snow white (class 5). With thresholds at −0.5, 0.5, ..., 8.5 the colours are right.

![Precipitation type, fixed palette. Left: thresholds on the integers. Right: thresholds half-way.](fig/ptype.png)

**Fix:** `<` in `getColorIndex`, as in `getColor`.

# S2. Fixed palette: interpolated colour index

With a fixed palette, the CPU computes the class index of each grid point, and the GPU
interpolates the index, not the value. The boundary between two classes is then where the
interpolated index crosses a half-integer, which has nothing to do with where the value crosses the
threshold. The result is a staircase that follows the grid, shifted from the true isolines.
The same colours with a usual palette (value interpolated, lookup per fragment) and `ISOFILL`
agree with each other.

![T224 temperature, thresholds 260 270 280 290 300 320 K. Fixed palette, the same palette not fixed, ISOFILL, ISOFILL with the triangles.](fig/fixed.png)

The tests `fixedpalscalrough` and `fixedpalscalsmooth` draw this case (fixed palette on a
continuous temperature).

**Fix:** pass the packed value as for the other palettes, and look up the thresholds in the shader
(the threshold values in the palette buffer, a short loop or binary search). The fixed palette
then draws exact isolines.

# S3. Categorical fields

For a categorical field (precipitation type, land use, MPI task number), interpolating between two
classes is meaningless: between "none" (0) and "snow" (5) the interpolated value passes through 1,
2, 3 and 4, so thin rims of rain, freezing rain and the other classes outline every boundary. This
happens in every mode that interpolates: fixed palette rough or smooth, usual palette.

- `discrete.on` avoids the false classes by giving the missing colour to every triangle whose
  corners differ. That is a band one cell wide along each boundary (grey in the figure).
- `points.on` shows the true class of each grid point, but as separate squares, and does not
  work with a fixed palette (S4).

![Precipitation type, thresholds half-way. Fixed palette: rough, smooth, discrete, points. Usual palette: rough, points.](fig/categorical.png)

**Proposal:** a "nearest" mode, where each fragment takes the class of the nearest corner of its
triangle. A geometry shader (as in `ISOFILL1`) can pass the three corner values and the barycentric
coordinates to the fragment, which picks the corner with the largest weight. The boundaries then
run half-way between grid points, with no false class and no band.

# S4. Points with a fixed palette

`points_t::setupVertexAttributes` always declares the value attribute as normalised. With a fixed
palette the buffer holds colour indices (1 to 9 here), which the shader reads as 1/255 to 9/255 and
rounds to index 0, the transparent missing colour. Nothing is drawn (figure of S3, top right of the
second row).

**Fix:** pass `fixed ? GL_FALSE : GL_TRUE`, as `scalar_t` does.

# S5, S6. Packing

`render` computes `Nmax = 2^bits − 1` in an `int`. With `pack.bits 32` this overflows:
`Nmax` becomes −1, and `unpack` maps every value to the upper half of the range. Here, everything
is drawn in the last colour of the palette. Even without the overflow, 32-bit integers read as
normalised floats keep only 24 bits.

With the default 8 bits, a field is stored on 254 levels of its whole range. The 850 hPa
temperature spans about 80 K, so one level is 0.3 K. With a palette over 270 to 275 K, the 256
colours of the palette fall on 16 levels: the bands are visible, and the shape of the transition
changes (Scandinavia, below). With 16 bits the steps are 0.001 K.

![850 hPa temperature, palette 270-275 K. Top: 8 and 16 bits. Bottom: 8 bits and 32 bits, wider view.](fig/bits.png)

**Fix:** compute `Nmax` from `std::numeric_limits<T>::max ()` (as `pack` does), and for 32 bits
upload floats rather than integers. Use 16 bits by default: it costs 1 more byte per grid point
(2 MB for a 2-million-point grid) and removes the steps.

# S7. Constant fields

When the field is constant (`min = max`), `pack` divides 0 by 0 for every point (the cast of
`NaN` to an integer is undefined). The usual palettes built from the field range (`cold_hot`,
`cloud_auto`, and the default black-white) put all their colours at the same value, so the
whole map takes the last colour, and so does the colour bar, even when the user gives `min` and
`max`. A 280 K field with `cold_hot` from 270 to 290 K should be white; it is red.

Constant fields are common: zero precipitation at the start of a forecast, an empty mask, a
land-sea mask over the sea.

![A constant field (280 K). Left: cold_hot. Right: cold_hot from 270 to 290 K.](fig/constant.png)

**Fix:** pack a constant field as the middle level (or 1); build the named palettes from the user
`min`/`max` when given, and widen a zero range before building them.

# S8. Missing values

A missing grid point has value 0 in the buffer, and a per-vertex flag set to 1. The flag is
interpolated, and the fragment is discarded as soon as it is positive, so every triangle with one
missing corner disappears. The valid area shrinks by up to one cell along the edge of the missing
area, which becomes a staircase that follows the grid and the direction of its diagonals.

![SST at 0.1° around Brittany (land is missing). Right: the triangles.](fig/missing.png)

This is the usual choice, and it is acceptable for fine grids. A better edge would draw the part
of each such triangle nearer to its valid corners, as `ISOFILL` clips at mid-edge.

# S9. Discrete mode and integers

`discrete.on` compares the interpolated value with the flat value of the provoking vertex; where
they differ (any triangle with different corners), it uses the missing colour, or discards the
fragment when that colour is transparent. This draws the boundaries between regions, as in the MPI
tests.

`discrete.integer.on` is meant to colour these fragments with the rounded value instead. But the
value is the packed one, between 0 and 1, so the rounding gives 0 or 1, i.e. the minimum or the
maximum of the field: the boundaries are drawn in the first or last colour of the palette (purple
and red below), never in the colour of either region. The option only works with a fixed palette,
where the value is a colour index.

Discrete mode also relies on packing: with 8 bits, two values closer than 1/254 of the range share
a level, so a field with more than 254 distinct values cannot be shown as discrete.

![MPI task number (80 tasks). Plain; discrete.on; discrete.on with integer.on.](fig/discrete.png)

**Fix:** unpack the value, round it, and pack it again (or round in value space) before the lookup.

# S10. Light on the relief

The light uses the position on the sphere as the normal (`fragmentPos`). With `geometry.height`,
the relief changes the shape of the surface but not the normal: the light only darkens the map
from one side to the other, mountains are not shaded.

![T1798 orography with relief (scale 0.03). Right: light from 60° W, 20° N.](fig/light.png)

**Fix:** compute a normal from the relief: per vertex on the CPU (from the triangles), or in the
fragment shader from the screen-space derivatives of the position (`dFdx`, `dFdy`).

# S11. Mask interpolation

`createMask` maps the rank of each grid point, `x`, to a frame through the piecewise-linear
function given by `mask.x` and `mask.y`. Its search loop breaks as soon as `X[j] <= x`, which is
always true for `j = 0`; so it always uses the first segment and extrapolates it. With
`mask.x 0 0.5 1` and `mask.y 0 1 0`, the mask grows to 2 instead of coming back to 0. The bound
check `j > X.size ()` is also one too far. The default (two points) is not affected.

![The mask function: requested, and computed by master.](fig/mask.png){ width=60% }

**Fix:** advance while `X[j+1] < x`.

# S12. Code

- `widenRegion` declares `std::set<int> halo1[nb], halo2[nb]`: a variable-length array of
  non-POD objects, a GCC extension that Clang rejects. A `std::vector<std::set<int>>` does the same.
- `FieldPacked::packUnpack` is not called anywhere, and packs with `nmax − 1` but unpacks with
  `nmax`.
- With a fixed palette and `geometry.height.on` without a height file, the relief is taken from
  `colorbuffer`, which holds colour indices: the relief is the class number divided by 255.
- Points support neither the mask, nor the MPI view, nor discrete boundaries.
- Relief and MPI displacement apply only to the orthographic view (`XYZ`): plane projections
  ignore them.

# Cost

Setup and one frame, offscreen (`/usr/bin/time`, total run of `glgrib`):

| Field | Points | Time (s) | Memory (MB) |
|------------------------------|----------:|----------:|------:|
| constant field 0.5° (copy of `t850.grb`) | 259,920 | 0.2 | 105 |
| T224 temperature (stretched Gaussian) | 72,896 | 0.3 | 111 |
| precipitation type 0.2° | 1,621,800 | 0.35 | 127 |
| MPI tasks T1798c2.2 | 1,924,228 | 0.26 | 124 |
| same, `widen` radius 5 / 20 / 40 | 1,924,228 | 0.29 / 0.35 / 0.65 | 124 |
| SST 0.1° | 4,290,261 | 0.52 | 172 |

Most of the time is reading the file and building the geometry; `FieldScalar` itself is cheap.

# Proposals, by order of value

1. **S1, S4, S5, S11, S12:** one-line or few-line fixes; no change of behaviour except where it is
   wrong today.
2. **S6:** 16 bits by default.
3. **S7:** constant fields: safe packing, named palettes from the user range.
4. **S2:** fixed palettes looked up per fragment (exact isolines, like the usual palettes and
   `ISOFILL`). The references of `fixedpalscalrough` and `fixedpalscalsmooth` change.
5. **S3:** a nearest-point mode for categorical fields.
6. **S9, S10, S8:** discrete integer rounding, normals from the relief, clipped missing edges.

# Reproducing

From the top of the tree (master, built):

```
share/doc/scalar/tools/run.sh OUT
python3 share/doc/scalar/tools/figures.py OUT share/doc/scalar/fig
```

`run.sh` renders every image with `tools/render.sh` (one offscreen frame, time and memory in
`OUT/<name>.time`).
