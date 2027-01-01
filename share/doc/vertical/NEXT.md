---
title: "glgrib vertical sections: the next issues"
subtitle: "What is left after the heights (V1, V2), and how to solve it"
date: 2026-12-06
---

# Summary

*Status (2026-12-07): all nine issues are solved on the branch `vertical-heights`: issue 1 in
`WALK.md`, issues 2 to 9 in `FIXES.md`. Issue 6 was first settled by not drawing vertical sections in
plane projections; since January 2027, `--section.on` draws the path on the map and a 2D panel.*

The branch `vertical-heights` solves V1 and V2 of `VERTICAL.md`. These issues are left, in the
order in which they should be tackled:

| # | Issue | Proposal | Size | Changes images |
|---|---|---|---|---|
| 1 | V6 cost: one full-grid scan per section; V4 sections under 1° dropped | walk from triangle to triangle along the arc | large | slightly (point positions) |
| 2 | V5 a single level draws nothing; V4 nothing says a section was dropped | flat ribbon or warning; messages | small | no |
| 3 | V8 markers leave `gl_Position` unset | put markers outside the clip volume | tiny | no |
| 4 | V7 three options ignored; decimation; value packing; `opts_geom` | clean-up | small | decimation only |
| 5 | Model levels need `height.path` | heights from the hybrid coefficients | medium | no (new feature) |
| 6 | V3 nothing drawn in plane projections | path on the map, then a 2D panel | medium to large | new output |
| 7 | V9 light ignored | normal of the plane of the section | small | with light only |
| 8 | Polar cap of Gaussian grids not covered | close the cap, or fall back on the nearest row | small | near the poles |
| 9 | Relief under the wall not in metres | share the exaggeration with `geometry.height` | small | with relief only |

Items 2, 3 and 4 fit in one small pull request. Item 1 is the main piece of work: it fixes the
cost and makes V4 disappear. Item 6 is the only one that needs a design decision.

# 1. Walk along the arcs (V6, V4)

**Problem.** `setup` finds the points of a section with `Contour::processTriangles`. That function
traces the zero contour of `dot (n, xyz)` over the whole grid, where `n` is the normal of the
plane of the section. Then it keeps the points that lie on the minor arc. So each section scans
every triangle of the grid: 1.1 s per section on T1798 (4.3 M points). It also returns pieces of
the whole great circle in an arbitrary order, which is why the 1° limit and the end-point search
(`look4end`) exist.

**Solution.** Follow the arc itself:

1. Find the triangle that contains `xyz1`: `Geometry::getTriangle (lat, lon)` already exists.
2. In that triangle, find the edge the arc leaves by: the edge whose two vertices are on either
   side of the plane (`dot (n, xyz)` changes sign) and whose crossing point lies ahead along the
   arc. Store the crossing point, with the edge weights.
3. Move to the neighbour across that edge (`Geometry::getTriangleNeighbours`). Repeat until the
   current triangle contains `xyz2`.
4. A grid edge (`triangleIsEdge`, limited-area grids) or a missing neighbour ends the piece. In
   that case, look for the next triangle along the arc with `getTriangle` on points sampled past
   the edge. A section crossing a limited-area domain then gives several pieces, as it does today.

Cost: one lookup, plus one step per triangle crossed. A 2000 km section on T1798 crosses a few
hundred triangles instead of scanning 8.6 million, so the cost becomes negligible against the reading
of the files. The points come out in order and in one piece, so the markers between pieces are
only needed at grid edges.

V4 disappears: a short section is just a walk that ends early. Only two cases remain, where the
plane of the section is undefined: `xyz1 = xyz2`, and antipodal points. Both get a warning.

**Risks.**

- *Ties:* the arc passes exactly through a vertex. Use a consistent sign rule, counting `0` as
  positive, as `processTriangles` already does.
- *Missing neighbours* at the poles of Gaussian grids: see item 8.

**Cheaper first step.** Keep `processTriangles`, but scan the grid once for all sections, testing
each triangle against every plane. This saves time only with many sections, and keeps V4.

**Validation.**

- Points: compare with `parse_debug.py coverage` on the 40 random sections of `gaps.py`. Every
  crossing found by the scan must be found by the walk.
- Images: the 11 vertical tests with the same points. Only the decimation can differ.
- Time: `cost.sh`.

# 2. Messages and single level (V5, V4)

**V5.** With one file, `Nz − 1 = 0` quads are drawn. Two possible fixes:

- draw a flat ribbon of height `top` with the single level's colours, which is useful to show a
  surface field along a path;
- or stop with a message: "vertical : at least two levels are needed".

The ribbon is a two-line change in `setup`: duplicate the level, with heights 0 and `top`.
I would do the ribbon, because it gives something useful instead of an error.

**V4.** Until item 1, write a warning for each section that is dropped (length under 1°). With
the walk, only degenerate sections are warned about.

# 3. Markers (V8)

For a marker (latitude 2π), `VERTICAL.vs` sets the missing flag but not `gl_Position`. Set
`gl_Position = vec4 (0, 0, 2, 1)` there (outside the clip volume, z > w). The triangles touching
a marker are then clipped, whatever the driver. The images do not change.

# 4. Clean-up (V7, decimation, packing)

- **V7:** `vertical.palette`, `vertical.path` and `vertical.scale` are declared but never read.
  Remove them. They duplicate `palette`, `path` and `scale` of the field. `--help` and the
  documentation lose three lines.
- **`opts_geom`:** `setup` uses a default `OptionsGeometry` instead of the grid options of the
  field. Pass `opts.geometry`, as the other field types do.
- **Decimation:** it drops about 29 % of the points. Keeping them all changes 126 pixels out of
  1.08 million. Replace `fracdx`/`skipmax` by the removal of near-duplicates: points closer than
  1 % of the local grid spacing. The walk of item 1 gives that spacing for free.
- **Packing:** values are packed into (0, 1] with `Nmax = 65536` on the CPU, and unpacked with
  `Nmax − 1` in the shader. The buffers are float. Store the normalised value directly, with
  missing values as a negative number. The images keep their values to 10⁻⁹.

The decimation is the only part that changes images, so it should be a separate commit with
updated references.

# 5. Model levels

**Problem.** `level.on` stops on `hybridPressure` and `hybrid` levels: their height depends on
the surface pressure and the temperature. Today the user must give a geopotential file per level
with `height.path`. Few model outputs have one.

**Solution.** Every GRIB2 hybrid field carries its vertical coordinate: the `pv` array, with the
coefficients `A` and `B` of all half levels. With a surface-pressure file
(`vertical.height.surface.path`, a new option), the pressure of half level `k` is
`A_k + B_k p_s`. Then:

- *Simple:* full-level pressure → standard atmosphere height, as `level.on` already does for
  pressure levels. This needs only `p_s`, and is accurate to about 1 % in the troposphere.
- *Exact:* integrate the hypsometric equation from the ground,
  `Δz = (R T_v / g) ln (p_{k+1/2} / p_{k−1/2})`, with the temperature files as `T_v`. This
  needs the temperature on all levels. When the plotted field is the temperature, that is
  the field itself.

FA files carry the same coefficients in their frame (`FrameGet`), and the FA names give the
level number (`S105`).

Start with the simple version: one new option, `pv` read in `Loader`, the pressure computed for
each point. This works for any field on model levels.

# 6. Plane projections (V3)

**Problem.** In plane projections, `scalePosition` moves vertices along the depth axis only. So
the wall collapses to a line of zero area, and nothing is drawn, without a message.

**Solution, in two steps.**

1. **Path on the map.** In plane projections, draw the section as a line (the path), coloured
   with the lowest level or a fixed colour, and write a message once. This is cheap: the points
   already exist, and the line goes through the same projection code as the coastlines.
2. **Panel (distance × height).** This is the usual cross-section display. It is a 2D view with:
   - distance along the section on the x axis (from the cumulated arc lengths, already known);
   - height on the y axis (from the heights of V2, in kilometres or in pressure);
   - its own axes and labels, in a viewport of its own (a corner of the window, or full screen
     with `--field[0].vertical.panel.on`).

   The panel needs no new interpolation. It is a new vertex shader that maps
   `(distance, height)` to the viewport, plus axes drawn with the existing string and line code.
   It also works in the 3D globe view, as an inset.

The panel is the only item that needs a decision: inset or separate view, axis units (km or hPa),
and whether it replaces the wall in plane projections.

# 7. Light (V9)

The wall is drawn without light, even with `--scene.light.on`. The normal of a wall is the
normal `n` of the plane of its section, not the radial normal used for the ground. Pass `n` per
section, as one more attribute or in a small uniform array. Then apply the same diffuse term as
`SCALAR`. Use `abs (dot (n, light))`, so that both faces of the wall are lit. Images without
light do not change.

# 8. Polar cap of Gaussian grids

The triangulation of a reduced Gaussian grid stops at the first latitude row. A section through
the pole therefore has a gap of the size of the grid spacing around it, and the
scan gives two pieces. Two ways out:

- close the cap in `GeometryGaussian` with a fan of triangles around a virtual pole point, whose
  value is the mean of the first row. This would also benefit `SCALAR` and the contours;
- in the vertical walk, bridge the cap: when the arc leaves the last row, continue from the
  triangle where it re-enters, without a marker.

The second is local to `FieldVertical`, and enough for sections.

# 9. Relief under the wall

With `geometry.height.on`, the ground under the wall is drawn with its own scale, unrelated to
the exaggeration of the wall. So the bottom of the wall does not sit on the relief. When the wall
uses heights in metres (`level.on` or `path`), the relief scale should be set from the same
exaggeration: `scale = exaggeration / R` per metre of orography. The simplest form is an option
`vertical.height.relief.on` that sets the scale of the relief field from the wall.

# Order of work

1. One small pull request: items 2, 3 and 4 without the decimation. No reference changes.
2. Item 1 (walk), with the decimation, then `cost.sh` and the 11 tests. References change slightly.
3. Item 5 (model levels, simple version), with a test on the FA model-level file of the test data.
4. Items 7, 8 and 9, as needed.
5. Item 6, after a decision on the panel.
