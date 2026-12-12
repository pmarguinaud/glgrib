---
title: "glgrib projections: fix of F1 (three passes in LATLON and MERCATOR)"
date: 2026-12-12
---

This report describes the fix of F1 of the projection study (`PROJECTION.pdf`), on branch
`projection-fixes` (from master `ed37a516`). Pictures come from `tools/run.sh passes`, timings from
`tools/bench.sh` and `tools/f1_bench.py`.

# Summary

`LATLON` and `MERCATOR` drew every object three times, whatever the view. Now each of the three passes runs
only if its band of the map is in the window. Usually that is a single pass, so a regional view costs what it
costs in `POLAR_NORTH`:

| Case (frame time, median of 3 runs) | Before | After |
|---|---|---|
| T1798 field, Europe | 26.7 ms | 15.7 ms |
| T1798 field, off-centre map (pass 1 only) | 26.7 ms | 14.6 ms |
| High-resolution land, Europe | 21.5 ms | 12.9 ms |
| High-resolution land, world (3 passes needed) | 18.5 ms | 18.1 ms |

Skipping passes alone lost parts of labels and points near the boundaries of the bands. So labels and
points are now clipped vertex by vertex, as arrows already were. With this, all 21 plane-projection tests give their
reference images, 20 of them pixel for pixel. The remaining differences (0.02 % of one test, and up to 0.3 % of
the check scenes) are overlapping labels or points that are now drawn in another order.

# Where F1 came from

The three passes were introduced by `e2d9c846` (2026-12-01, PR #16, `map2d`), which replaced the old date
line workarounds. Each pass draws one band of X, with the cut of the map elsewhere:

| Pass | Band drawn | Cut |
|---|---|---|
| 0 | [−π/2, π/2] | at ±π |
| 1 | [π/2, π] | at 0 |
| 2 | [−π, −π/2] (computed in [π, 3π/2], shifted by −2π) | at 0 |

`Scene::render` ran the three passes for every object, every frame. Since the centre of the view is at X = 0,
a window less than 180° wide only shows band 0: passes 1 and 2 ran every vertex shader again for nothing.

# The fix

## 1. Skip the passes whose band is not in the window

- `View::calcMVPPlane` inverts the 2D affine transform at the four corners of the window. The window is
  [−1, 1] in normalized device units, and is shifted when `view.center` is off. The result is the range of X
  that the window shows, `[xminWindow, xmaxWindow]`. Roll is taken into account, and so is an off-centre map
  (`view.meridian`).
- `View::isPassNeeded (p)` compares this range with the band of the pass: pass 0 if the range meets
  [−π/2, π/2], pass 1 if it goes beyond π/2, pass 2 if it goes below −π/2.
- `Scene::render` skips the passes that are not needed.

This is finer than the prototype of the study (one pass or three): a map centred on 150°E with a fixed central
meridian at 0° needs pass 1 only, and a wide window that is not centred needs passes 0 and 2.

## 2. Clip labels and points vertex by vertex

With step 1 alone, 599 pixels of the "just under 180°" view were lost: labels at the edges of the window.
A label is a set of quads offset in screen space from one anchor point, and its clip distances were computed
at the anchor. A label anchored just beyond π/2 belonged to pass 1 as a whole, even when its letters reached
back into the window. Skipping pass 1 lost it:

![End of the window at 88°E: master, pass skipping alone, and final](fig/f1_labels.png)

Arrows did not have this problem, because each of their vertices is projected on its own (V6 of the vector
fixes). Points of `SCALAR_POINTS` are offset on the sphere before projection, so they were fine as well. Labels
(`FONT.vs`) and geographic points (`POINTS.vs`, cities and geopoints) are now treated the same way:

- `compMapPos` keeps the X of the anchor (`proj_X`).
- The new uniform `proj_ndc2map` converts a screen offset to an offset in X; `View` computes it from the
  same affine transform.
- `clipAtOffset (offset)` recomputes the clip distances at the vertex: X = anchor X + offset. A label crossing
  π/2 is then drawn in two exact pieces, one by each pass, and a pass outside the window is not needed for it.
- At the edge of the map (X = ±π) the old rule is kept. A label hanging over the edge stays whole, as before,
  instead of being cut and continued on the other side of the map.

Changed files: `View.h`, `View.cc`, `Scene.cc`, `Program.h` (a `vec2` uniform setter),
`shaders/include/projection.h`, `FONT.vs`, `POINTS.vs`; about 70 lines.

# Checks

## Scenes at the edges of the rule

18 scenes with many kinds of objects: the 1000 hPa temperature, Z500 contours, wind arrows, coastlines,
borders, the grid with its labels, and cities with their labels. Four more scenes have land polygons. The
scenes test each case of the rule:

- a single pass: Europe, the date line, a window just under 180°;
- pass 1 alone and pass 2 alone (off-centre maps);
- passes 0 and 2 (a wide window that is not centred);
- all three passes: a window just over 180°, world maps, roll, `MERCATOR`, the Schmidt zoom, a rotated frame.

The polar scene checks that polar projections are not affected. The caption gives the passes used (read from
a temporary print) and the number of pixels that differ from master:

![Check scenes: passes used and pixels that differ from master](fig/f1_scenes.png)

Eight scenes are identical. In `off_east`, 4 pixels differ because of rounding: the clip distances are
recomputed at each vertex, and the same 4 pixels differ when the new code runs with the old rule. In the 9 others,
every differing pixel lies within 32 pixels (the length of a label) of X = ±π/2, and none near the edge of the
map. These are labels or points that cross π/2: they are now
drawn in two pieces by two passes, so where they overlap another label or point, the one drawn on top can
change. Nothing is missing: city labels alone over the world are identical to master. For example, grid
labels on the equator that overlap:

![Overlapping grid labels on the equator at −90°: the label on top changes](fig/f1_order.png){width=60%}

## Test suite

The 21 tests of `scripts/runtest.pl` that use `LATLON`, `MERCATOR` or `POLAR_NORTH`:

- 20 give their reference images pixel for pixel.
- `ssmigeopointlatlon` (geopoints over the world) differs on 0.02 % of the pixels. With the old behaviour
  it matches its reference. All differing pixels lie in two columns at X = ±π/2. They are overlapping points
  that are now drawn in another order, and cannot be told apart by eye.

## Timings

`tools/bench.sh`, offscreen 100×100, (61 frames − 1 frame) / 60, best of 3 runs; each case was measured
3 times, alternating the old and the new behaviour. This machine switches between two speeds from one
run to the next (the same one-pass scene takes about 14 or about 20 ms, in `POLAR_NORTH` too), hence the
ranges:

![Frame time before and after](fig/f1_bench.png)

| Case | Before | After |
|---|---|---|
| T1798 field, Europe, `LATLON` | 26.6–27.1 ms | 14.5–19.8 ms |
| T1798 field, Europe, `MERCATOR` (1 run) | 27.1 ms | 13.6 ms |
| T1798 field, off-centre map | 26.6–27.4 ms | 13.9–19.9 ms |
| High-resolution land, Europe, `LATLON` | 18.6–22.1 ms | 11.7–12.9 ms |
| High-resolution land, Europe, `MERCATOR` (1 run) | 17.6 ms | 14.1 ms |
| Empty scene (landscape only) (1 run) | 8.4 ms | 5.3 ms |
| T1798 field, world (3 passes needed) (1 run) | 27.2 ms | 26.8 ms |
| High-resolution land, world (3 passes needed) | 17.2–20.4 ms | 18.1–19.0 ms |
| Same T1798 field in `POLAR_NORTH`, for reference | 14.1–21.0 ms | 15.6–20.2 ms |

Regional views lose 40 to 45 % of their frame time and cost the same as in `POLAR_NORTH`. World views,
which need the three passes, do not change: computing the clip distances per vertex for labels and points
costs nothing measurable.
