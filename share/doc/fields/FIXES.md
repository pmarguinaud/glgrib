---
title: "glgrib fields: fixes"
subtitle: "branch fields-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `FIELDS.pdf` that need no decision and that belong to this topic:
F5, F6, F8, F9, F10, and the code items of F11 that are not owned by another study (proposals
FP4 to FP8, FP9 in part). The problems shared with other studies are left to their owners, and
the three decisions (F2, F7, F12) are left to the maintainer.

`tools/check.sh` checks each fix (17 cases, all passing). It uses `tools/probe.cc`, with a new
case `scale`, and a few images.

| # | Status | How |
|---|------------|---------------------------------------------|
| F1 | fixed in loading-fixes | `missing` passed to the CONTOUR and vector loads (L9) |
| F2 | left: decision | options supported by some types only (FP10) |
| F3 | left for loading-fixes | slot checks (L1) |
| F4 | left for loading-fixes | missing value of diff and interpolation (L5) |
| F5 | fixed | missing points skipped, ties broken by index, at least one ring, one ring more |
| F6 | fixed | labels pushed in grid order |
| F7 | left: decision | what `Ctrl-S` and the preferences store and apply (FP11) |
| F8 | fixed | `goto` checks the buffer and skips missing points; cursor prints `missing`, 6 digits |
| F9 | fixed | VERTICAL uses `visible.on` and `opts.scale` |
| F10 | fixed | virtual palette range; 0 .. max speed for STREAM and PARTICLE |
| F11 | fixed in part | ISOFILL derives from `Field`; CONTOUR protects a constant height; `setScale` rescales the contour labels. Left: `fatal.on` (windows W7), "vector components" message (loading L9), interpolation rebuilds (animation A4) |
| F12 | left: decision | sign and title of a difference (FP12) |

# Changes

## F5: high and low labels

`hiloCount` and `setupHilo` (`src/glGrib/Field.cc`):

- **Missing points.** A missing centre (value equal to `meta[0].valmis`) is not labelled. A missing
  neighbour is crossed by the rings but not compared, so that a coast does not stop the search
  and an island is compared with the land beyond the sea.
- **Flat areas.** A neighbour equal to the centre with a smaller index counts as greater (for a
  high) or smaller (for a low). On a plateau, all points but one stop at the first ring: one label
  per plateau at most, and no blow-up of the cost.
- **Radius below the mesh.** `r = max (1, int (radius / mesh))`, and the rings explored are
  1 .. r (they were 1 .. r − 1: with r = 1 no neighbour was looked at, and every point was "H").
- The search for a low is skipped when the point is already a high (it was labelled "H" anyway).

| Case (probe) | master H / L, set-up | branch H / L, set-up |
|---|---|---|
| t224 temperature, radius 10° | 27 / 38, 0.39 s | 24 / 31, 0.10 s |
| same, values above 280 K missing | 52,104 / 21 (52,102 on missing points), 12.3 s | 36 / 18 (none on missing points), 0.08 s |
| t49 orography, radius 10° | 1,676 / 784 | 66 / 28 |
| t49 orography, radius 1° (mesh 2.8°) | 4,096 / 0 | 142 / 87 |
| t1198 orography, radius 10° | 36 / 34, 4.6 s | 36 / 32, 1.0 s |
| t1198 low cloud cover, radius 1° | 548,318 / 216,558, 27.8 s | 5,152 / 4,505, 0.96 s |

![High and low labels on master (top) and on the branch (bottom): values above 280 K missing, flat
sea of the t49 orography, radius 0.5° below the mesh.](fig/fix_hilo.png)

## F6: reproducible labels with collision

The threads now write the label of each point into an array (`0`, `H` or `L`); the labels are then
pushed in the order of the grid. Three runs with `hilo.radius 2.5 hilo.collision.on` give the same
image (they differed by 572 and 637 pixels).

## F8: `goto max` and the cursor

- `Shell::do_goto` returns when the buffer is not allocated (`no_value_pointer.on`: segmentation
  fault before), and searches the minimum or maximum among the points that are not missing:
  `goto max` on the SST goes to 22° S, 123° E instead of the missing point at 83.6° N, 330° E.
- `getPointerString` (`src/glGrib/Window.cc`) reads the buffers and the metadata of the field:
  a missing value prints `missing`, the others `%8.6g` (285.37 K prints `285.37`, not `285`). The
  cursor needs a window; this part is checked on the code only.

## F9: VERTICAL `visible` and scale

The private `_visible` and the `getScale` returning 1 are removed from `FieldVertical.h`: the
section follows `visible.on` (option, `H` and `Ctrl-F1..F10` keys) and is sorted by its scale.
`visible.off` now gives the image without the field.

## F10: palette range of STREAM and PARTICLE

`Field` gets two virtual methods, `getPaletteMinValue` and `getPaletteMaxValue`, used by
`setPaletteOptions`; by default they return the normed range as before. STREAM and PARTICLE
return 0 and the maximum speed, the range of their `setup`. After `set --field[0].palette...`
the palette goes from 0 to 29.896 on t224 (180 .. 182.466 before).

## F11: code

- `FieldIsoFill` derives from `Field` instead of `FieldPacked<8>`, which it did not use.
- `FieldContour`: a constant height field (`geometry.height.path`) gave 0 / 0 for the height of
  the lines, and no line was drawn; the height is now 0, as for a missing height (master: 23,523 pixels differ from the run without height; branch: 0).
- `Field::setScale` is virtual; `FieldContour` overrides it to rescale its labels with the lines
  (keys `G`, `Ctrl-G`), as `setup` does (`1.001 × scale`).

Not done here: catching `std::exception` and `fatal.on` (windows W7), the error message "Vector
components have different geometries" (loading L9), the rebuild of every field at every frame of an
interpolation (animation A4). Moving the relief of CONTOUR to the shared code of `FieldPacked`
and the 13 friend classes of `Field` are refactorings without a visible effect; they are left.

# Checks

`share/doc/fields/tools/check.sh`, run from the top of the tree after the build:

```
## F5 : high and low labels
ok     no label on missing points (values above 280 K missing)
ok     t49 orography, radius 10 : fewer than 100 H (was 1676)
ok     radius below the mesh : not every point is H (was 4096)
ok     low cloud cover t1198, radius 1 : set-up below 5 s (was 28 s)
## F6 : high and low labels with collision are reproducible
ok     runs 1 and 2 identical
ok     runs 1 and 3 identical
## F8 : goto max, cursor value
ok     goto max on the SST : not the missing point 83.6 N 330 E
ok     goto max with no_value_pointer.on : no crash
ok     cursor : 'missing' and %8.6g (code)
## F9 : VERTICAL visible and scale
ok     visible.off hides the section
ok     visible.off gives the image without field
ok     getScale returns opts.scale
## F10 : palette range of STREAM and PARTICLE after setPaletteOptions
ok     STREAM : 0 .. max speed
ok     PARTICLE : 0 .. max speed
## F11 : code
ok     FieldIsoFill derives from Field
ok     CONTOUR on a constant height : lines drawn
ok     setScale rescales the contour labels

0 failure(s)
```

# Render of the 207 tests

All 207 tests were rendered with the branch (`merge-tools/renderall.sh`) and compared with the
master render: no test failed (as on master; `shell_batch` writes no image on either side).

- 186 tests have identical frames. 20 differ by run-to-run noise only (MSAA of the Intel
  driver): the known noisy tests (`citylight`, `mpihalo`, `palette_values*`, `particle_stream`,
  `ptypefixed`, `ssmigeopoint*`, `stream_*`, `streammotion`) and `joachim`, `precipfixed`,
  `verticaltkelevel`, `z500t850` (1 to 15 pixels), `isofill_level`, `obstrackaircraft`,
  `precipeurope` (1 to 14 pixels, none left with `-fuzz 3%`).
- **`hilo`** (163 pixels, also with `-fuzz 3%`): two "L" labels less (north of Scandinavia and at
  the southern tip of Africa). The rings now go up to the radius (F5): these points have a smaller
  value in the last ring. No test uses missing values or flat areas with `hilo`.

![The `hilo` test on master and on the branch.](fig/fix_hilo_test.png)

# Reference images

One reference image updated: `share/doc/glgrib/samples/hilo/TEST_0000.png`.

# What is left

- **Decisions:** F2 (options supported by some types only: implement or warn, FP10), F7 (what
  `Ctrl-S` and the preferences store and apply, FP11), F12 (sign and title of a difference, FP12).
- **Other topics:** F1 (loading-fixes, L9), F3 (loading, L1), F4 (loading, L5), and in F11 the
  `fatal.on` abort (windows, W7), the "vector components" message (loading, L9) and the
  interpolation rebuilds (animation, A4).
- `goto max` and `goto min` still work for one-buffer fields only (not on the norm of a vector
  field).
