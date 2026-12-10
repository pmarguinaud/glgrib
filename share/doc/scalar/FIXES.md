---
title: "glgrib scalar fields: the fixes"
subtitle: "Branch scalar-fixes against master (ed37a516)"
date: 2026-12-10
---

# Summary

Every problem of `SCALAR.pdf` is fixed. The figures
compare master with the branch, on the cases of the study (`tools/run.sh`, both builds).

| # | Problem | Fix |
|---|---------------------------|-------------------------------------------------|
| S1 | values on a threshold take the class below | `<` in `Palette::getColorIndex`, as `getColor`; the linear colour bar takes the colour of the middle of each class |
| S2 | fixed palettes: class index interpolated | the value is packed for every palette; the shader looks the thresholds up (binary search in a second palette buffer); `smooth.on` blends the class boundaries over one pixel |
| S3 | false classes on the rims of categorical fields | new option `scalar.nearest.on`: each fragment takes the value of the nearest corner of its triangle |
| S4 | points draw nothing with a fixed palette | gone with S2 (the buffer always holds packed values) |
| S5 | `pack.bits 32`: one colour | `Nmax` is a float, from `std::numeric_limits<T>::max ()` |
| S6 | 8-bit steps | `pack.bits` is 16 by default |
| S7 | constant field all red | packed as the middle level; named palettes built on the user range when given; a zero range is widened (1 %, or 1 around 0) |
| S8 | a cell lost at missing edges | the triangle is cut half-way along its edges, and the value interpolated between its valid corners |
| S9 | `discrete.integer` gives the first or last colour | the value is unpacked, then rounded |
| S10 | light ignores the relief | normal of the relief from the screen-space derivatives of the position (one per triangle) |
| S11 | `mask.x`/`mask.y` stay on the first segment | the segment search advances while `X[j+1] < x`; the sizes and the order of `mask.x` are checked |
| S12 | code | `widenRegion` uses a `std::vector`; `packUnpack` removed; the relief of fixed palettes comes from values (S2) |
| S12 | points: no mask, no MPI view, no discrete boundaries | the point program reads the mask, the MPI view and a boundary flag (a neighbour has another value) |
| S12 | MPI view ignored by plane projections | each task is shrunk towards the projection of its centre (`mpiview.h`, shared by triangles and points) |

New tests: `ptypefixed` (S1), `ptypenearest` (S3), `reliefshading` (S10), `mpiviewlatlon`,
`mpiviewpoints`, `myprocpoints` (S12).

The whole test suite was run with master and with the branch. Many reference images of
`share/doc/glgrib/samples` were already out of date on master (the cloud tests, for instance,
differ from their references by up to 15 % of the pixels with both builds); they are left alone.
The references of the 37 tests that differ between master and the branch (more than 0.01 % of
the pixels, colour tolerance 2 %) are updated, except `streammotion`, whose images depend on the
clock:

| Change | Tests (largest share of pixels changed) |
|-------------------------|---------------------------------------------------------------|
| light on the relief (S10) | `tharmonic4`, `harmonic_stretch`, `harmonic`, `tharmonic2` (about 50 %), `orography_height`, `contour_height`, `height_scalar` |
| fixed palettes (S2) | `fixedpalscalsmooth` (5.9 %), `fixedpalscalrough` (1.4 %) |
| 16 bits (S6) | `wind4` (11 %), `southamerica` (8 %), `shading`, `palette_values`, `palette_values_grad`, `contour9`, `contour5`, `z500t850`, `glob01`, `windlatlon`, `joachim`, `interpolation`, `zoomschmidt1`, `gauss_octahedral`, `contour_latlon4` (0.02 to 3 %) |
| missing edges (S8) | `small` (5 %), `missingvalue` (4.5 %), `sst` (2.9 %) |
| MPI views, discrete boundaries (S8, S9, 16 bits) | `mpihalo`, `mpihalo1`, `mpihalo2`, `mpitrans`, `mpiview`, `myproc`, `myproc22`, `scalar_diff` (0.1 to 2 %) |
| vertical sections (shared shader) | `wirevertical`, `roughvertical` (0.03 %) |

# S1. Values on the thresholds

![Precipitation type, fixed palette with thresholds 0, 1, ..., 9: rain (green) is drawn, snow is white.](fig/fixes/ptype.png)

# S2. Fixed palettes

The fixed palette now gives the same picture as the same colours without `fixed.on`: the class
boundaries are the isolines of the field, interpolated in the triangles. `ISOFILL` (master's
algorithm) differs slightly, because it cuts each triangle along straight lines.

![T224 temperature, thresholds 260 270 280 290 300 320 K.](fig/fixes/fixed.png)

# S3, S4. Categorical fields, points

`scalar.nearest.on` uses the program `SCALAR_NEAREST`, with a geometry shader that passes the
three corner values and the barycentric coordinates of the fragment; the fragment takes the value
of the corner with the largest coordinate. The boundaries run half-way between grid points, with
no false class. It works with every palette, and a missing nearest corner leaves the fragment out.

![Precipitation type, thresholds half-way. Top: rough, and nearest.on. Bottom: points.on.](fig/fixes/nearest.png)

# S5, S6. Packing

![850 hPa temperature, palette 270-275 K.](fig/fixes/bits.png)

# S7. Constant fields

![A constant field (280 K), palette cold_hot.](fig/fixes/constant.png)

# S8. Missing values

The fragment shader keeps the part of a triangle where the weight of its missing corners is below
one half, and divides the interpolated value by the weight of its valid corners (missing corners
hold 0). This is the cut of `ISOFILL`: half-way along each edge between a valid and a missing
corner. The valid area grows by half a cell.

![SST at 0.1° around Brittany.](fig/fixes/missing.png)

# S9. Discrete integer

![MPI task number, discrete.on and integer.on: the boundaries take the colour of one of the two tasks.](fig/fixes/discrete.png)

# S10. Light on the relief

The normal is computed in the fragment shader from `dFdx` and `dFdy` of the position with the
relief (`reliefLight`, set when the light and `geometry.height` are on). It is constant over a
triangle, so the shading is faceted at close range. It works in every projection, the relief
itself being drawn only in the orthographic view.

![T1798 orography, relief scale 0.03, light from 60° W, 20° N.](fig/fixes/light.png)

# S11. Mask interpolation

`createMask` now advances to the segment that holds the rank of the point (`X[j+1] < x`), and
extends the first or last segment only outside `[mask.x[0], mask.x[n-1]]`. It refuses `mask.x`
and `mask.y` of different sizes, fewer than two points, or a `mask.x` that does not increase.

The case of the study, `mask.x 0 0.5 1` and `mask.y 0 1 0` over 100 frames, on a 0.25° global
grid (points ranked from north to south): a point is hidden from the frame equal to its mask.
The mask should rise from 0 at the North Pole to 100 at the equator and come back to 0 at the
South Pole, so the field should shrink from both poles to the equator. On master, the mask keeps
rising to 200 towards the South Pole: the field only shrinks from the north, and half of it is
still drawn at the last frame.

![Frames 25, 50 and 75 (`tools/mask.sh`).](fig/fixes/mask.png)

![Fraction of the map drawn at each frame, measured on the images. The small offset from the
expected line is the half cell between the last drawn and the first hidden grid points.](fig/fixes/mask_curve.png){ width=70% }

# S12. Points and MPI view in plane projections

**Points.** `SCALAR_POINTS` now reads the same attributes as the triangles:

- the mask: a point is hidden from the frame given by its mask, as a triangle corner;
- the MPI view: the point is moved with its task;
- discrete mode: a point has one value, so there is no band between two values inside a point.
  The band drawn by the triangles is replaced by the points that lie on it: a point is a boundary
  point when one of its neighbours (`Geometry::getPointNeighbours`) has another value. Boundary
  points are drawn with `discrete.missing_color` (or the rounded value with `integer.on`). The
  flags are computed once, when `points.on` and `discrete.on` are both set.

![MPI view (MYPROC, scale 0.2): triangles, points.](fig/fixes/points_mpi.png)

![Default mask over 100 frames, frame 50: the grid points north of the equator are hidden.](fig/fixes/points_mask.png)

![Boundaries of the MPI tasks (`discrete.on`, transparent palette, black missing colour) over the
temperature, at a corner of three tasks. Points: size 1.5.](fig/fixes/points_discrete.png)

**MPI view in plane projections.** In the orthographic view, the whole field is drawn smaller by
`1/(1+s)` (`s` = `mpiview.scale`) and each task is pushed along the direction of its centre: each
task shrinks around its centre by `1/(1+s)`, and gaps open between tasks. The same shrinking is
now applied in the plane: each map position is brought towards the projection of the centre of
its task by `1/(1+s)`. In cylindrical projections, the centre is taken on the same side of the
date line as the point, so that tasks cut by the edge of the map shrink on both sides. The code
moved to `shaders/include/mpiview.h`, used by `SCALAR`, `SCALAR_NEAREST` and `SCALAR_POINTS`.

![MPI view in LATLON: triangles and points (size 0.3). The default point size, about 10 pixels,
fills gaps of this width.](fig/fixes/mpi_latlon.png)

![MPI view in MERCATOR and POLAR_NORTH.](fig/fixes/mpi_plane.png)

The triangles in the orthographic view are unchanged (identical images).

# Not done

- Relief is still drawn only in the orthographic view (left out, as asked).
- The two polar caps in LATLON and MERCATOR: their centre is the pole, whose projection is a
  line; they shrink towards one point of that line, and a small gap opens at one edge of the map.

# Reproducing

From the top of the tree, with master built, then the branch built:

```
share/doc/scalar/tools/run.sh OLD     # master
share/doc/scalar/tools/run.sh NEW     # scalar-fixes
share/doc/scalar/tools/mask.sh OLD mask   # S11, master
share/doc/scalar/tools/mask.sh NEW mask   # S11, scalar-fixes
share/doc/scalar/tools/points.sh OLD      # S12, master
share/doc/scalar/tools/points.sh NEW      # S12, scalar-fixes
python3 share/doc/scalar/tools/fixes.py OLD NEW share/doc/scalar/fig/fixes
```

The images `pt_half_nearest` and `sst_nearest` are rendered by `run.sh` with the option
`scalar.nearest.on` (unknown to master).
