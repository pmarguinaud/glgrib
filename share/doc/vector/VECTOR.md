---
title: "glgrib vector fields: a study of FieldVector"
subtitle: "master (ed37a516)"
date: 2026-12-10
---

# Summary

`FieldVector` draws a wind field as arrows or barbs, and optionally its norm as a coloured
surface. This study reads the code (`FieldVector.{h,cc}`, `VECTOR.vs/fs`, `Loader::uv2nd`,
`Geometry*::sample`) and checks each point with images rendered by master. The images are
made by `tools/run.sh`; the numbers of the sampling by `tools/sampling.py`.

What works: the rotation of grid-relative winds (rotated, stretched and Lambert grids) gives
the same directions as a lat/lon grid of the same date; arrows are cut cleanly at the edges of
the LATLON and MERCATOR maps; the arrows are resampled when zooming, so that their spacing on
the screen stays about constant; missing values (in both components) leave a clean hole.

| # | Problem | Cases | Severity | Fix |
|---|---------------------------|--------------------------|--------|-----------------|
| V1 | lat/lon grids: arrows 3 times closer east-west than north-south | limited-area lat/lon grids, crossing 0° or with Ni ≠ 2 Nj (EURAT01) | high | small |
| V2 | reduced Gaussian grids: arrows sparse east-west at high latitudes (2.7 times at 70°) | every ARPEGE/IFS grid | medium | one line |
| V3 | stretched grids: arrow density follows the model resolution | stretched grids | low | medium |
| V4 | arrow length tied to the requested density, not to the real spacing: past the grid resolution, arrows and barbs shrink to dots; no reference length | close zooms, coarse grids | medium | small |
| V5 | arrows hard to read: 1-pixel lines, head 10 % of the length | default arrows | medium | small |
| V6 | LATLON: arrows stretched east-west by 1/cos(lat) | LATLON at high latitudes | low | small |
| V7 | barbs: layout hard-coded for 6 levels and 2 pennant levels; pennants and barbs lost with other levels | `barb.levels`, `barb.pennant.levels` | high, rare | medium |
| V8 | v missing where u is valid: glgrib aborts | fields with a bitmap | high, rare | small |
| V9 | norm: drawn under the landscape; uniforms of `SCALAR` not reset (a masked scalar field hides the norm) | `norm.on` with other fields | medium | small |
| V10 | cost: every grid point is an instance, even the 99.7 % not drawn | large grids, barbs | medium | medium |
| V11 | code: dead expressions, 8-bit packing, hard-coded vertex numbers | -- | low | small |

# How a vector field is drawn

1. `setup` loads u and v, and `Loader::uv2nd` turns them into norm `n` and direction `d`
   (degrees, `atan2 (v, u)`); `applyNormScale` and `applyUVangle` correct both for stretched,
   rotated and Lambert grids.
2. `n` and `d` are packed on 8 bits (`FieldPacked<8>`), in two buffers.
3. `Geometry::sample` sets the packed direction of the points that are not drawn to 0 (the
   missing value). `reSample`, called when the view changes, re-packs the direction and samples
   again with `npts = 2 * density / (distance * fov)`: the number of arrow rows over 180° of
   latitude.
4. `VECTOR.vs` draws one instance per grid point: 5 or 8 vertices for an arrow, 22 for a barb.
   The shape is built in the plane tangent to the sphere (east, north), turned by the direction,
   scaled by `vscale = scale * pi / npts` (times `N / max N` unless `arrow.fixed.on`), then
   projected. A point with direction 0 collapses to the origin.
5. With `norm.on`, the norm is drawn with the `SCALAR` program of scalar fields, at 0.99 times
   the scale of the field.

# Zoom and readability (V4, V5)

The resampling keeps the spacing of the arrows on the screen about constant when zooming (top
row): this works in every projection. But the arrows are 1-pixel lines and the head is 10 % of
the length: a 5-pixel arrow has a head of less than a pixel, and most arrows read as dashes
(enlarged, bottom right). The length of an arrow is `N / max N` of the spacing: in weak-wind
areas all arrows are a few pixels long. The maximum is that of the whole field, so the same
wind is drawn with different lengths on two dates; there is no reference arrow.

![Global 0.25° wind, 950 hPa, arrows in black.](fig/zoom.png)

The arrow kinds differ little at this size; `head_size 0.3` helps most. With `fixed.on`, the
arrows are as long as the spacing and touch each other.

![Arrow kinds and options, enlarged 4 times.](fig/kinds.png)

`vscale` is `pi / npts`, from the requested density. When zooming in past the resolution of the
grid, `npts` keeps growing but the arrows cannot be closer than the grid points: arrows and
barbs shrink while their spacing grows. On the 0.5° grid below, at `fov 0.6`, barbs are a
quarter of their spacing.

![200 hPa jet over Australia, 0.5° grid, barbs.](fig/zoom_grid.png)

# Sampling (V1, V2, V3)

The arrows should be about as far apart east-west as north-south. Each geometry has its own
`sample`; the figure shows arrows of fixed length on four grids, from the same view.

![Arrows of fixed length, seen from 60° N, fov 12.](fig/sampling_maps.png)

`tools/sampling.py` applies the formulas of the C++ code to the grids, for the density of a
`fov 10` view, and gives the ratio of the east-west to the north-south spacing:

![Spacing ratio of the arrows chosen by `sample`, against latitude.](fig/sampling.png){ width=75% }

- **V1, lat/lon grids** (`GeometryLatLon::sample`):
  `lon_stride = |2 * lat_stride * Dlat / (Dlon * cos lat)|`. The factor 2 assumes `Ni = 2 Nj`,
  true for a global grid only; and `Dlon` is `last - first` longitude, -286° for EURAT01
  (328° to 42°) instead of 74°. The global 0.25° grid is right (ratio 1); EURAT01 has arrows
  3 times closer east-west (ratio 0.35).
- **V2, reduced Gaussian grids** (`GeometryGaussian::sample`): `lon_stride = lat_stride / cos lat`
  in grid points. On a reduced grid the rows already have fewer points at high latitude, so
  the division by `cos lat` is applied twice: the ratio is 1.3 at 45°, 1.9 at 60°, 2.7 at 70°
  (T1798), and goes past 20 near the poles.
- **V3, stretched grids**: the sampling is done in the computational grid. A stretched grid
  (T1798c2.4 below) gets arrows 2.4 times closer near the pole of stretching and 2.4 times
  further at the antipode, in each direction, than asked for.
- `GeometryLambert::sample` uses the extents in latitude and longitude of the corners, not the
  grid spacing; on the AROME 2.5 km domain of the tests the arrows look regular.

![T1798c2.4 (red) over the 0.25° grid (black), same date, arrows of fixed length, density 25.](fig/stretched.png)

The directions of the two grids agree within a few degrees wherever their arrows are close
(the rotated grid is corrected by `applyUVangle`):

![Same, zoomed off Brittany.](fig/rotation.png){ width=60% }

# LATLON (V6)

The arrow is built on the sphere and then projected. `scalingFactor` corrects the length for
MERCATOR and the polar projections, which are conformal (same scale in all directions), but
LATLON stretches east-west by 1/cos(lat): near 80° an eastward arrow is 6 times longer than a
northward one of the same speed, and the angles are distorted. Arrows are cut cleanly at the
edges of the map.

![LATLON, global 0.25° wind.](fig/latlon.png)

# Barbs (V7)

The barbs are built by `getPos3` in `VECTOR.vs`, from `barb.levels` (default 0 5 10 15 20 25,
one barb every 5 units) and `barb.pennant.levels` (0 25 50 75, one pennant every 25 units).
The shaft points to where the wind comes from; the barbs are on its clockwise side (seen from
the grid point) in the northern hemisphere and on its anticlockwise side in the southern, as is
the convention.

- The index list of the barb (`FieldVector.cc`) is fixed: line, 5 barbs, line extension
  (vertices 12 and 13, hard-coded in the shader), 2 pennants. With other levels the vertex
  numbers computed by the shader no longer match the list. With `levels 0 10 20 30`, the
  pennant of the jet is lost and the line extension draws a stray tick; with 8 levels, the
  barbs after the fifth are never drawn. `barbthres` and `pennthres` are arrays of 10: more
  levels are written past their end.
- A barb grows continuously between two levels: 7 m/s gives one barb and a stub of 40 % of a
  barb. The usual convention is half and full barbs only.
- The calm "circle" (`circle.level`, 1 m/s) is a small diamond.
- Barbs have the length of the spacing of the arrows: shafts touch their neighbours.

![Barbs, enlarged: 200 hPa jet over Australia with three sets of levels; weak winds at 950 hPa.](fig/barbs.png)

# Missing values (V8)

`uv2nd` sets norm and direction missing where u is missing. Where u is valid but v is missing,
it throws `"Inconsistent domain definition for U/V"`, inside an OpenMP loop: the exception
cannot leave the parallel region and glgrib aborts (`terminate called after throwing ...`,
exit code 134). It also compares v with the missing value of u, not of v. With both components
missing the result is right: no arrow and a hole in the norm (EURAT01 with a box set missing by
`tools/mask.c`; the dense east-west rows are V1).

![EURAT01, u and v missing in a box west of France.](fig/missing.png){ width=60% }

# Norm (V9)

The norm is drawn with the `SCALAR` program at 0.99 times the scale of the field. With
`--landscape.on` (scale 1) and the default field scale (1), the landscape hides it entirely
(top right). The tests use `--field[0].scale 1.01` to avoid this.

`scalar_t::render` sets only some of the uniforms of `SCALAR`: `discrete` and `mpiview_scale`,
but not `useVertexMask`, `smoothed`, `lreverse`, `RGBAM`... The program is shared with the
scalar fields, so these keep the value set by the last scalar field drawn. After a scalar field
with `mask.on`, `useVertexMask` is true; the vector has no mask attribute (value 0), so its norm
is masked from frame 1 on (bottom right: only the masked scalar field remains).

![Top: norm without and with the landscape. Bottom: norm alone, and after a masked scalar field.](fig/norm.png)

# Cost (V10)

All grid points are drawn as instances; the points not sampled collapse to the origin in the
vertex shader. At the density of a `fov 10` view, about 11,500 arrows are sampled over the whole
globe, out of the 4.3 million points of T1798 (0.3 %); fewer are visible. Time per frame, offscreen, 100 x 100 pixels, 60 frames (setup removed):

| Grid | Points | empty scene | arrows | barbs | norm |
|------|-------:|------:|------:|------:|------:|
| reduced Gaussian T1798 | 4,299,136 | 7 ms | 23 ms | 75 ms | 22 ms |
| lat/lon 0.25° | 1,038,240 | 7 ms | 11 ms | 23 ms | 8 ms |

Barbs (22 vertices per instance) cost 3 times the norm on T1798. Drawing only the sampled
points (an index buffer, rebuilt by `reSample`) would make the cost proportional to the
number of arrows.

# Code (V11)

- `d.vscale = ... / (meta_n.valmax || 1.0f)`: `||` gives a boolean, so the division is by 1.
  The shader divides by `valmax_n` itself, so the result is right, but the expression is dead.
- `vector_vs.alpha` is always 1, and the test `alpha == 0` of `VECTOR.fs` never discards.
- Norm and direction are packed on 8 bits: steps of 1.4° in direction and of 1/254 of the
  maximum in norm. Invisible on the images of this study.
- `uv2nd` copies the metadata of u into those of n and d (`// TODO : handle this differently`).
- The barb vertex numbers are spread over the C++ index list and the shader (V7).

# Proposals, by order of value

1. **V8, V9, V11:** small fixes: v checked against its own missing value and no exception in
   the parallel loop; the norm drawn at the scale of the field and every uniform of `SCALAR`
   set; dead code removed.
2. **V1, V2:** sampling: true longitude span and `Ni/Nj` for lat/lon grids; no `1/cos lat` on
   reduced Gaussian grids. One or two lines each; the references of the vector tests change.
3. **V5, V4:** readable arrows: a larger head by default, and a minimum head in pixels; the
   length from the real spacing of the sampled points (capped by the grid spacing), and an
   optional reference arrow (`vector.arrow.ref`, a speed drawn in a corner).
4. **V7:** barbs built from any number of levels (vertex count from the levels, or a geometry
   shader), half and full barbs only, in knots as an option.
5. **V10:** draw only the sampled points.
6. **V6, V3:** arrows built in the map for LATLON; sampling in physical space for stretched grids.

# Reproducing

From the top of the tree (master, built):

```
share/doc/vector/tools/run.sh OUT              # every image (sections: density sampling seam
                                               # barbs rotation norm arrows missing shared)
python3 share/doc/vector/tools/sampling.py OUT
python3 share/doc/vector/tools/figures.py OUT share/doc/vector/fig
```

`run.sh` renders each image with `tools/render.sh` (one offscreen frame, time and memory in
`OUT/<name>.time`). The `missing` section compiles `tools/mask.c` (ecCodes) to set a box of
points missing in a copy of the EURAT01 wind.
