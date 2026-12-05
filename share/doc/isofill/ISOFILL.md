---
title: "glgrib: the isofill algorithm (FieldIsoFill)"
subtitle: "How it works, what goes wrong, and a simpler alternative"
date: 2026-12-05
---

# Summary

`FieldIsoFill` (`--field[0].type ISOFILL`) fills the areas between levels of a field with one flat
colour per band. It draws in two passes:

1. the triangles of the grid whose three vertices fall in the same band, unchanged, on the GPU;
2. the other triangles, cut along the levels on the CPU into triangles, quadrilaterals and
   pentagons, stored in one vertex buffer per band.

The result is exact for the linear interpolation of the field on each triangle: the band edges
coincide with the lines drawn by `CONTOUR` at the same levels, and no crack appears between the
passes. But the study found four defects and a high cost:

| | Problem | Effect |
|---|---|---|
| P1 | a value exactly equal to a level gets no colour in pass 1 | areas at that value vanish (e.g. overcast with a level at 100) |
| P2 | missing values are ignored | missing areas filled with the top band |
| P3 | user levels are not sorted | holes and wrong colours |
| P4 | colour of the outer bands: `level × 0.99 − 1` | wrong colour when the first or last level is below −100 |
| P5 | cost of pass 2 | up to 1.2 GB of buffers and 2.5 s for 80 levels on a 1.9 M point grid |

A prototype that picks the band per fragment (one pass, no CPU work, the value of each vertex
interpolated by the GPU) produces the same bands, fixes P1 to P5 at once, sets up in 0.03 s and
needs 4 bytes per grid point whatever the number of levels. Its only drawback found so far: band
edges are not antialiased.

All pictures come from master (`ed37a516`), with a diagnostic patch (`tools/diag.patch`) that
draws one pass alone, prints sizes and timings, and holds the prototype. Scripts:
`tools/render.sh` (scenes), `tools/figures.py` (figures), `tools/cases.py` (diagrams, with a
port of the splitting routine to Python).

# What ISOFILL does

Options (`--field[0].isofill.*`):

| Option | Default | Meaning |
|---|---|---|
| `number` | 10 | number of levels, evenly spaced strictly between `min` and `max` |
| `min`, `max` | field min, max | range of the generated levels |
| `levels` | (empty) | explicit list of levels; replaces the three above |

*n* levels make *n* + 1 bands. The colour of a band is the palette colour of a value inside it: the
middle of the band, `level[0] × 0.99 − 1` below the first level, `level[n−1] × 1.01 + 1` above the
last one. The palette options (`palette.name`, `palette.min`, `palette.max`, `palette.values`, …)
apply as for `SCALAR`. Eight tests of the test suite use ISOFILL: `isofill`, `isofillwire`,
`isofilltemp`, `isofilllambert`, `isofilllatlon`, `precipeurope`, `precipfixed`, `fixedpaltemp`.

# The algorithm

Code: `src/glGrib/FieldIsoFill.cc`, shaders `ISOFILL1.{vs,gs,fs}` and `ISOFILL2.{vs,fs}`.

## Setup (`FieldIsoFill::setup`, line 292)

1. Load the field and the geometry; compute the levels and the colour of each band (line 337).
2. **Pass 2 geometry**, in parallel over the triangles of the grid (OpenMP, one set of buffers per
   thread and per band, line 325):
   - `processTriangle1` (line 253) skips the triangle if its three values are all below the first
     level, all above the last one, or all strictly between two consecutive levels;
   - otherwise `processTriangle2` (line 146) converts the three vertices to unit vectors and walks
     the levels upwards (below). Each polygon is appended to the buffers of its band, with its own
     vertices (no sharing), as longitude and latitude.
3. **Pass 1 colour index**: one byte per grid point, the index in the palette of the colour of the
   band of the point (line 361).
4. The per-thread buffers are copied into one vertex buffer and one element buffer per band.

## Splitting a triangle (`processTriangle2`)

For each level in increasing order, the vertices are marked above (`level <= v`) or below. If
exactly one vertex differs from the two others (the *lone* vertex), the level crosses the triangle:
the two cut points are interpolated linearly on the two edges of the lone vertex (on the chords
between unit vectors, then normalised). The polygon between this cut and the previous one goes to
the band below the level. The first level above all three values closes the triangle: the rest goes
to the current band.

![The cases of processTriangle2. Between two cuts, the polygon is a quadrilateral if the lone vertex is the same, a pentagon if it changes (from the lowest to the highest vertex, around the middle one). The polygons are convex: the field is linear on the triangle, so the cuts are parallel segments; they are drawn as fans of triangles.](fig/cases.png)

![The two passes on a small grid (Python port of the code). Left: pass 1 keeps the triangles of one band (here 33 of 128). Middle: pass 2 cuts the 95 others. Right: both passes together, with the isolines of the exact field: the bands follow the linear interpolation of the field on each triangle, not the field itself.](fig/passes.png)

## Pass 1 on the GPU

The vertex shader gets the colour index of each vertex; the geometry shader (`ISOFILL1.gs`) emits
the triangle only if the three indices are equal, and the fragment shader looks the colour up in
the palette. The geometry shader is the filter: the CPU does not build a list of these triangles,
the whole triangle buffer of the grid is drawn.

## Pass 2 on the GPU

One draw call per band, with a uniform colour (`ISOFILL2`).

![The test isofill (temperature, t1798 grid, fov 0.5°, 10 levels between 294 and 296 K): the image, the triangles of the grid (option scalar.wireframe.on), pass 1 alone and pass 2 alone (diagnostic patch).](fig/real_passes.png)

# Properties checked

- **Band edges = contour lines.** `CONTOUR` interpolates the same way on each triangle edge; the
  black lines of a `CONTOUR` field at the same levels lie exactly on the band edges.

![ISOFILL with CONTOUR at the same levels.](fig/contour.png)

- **No cracks.** Pass 2 recomputes the positions of the grid vertices (lat/lon → unit vector →
  lat/lon), so shared edges of the two passes could differ by rounding. With a black background,
  40 levels and views of 20°, 2° and 0.2°, no background pixel shows inside the field.
- **Same colours.** Pass 1 reads the colour from the palette buffer, pass 2 gets it as a uniform:
  the colours of the two passes are identical (pixel histograms).
- **The diagonal matters.** On a grid, each cell is split into two triangles along one diagonal.
  Where the field has a saddle in the cell, the choice of the diagonal decides which bands connect
  (also true for `CONTOUR`). Bands look angular at low resolution, with a bias along the diagonal.

![A saddle in one grid cell: the two choices of the diagonal give two different topologies.](fig/diagonal.png)

# Problems

## P1: a value equal to a level

The three steps classify a value equal to a level differently:

| Step | Rule | A value equal to level *k* |
|---|---|---|
| `processTriangle1` (skip test) | strict inequalities | never skipped: goes to pass 2 |
| `processTriangle2` | `level <= v` | belongs to the band above level *k* |
| pass 1 colour index (line 371) | `level[j−1] < v < level[j]` | **no index assigned** |

The colour buffer is not initialised: a point on a level gets whatever the mapped buffer holds
(here a transparent entry, probably 0, the first palette entry). A triangle whose three vertices are on the
same level has three equal indices: pass 1 draws it with that colour. Pass 2 draws the same
triangle in its band, but later and at the same depth: the depth test (`GL_LESS`) rejects it.

Fields with values that hit levels are common: cloud cover (0 and 100 %), precipitation (0),
integer or coarsely packed fields, user levels on round values.

![Effect of P1: the possible cases (Python port).](fig/level_equal.png)

![Cloud cover (t1198, overcast = 100). With a level at 99.9, overcast areas are red. With a level at 100, they disappear (the landscape shows through). Pass 2 alone draws them correctly; pass 1 hides them. The prototype draws them.](fig/level100.png)

In `precipeurope` and `precipfixed` (level 0, dry areas exactly 0), the bug is hidden: the first
palette colour is transparent, which is also the colour wanted for dry areas.

## P2: missing values

`SCALAR` discards the triangles that touch a missing value; ISOFILL loads the field without the
missing value options and treats the missing value (a large number) as data. Missing areas take
the colour of the top band, and every triangle between a valid and a missing value is cut by all
the levels (in this example 62 490 pass 2 vertices for 4 096 grid points).

![Clay fraction (t49 grid, sea missing). The prototype discards triangles with a missing vertex, as SCALAR.](fig/missing.png)

## P3: levels not sorted

`--isofill.levels` is used as given; both passes assume increasing levels.

![Left: levels 294.5 295 295.5. Right: the same levels as 294.5 295.5 295: holes (black) and wrong bands.](fig/unsorted.png)

## P4: colour of the outer bands

The colour of the band below the first level is that of `level[0] × 0.99 − 1`, and above the last
level that of `level[n−1] × 1.01 + 1`. These values are outside the band only if |level| < 100:

| First level | Value used | In the band below the first level? |
|---|---|---|
| 50 | 48.5 | yes |
| 1000 | 989 | yes |
| −50 | −50.5 | yes |
| −300 | −298 | **no**: inside the next band, both bands get the same colour |

and symmetrically for the last level (wrong for a last level below −100, e.g. −150 → −150.5). This
happens with fluxes (W m⁻², often below −100), differences of geopotential or pressure.

## P5: cost

Pass 2 stores, for each band, every polygon with its own vertices (8 bytes each) and its triangles
(12 bytes each). Its size grows with the number of levels and with the roughness of the field:

| Field | Levels | Pass 2 vertices | Pass 2 triangles | Pass 2 buffers (MB) | Setup (s) | Peak memory (MB) |
|---|---:|---:|---:|---:|---:|---:|
| T t1798 | 10 | 2.0 M | 0.86 M | 25 | 0.85 | 177 |
| T t1798 | 80 | 13.6 M | 6.0 M | 172 | 1.45 | 355 |
| N t1198 | 10 | 15.0 M | 6.7 M | 192 | 0.94 | 378 |
| N t1198 | 80 | 89.4 M | 43.4 M | 1179 | 2.52 | 1659 |

(T t1798: temperature, 4.3 M points; N t1198: cloud cover, 1.9 M points; 14 threads; setup = after loading the field; peak memory of the whole process, which keeps the
per-thread buffers and their copy in the GPU buffers at the same time. The full table is in
`fig/cost.md`.) For comparison, pass 1 needs one byte per grid point.

![Cost against the number of levels; dashed lines: the prototype.](fig/cost.png)

## Smaller points

- The `light` option is ignored (`render` does not use it), unlike `SCALAR`.
- `std::vector<isoband_maker_t> isomake[nth]` is a variable-length array, a GCC extension.
- Pass 1 needs a geometry shader (OpenGL 3.2): not available in WebGL or OpenGL ES 3.0 (see the
  report on glgrib in a web browser).
- *n* + 1 draw calls for pass 2; the cut points of an edge are computed twice (once for each
  triangle) and stored once per polygon.

# An alternative: the band per fragment

The band of a point only depends on the value interpolated at that point. The GPU already
interpolates vertex attributes linearly on each triangle, which is exactly the interpolation of
pass 2. So one pass is enough:

- vertex shader: pass the value of the vertex (a float), and a flag for missing values;
- fragment shader: discard if the flag is set; count the levels `<= value`; that count is the band;
  take its colour from a uniform array.

The prototype (`tools/diag.patch`, shaders `ISOFILL3.vs` and `ISOFILL3.fs`, 50 lines;
`GLGRIB_ISOFILL_GPU=1`) draws the triangles of the grid once.

![Master against the prototype (test isofill). The band of 6 370 pixels of 960 000 differs, all of them except 2 on band edges: the edges of master are antialiased (multisampling on the edges of the polygons of pass 2), those of the prototype are not.](fig/prototype.png)

| | Master | Prototype |
|---|---|---|
| Bands | exact for the linear interpolant | same |
| P1 (value on a level) | wrong | right (one rule: `level <= v`) |
| P2 (missing values) | wrong | right (discarded as in `SCALAR`) |
| P3 (unsorted levels) | wrong | still wrong: sort the levels once on the CPU |
| P4 (outer colours) | wrong | unchanged: compute the colours properly |
| Setup, t1798, 10 levels | 0.85 s | 0.03 s |
| Memory | 1 B per point + pass 2 (up to GBs) | 4 B per point |
| Cost per frame | 2 passes, *n* + 2 draw calls | 1 draw call, a loop over the levels per fragment |
| Band edges | antialiased | aliased |
| Geometry shader | needed | not needed |

Points to settle before replacing pass 1 and pass 2:

- **Antialiasing of band edges**: blend the two colours over one pixel with `fwidth (value)`, or
  run the fragment shader per sample (`GL_SAMPLE_SHADING`).
- **Number of levels**: a uniform array limits it (256 in the prototype); a 1D texture of levels and
  a binary search remove the limit and the linear loop.
- **Precision**: the value is a 32-bit float per vertex, so a field like pressure (101 325 Pa)
  keeps steps of about 0.01 Pa: enough for levels.

# Proposals

1. **Replace both passes by the band per fragment** (recommended), with: levels sorted and made
   unique, missing values discarded, the colours of the outer bands taken from the palette at
   `level[0] − spacing` and `level[n−1] + spacing` (or the palette ends), edges smoothed with
   `fwidth`, the `light` option as in `SCALAR`. New tests: a level equal to data values (cloud cover
   at 100), missing values, negative levels, unsorted levels. This removes about 300 lines of C++,
   the geometry shader and the OpenMP code.
2. **Or fix the current algorithm** with the same rule everywhere: band = number of levels `<= v`
   in the colour index of pass 1 and in the skip test, the colour buffer always assigned, missing
   values (triangles skipped in both passes), sorted levels, colours of the outer bands. The cost
   (P5) stays.

Questions:

- Is the aliasing of band edges acceptable as a first step, or should the smoothing be part of the
  change?
- Should ISOFILL keep a CPU path (e.g. to export polygons one day), or can it go?
