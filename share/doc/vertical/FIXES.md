---
title: "glgrib vertical sections: the remaining issues"
subtitle: "Issues 2 to 9 of NEXT.md, branch vertical-heights"
date: 2026-12-07
---

# Summary

`NEXT.md` listed nine issues. Issue 1, the walk along the arcs, is described in `WALK.md`. This
report covers the other eight, solved on the same branch:

| # | Issue | Change | Test | Images of existing tests |
|---|---|---|---|---|
| 2 | A single level draws nothing | A ribbon: the level from the ground to `height.top` | `verticalsingle` | unchanged |
| 3 | Separators leave `gl_Position` unset | Quads next to a separator are put outside the clip volume | all tests | unchanged |
| 4 | Unused options; thinning; packing; default grid options | Removed; near-duplicates only; values stored directly; `opts.geometry` | all tests | 0 to 0.4 % of pixels |
| 5 | Model levels need `height.path` | Heights from the hybrid coefficients (`pv`); option `height.surface.path` | `verticalhybrid` | unchanged |
| 6 | Nothing drawn in plane projections, but computed | Vertical fields are not drawn in plane projections, without a message | `verticalplane` | unchanged |
| 7 | Light ignored | The normal of the wall, turned towards the light | `verticallight` | unchanged |
| 8 | Gap at the polar caps of Gaussian grids | The caps are bridged; end points in a cap take the nearest values | `verticalcap` | unchanged |
| 9 | Relief under the wall at another scale | `geometry.height` of the vertical field: the wall stands on the relief | `verticalrelief` | unchanged |

The walk also gets two improvements, explained under issue 8:

- it now finds exactly where a section enters a limited-area domain;
- holes smaller than one grid cell no longer split a section.

So the three limits listed at the end of `WALK.md` are gone. The run time is unchanged: 0.48 s
for 32 sections on T1798, against 0.46 s in `WALK.md` and 0.45 s for the field alone.

# 2. Single level

With one file there are `Nz − 1 = 0` quads, so nothing was drawn. The single level is now
duplicated: the wall becomes a ribbon of uniform colour along the vertical, from the ground to
`height.top` (or `height.uniform.dz`). This shows a surface field along a path. Height options do
not apply to a single level.

![verticalsingle: 850 hPa temperature.](fig/fixes/single.png)

The other half of V4, a section dropped without a message, was solved by the walk. Only
identical or antipodal end points are refused, with a warning.

# 3. Separators

Pieces of a section are separated by a column with latitude 2π. `VERTICAL.vs` flagged these
vertices as missing but left `gl_Position` unset, so the result depended on the driver. A quad
whose column `i` or `i + 1` is a separator now has its four vertices at `(0, 0, 2, 1)`, outside the
clip volume. Nothing of it is drawn, whatever the driver.

A first version moved only the separator vertex. It left slivers: a triangle with two valid
vertices and one outside the clip volume is cut, not removed.

# 4. Clean-up

- **Options removed:** `vertical.palette`, `vertical.path`, `vertical.scale`, `vertical.contour.fracdx`
  and `vertical.contour.skipmax`. The first three were never read. The last two drove the thinning,
  which is replaced. No test used them.
- **Grid options:** `setup` loaded the grid with default `OptionsGeometry`. It now uses the field's
  `geometry` options, as the other field types do. This is also where the relief of issue 9 comes from.
- **Thinning:** a point was kept only if it was farther from the previous point than 0.4 times the
  previous gap, and at most three points in a row were dropped. About 30 % of the points were lost:
  12,854 points are kept now against 8,936 on `glob025verticaltke`. Now a point is dropped only if it
  is closer to the previous point than 1 % of the grid edge it lies on. That happens when the arc
  passes through a grid vertex, or in rough mode.
- **Values:**
  - *Before:* values were packed into (0, 1] on 65,536 levels on the CPU, then unpacked in the
    shader with 65,535 levels. Missing values were 0.
  - *Now:* values are normalised to [0, 1] and missing values are −1. The shader packs them with
    the same number of levels that `enlightFragment` uses to unpack them.

  Interpolating two values both equal to the minimum can give slightly less than the minimum, in
  floating point. So normalised values are clamped to [0, 1], and a value is missing only below
  −0.5. A first version that tested `< 0` hid a few cells of the TKE walls.

These changes move pixels in the existing tests. The references are updated:

| Test | Pixels | Differ | By more than 30 |
|---|---:|---:|---:|
| `glob025verticaltke` | 960,000 | 2,527 | 1,490 |
| `tempvertical1` | 960,000 | 4,074 | 3 |
| `tempvertical2` | 640,000 | 1,575 | 2 |
| `tempvertical3` | 640,000 | 926 | 56 |
| `tempvertical4` | 960,000 | 2 | 0 |
| `wirevertical` | 640,000 | 1,715 | 1,470 |
| `roughvertical` | 640,000 | 0 | 0 |
| `verticallevel` | 960,000 | 227 | 1 |
| `verticalgeopotential` | 960,000 | 273 | 0 |
| `verticalground` | 960,000 | 1,276 | 1 |
| `verticaltkelevel` | 960,000 | 881 | 459 |
| `verticalshort` | 640,000 | 0 | 0 |

Small differences, under 30 levels, come from the exact unpacking. Larger ones come from the
points that are no longer dropped:

- on the spiky TKE walls, more cells are visible;
- in `wirevertical`, the extra columns show up as extra lines.

# 5. Model levels

Hybrid levels carry their vertical coordinate: the `pv` array of GRIB, with the coefficients `A`
(Pa) and `B` of all half levels. `Loader` now reads it into `FieldMetadata::pv`. FA articles are
GRIB messages, so the same key works for them.

With `height.level.on`, the pressure of model level `L` is the mean of its two half levels:
`p = ½ (A_{L−1} + B_{L−1} p_s + A_L + B_L p_s)`. Its height is the standard-atmosphere height of `p`,
as for pressure levels. The surface pressure `p_s` is:

- **not given:** the standard 1013.25 hPa. Each level gets one height. For example, model level 32
  of the 105-level ARPEGE file is at 14,961 m, and level 9 of the 137-level ECMWF file at about
  58 km.
- **`--field[0].vertical.height.surface.path`, a new option:** the surface pressure in Pa, or its
  logarithm (recognised by values under 100). The heights then vary along the section. The ground
  is the standard-atmosphere height of `p_s`. The `surface` level stands on it, and
  `heightAboveGround` levels are measured from it. Levels below the ground are hidden: for
  example, a pressure level whose pressure exceeds `p_s`.

The test data have no surface pressure on the grid of a model-level file. In `verticalhybrid`, the
pressure 20 m above the ground (`glob025/sfc_20_pres.grib2`) stands in for it. The test mixes three
level types on the 0.25° grid: 20 m above the ground, 950 hPa and model level 32. Across the Andes
at 20° S, 950 hPa is below the ground, so that part of the wall is hidden. The thin cut on the
right is a valley where the same happens.

![verticalhybrid, exaggeration 100. Left: standard surface pressure, one height per level. Right: with the surface pressure.](fig/fixes/hybrid.png)

The exact version, integrating the hypsometric equation with the temperature of all levels, is
not done. The standard-atmosphere height of a pressure is within about 1 % in the troposphere.

# 6. Plane projections

`render` returns at once when the view is a plane projection, without a message. Before, the
wall was computed and drawn as a line of zero area. The image does not change: `verticalplane`
is identical to master.

# 7. Light

With `--scene.light.on`, the wall is lit. The normal of a quad is the normal of the plane through
its two columns, computed in `VERTICAL.vs` from their positions: no new buffer is needed. The
fragment shader turns it towards the light, so both faces of the wall are lit as the same face.
Then it applies the same diffuse term as `SCALAR`. Images without light do not change.

![verticallight: four pressure levels, light from 30° W, 30° N.](fig/fixes/light.png)

# 8. Polar caps, domain entries, small holes

- **Gaussian polar caps:** the triangulation of a Gaussian grid stops at the first and last rows.
  On Gaussian grids, the walk now joins the point where the arc leaves the last row to the point
  where it re-enters, without a separator. An end point inside a cap takes its value from the
  nearest triangle: barycentric weights with the negative ones set to 0. On stretched grids, the
  cap opposite the pole of stretching is wide: 20° on `t31c2.4`.

  ![verticalcap: a section across the wide cap of t31c2.4.](fig/fixes/cap.png)

- **Domain entries:** where the arc enters the domain used to be searched by sampling the arc
  every half grid cell, so a corner cut by less than that could be missed. `setup` now lists the
  triangles that have an edge on the boundary of the domain, using `triangleIsEdge` as a
  prefilter. The entry is the first crossing of the arc with one of those edges: exact, and found
  in one pass over the boundary.
- **Small holes:** a section that starts exactly at the pole of the 0.25° lat/lon grid was split
  50 m from the pole, because the points of the pole row coincide. Holes smaller than one grid cell
  (2 h) are now bridged on every grid. This also covers a limited-area corner cut by less than a
  cell.

The stress test of `WALK.md` (`tools/walk_stress.py`) counts the separators inside each section:

| Grid | Sections | End points (WALK) | End points (now) | Sections with a separator inside |
|---|---:|---:|---:|---:|
| `glob025` | 200 | 400 | 400 | 0 |
| `t479` | 200 | 400 | 400 | 0 |
| `t31c2.4` | 200 | 396 | 400 | 0 |
| `aro2.5` | 200 | 305 | 305 | 0 |
| short sections | 100 | 200 | 200 | 0 |

`aro2.5` lacks end points by design: some sections start or end outside the limited-area
domain. No point goes backwards along an arc.

# 9. Relief

`geometry.height.on` on the vertical field, with `geometry.height.path` and
`geometry.height.scale`, makes the wall stand on the relief. These are the same options that
draw the relief of a `SCALAR` field: `scale × (h − h_min) / (h_max − h_min)` Earth radii.

- **Heights in Earth radii** (uniform, constant list, single level): the levels are stacked on
  the relief.
- **Heights in metres** (`level.on`, `path`): the exaggeration is taken from the relief,
  `scale × R / (h_max − h_min)`, measured from `h_min`. The wall then has the same vertical scale
  as the relief, and `height.exaggeration` is ignored. `heightAboveGround` and `surface` levels
  stand on the relief, and the levels below it are hidden.

The relief is in metres when its unit says so (`m`, `gpm`), or divided by *g* for geopotential.
Otherwise `height.factor` is used if given, else metres are assumed. The orography file of the
test data has no unit.

![verticalrelief: the T1798 orography, scale 0.03, and a ribbon across the Alps.](fig/fixes/relief.png)

# Options

| Option (`--field[0].…`) | Change |
|---|---|
| `vertical.palette`, `vertical.path`, `vertical.scale` | removed (never read) |
| `vertical.contour.fracdx`, `vertical.contour.skipmax` | removed (thinning replaced) |
| `vertical.height.surface.path` | new: surface pressure, for model levels |
| `geometry.height.on`, `.path`, `.scale` | now used by vertical fields: the wall stands on the relief |

# Files

| File | Change |
|---|---|
| `include/glGrib/FieldMetadata.h`, `src/glGrib/Loader.cc` | `pv` read with each field |
| `include/glGrib/Options.h` | options removed and added |
| `src/glGrib/FieldVertical.cc` | hybrid levels; plane projections; light; walk entries, small holes and caps; thinning; ribbon; surface pressure; relief; values |
| `src/glGrib/shaders/src/VERTICAL.vs`, `VERTICAL.fs` | separators; normal of the wall; unpacking |
| `scripts/runtest.pl` | tests `verticalsingle`, `verticalplane`, `verticallight`, `verticalhybrid`, `verticalrelief`, `verticalcap` |

The other test cases do not change. `fa`, `oldarpege`, `t1798_3l`, `aro`, `background` and
`palette_values_grad` give the same image as the previous build, apart from the run-to-run noise
of the last one, a few pixels.

# Limits

- Model-level heights come from the standard atmosphere, not from the temperature.
- The test data have no surface pressure or orography on the grid of a model-level file. The
  tests use stand-ins: the pressure 20 m above the ground, and the T1798 orography with a
  single-level ribbon.
- A level below the ground hides the quads above and below it, as `ground.path` does. The wall
  starts again at the next level above the ground.

# Reproducing

From the top of the tree, with the previous build in `OLD`:

```
tools/walk_stress.py OUT                       # stress test (needs vertical.debug.on output)
AUTO=1 NAME=verticalcap perl scripts/runtest.pl  # one of the new tests, image in test.run
tools/compare_fixes.py OLD_DIR NEW_DIR fig/fixes # figures (see the header of the script)
```
