---
title: "glgrib map decorations: fixes"
subtitle: "branch decorations-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `DECORATIONS.pdf` that need no decision: D1 to D5, D7 to D9,
D12, D13, D15, D18, D19, D21, and the path and error part of D16 (proposals DP1 to DP9, DP11,
DP12, and DP10 in part). The decisions (D6, D10, D11, D14, D17, D20; proposals DP13 to DP18) are
left to the maintainer, and the BMP reader (reader part of D16) belongs to the OpenGL topic (O7).

`tools/check.sh` checks each fix (58 cases, all passing). It uses `tools/probe.cc`, updated to the
new code (map scale formula, grid labels, a new `labels` case), and a few images.

| # | Status | Before | After |
|---|---|---------------------------|---------------------------|
| D1 | fixed | no W/E ticks in `POLAR_SOUTH` and rotated views, ticks lost near a latitude maximum | ticks found whatever the direction |
| D2 | fixed | first and last 1/39 of each side and intervals at the limb without ticks | sides sampled every 2 pixels, corners included, limb found by bisection |
| D3 | fixed | `%s` crashes, `%40.30f` aborts, `%d` prints garbage | format checked when read (one conversion `e f g E F G a A`); labels of any length |
| D4 | fixed | N and S labels keep leading spaces | trimmed on the four sides |
| D5 | fixed | shell `set --ticks.labels.*` applied only after the view changes | applied at once |
| D6 | decision (DP13) | | |
| D7 | fixed | grid and frame at depth +0.005 in plane projections | depth from their scale, as every other layer |
| D8 | fixed | grid labels at radius 1 in `XYZ`, hidden by any field | at the grid scale |
| D9 | fixed | southernmost parallel without label | labelled |
| D10 | decision (DP14) | | |
| D11 | decision (DP15) | | |
| D12 | fixed | empty grid, division by zero in the shaders, ticks silently absent | ranges checked when the options are read |
| D13 | fixed | map scale +6 % in `XYZ` (×2.2 at `fov` 60), ×2 in `LATLON` at 60°N | horizontal scale at the centre of the view |
| D14 | decision (DP16) | | |
| D15 | fixed | domain frame 0.3 times too narrow in plane projections | requested width |
| D16 | part | missing or unreadable image aborts glgrib; path used as given | message `Cannot load image : ...`; path resolved with `Resolve`; the BMP reader is left to the OpenGL topic (O7) |
| D17 | decision (DP17) | | |
| D18 | fixed | `mapscale.color1/2`, `ticks.{N,S,W,E}.on`, `ticks.visible.on` without effect | honoured |
| D19 | fixed | texts without `x` or `y` dropped silently | message |
| D20 | decision (DP18) | | |
| D21 | fixed | dead uniforms and clamp, unchecked `meta[0]`, options lost when off | removed, checked, stored; the `Image` enum is kept for DP17 |

# Changes

## Ticks: exact search (D1, D2)

`Ticks::createStr` is rewritten. Each side is sampled every 2 pixels from one corner to the other,
corners included (it was 40 samples along the width, the first and last intervals skipped). The
latitude (W and E sides) or the longitude (N and S, unwrapped to the nearest turn) of each sample
comes from `View::getLatLonFromScreenCoords`, as before. For each pair of valid samples, the code
looks for the multiples of `dlat` (from -90, as before) or `dlon` between the smaller and the
larger value, whatever the direction, and refines each crossing by bisection (30 steps). A value
equal to the first sample of the pair belongs to the previous pair, so no tick is counted twice.
When one sample of a pair is off the Earth, the limb is found by bisection and the run of samples
ends (or starts) there. Pairs whose longitudes differ by more than 90° (a pole on the side) get no
tick.

The probe compares the ticks of the code with an exact search every 1/20 pixel. All the cases of
the report now give 0 missing and 0 extra ticks with a position error below 0.1 pixel:

| View (`--view.fov 10`, ticks every 5°) | W/E ticks expected | drawn before | drawn after |
|---|---|---|---|
| `POLAR_SOUTH`, lat -60 | 6 | 0 | 6 |
| `XYZ`, lat 50, `roll` 180 | 9 | 0 | 9 |
| `XYZ`, lat 85 | 5 | 3 | 5 |
| `LATLON` 400×400, all sides | 44 | 36 | 44 |
| `LATLON` 1600×300, W side | 11 | 7 | 11 |
| `XYZ` 1600×300, N side (limb) | 43 | 37 | 43 |

In `MERCATOR` with a window wider than the map, a tick can fall exactly on the edge of the map;
the probe does not sample there and reports it as extra, so `check.sh` counts only missing ticks
in that case.

![Ticks every 5° (yellow labels), before and after: `POLAR_SOUTH` at -60° and `XYZ` with `roll` 180 now have their W and E labels.](fig/fix-ticks.png)

![`LATLON`, 800×200 window: the labels near the corners and on the short sides are back.](fig/fix-ticks-corners.png)

## Tick label format (D3, D4)

`ticks.labels.format` is now an `OptionNumberFormat`, the type that the palette fixes introduced for
`colorbar.format` (same class and check, copied as they are so that both branches merge
cleanly). The check accepts exactly one conversion among `e f g E F G a A` with flags, width and
precision, and `%%` anywhere; `%s`, `%d`, `%n`, two conversions or none stop glgrib with a message
when the options are read. Labels are printed with `snprintf` into a buffer sized by a first call,
so `%+.30f` gives 30 decimals. Leading spaces are trimmed on the four sides (only E and W were).

## Shell changes of the ticks (D5)

`Ticks::operator=` did nothing when the source was not ready, so `glGrib::clear` left the ticks
as they were, and `reSize` returned early because the view had not changed. A non-ready source
now resets the object (not ready, options copied, size 0, labels and ticks cleared): the next
`reSize` rebuilds everything. `set --ticks.labels.format %+08.3f` changes the labels at once.

## Depth of the grid and the domain frame (D7, D15)

`GRID.vs` and `FRAME.vs` call `scalePosition` in plane projections, like every other layer: the
depth is `scale - 1` (`grid.scale`, and `1.001 ×` the field scale for the frame) instead of 0.005.
With the default grid scale 1.005 the depth of the grid does not change. `FRAME.vs` no longer
multiplies the band width by 0.3: `frame.width 10` now gives 11 pixels in `XYZ`, 10 in `LATLON`
and 9 in `POLAR_NORTH` (11, 3 and 3 before).

## Grid labels (D8, D9)

`Grid::setup` and `Grid::setScaleOptions` give the labels the scale of the grid, as the contour
labels do: in `XYZ` the labels are no longer hidden by a field. The labels of the parallels are
made for `i = 1 .. resolution-1`, the same lines as `GRID.vs`.

![Left pair: AROME frame (10 pixels, red and white) of a field at scale 1.01 in `LATLON`, hidden before. Right pair: `XYZ`, grid at scale 1.05 with red labels over a cloud field at 1.03; the labels were hidden before.](fig/fix-depth.png)

## Option checks (D12, D19)

Ranges: `grid.resolution` 2 to 1800, `grid.points` 2 to 100000, `grid.interval` 1 to 1800,
`grid.dash_length` 0.001 to 360, `ticks.*.dlon` 0.001 to 360, `ticks.*.dlat` 0.001 to 180. A
value outside stops glgrib with the usual message (`Option --grid.resolution : '0' is not a valid
INTEGER (accepted values : 2 to 1800)`). `Scene::setTextOptions` prints a message when a string
has no `x` or `y`: `Option scene.text : 3 strings, but 2 x and 2 y values; string 'THREE' and the
next ones not drawn`. A missing alignment still means `C`, as documented.

## Map scale (D13, D18)

`Mapscale::distPerHeight` (new, static, used by the probe) measures the arc between two points 5
pixels left and right of the centre of the view, in double precision, and scales it to one
window height. When the centre is off the window it falls back to the previous formula. The
ratio to the horizontal scale at the centre is now 1.00 in the six cases of the report (it was
1.06, 1.18, 2.17, 2.00, 1.00, 1.00). `Mapscale::render` passes `color1` and `color2` to the
shader: the default grey is now 80 (the option) instead of 77 (the shader default).

![Map scale moved to the centre of a `LATLON` view at 60°N, colours yellow and blue, grid every 10° (556 km between meridians). Before: "2000 km" on 1000 km, white and grey. After: "1000 km" over 18° of longitude, in the requested colours.](fig/fix-mapscale.png)

## Ticks sides and visibility (D18)

`Ticks::reSize` skips a side whose `on` is off; `Ticks::render` draws nothing when
`ticks.visible.on` is off (the image is then the one without ticks).

## Image path and errors (D16, part)

`Image::setup` resolves `scene.image.path` with `Resolve` (current directory, `~/.glGribrc`, then
the installation), like the landscape and the fonts: `--scene.image.path testdata/image/B.bmp` now
works from any directory. An exception from the reader is caught and printed
(`Cannot load image : Cannot open BMP file : /nonexistent.bmp`); glgrib goes on without the image
and exits with status 0, as for a missing field. The reader itself (row padding, depth,
orientation, signature, the missing `throw`) is left to the OpenGL topic (O7): an odd-width image
is still garbled, and a PNG given as BMP now prints `Cannot load image : std::bad_alloc` instead
of aborting.

## Clean-up (D21)

- `GRID.vs`, `FRAME.vs`: unused `do_alpha` removed; `GRID.fs`: unused `frag_resolution` removed
  (and its `set` in `Grid.cc`).
- `Ticks.cc`: the clamp of `lines.kind` removed (the option accepts only 0 and 1);
  `numberOfTicks` initialised.
- `Scene::updateDate` checks `meta.size ()` before reading `meta[0]`.
- `Grid::setup`, `Mapscale::setup` and `Image::setup` store the options before returning when
  `on` is off: `get --grid.color` gives back the value set.
- Left: the unused `align_t` enum and `str2align` of `Image.h`, which DP17 (b) would use; the
  default tick format `%+06.2f` (DP14 mentions a new default).

# Checks

`tools/check.sh`, run from the top of the tree after the build, prints one line per case and the
number of failures: 58 cases, 0 failures. Per problem: D1 5 (probe), D2 4 (probe), D3 10
(rejected and accepted formats, 30 decimals), D4 1, D5 1 (shell snapshots), D7 2 (images), D8 1,
D9 3, D12 8, D13 6 (probe), D15 3 (frame width in pixels), D16 4, D18 5, D19 1, D21 5 (code and
shell `get`). `tools/run.sh` (the reproduction script of the report) now shows the fixed
behaviour for every case except the BMP reader.

# Render comparison

All 207 tests rendered with the branch (`renderall.sh`), compared with the master render
`merge-render/options-fixes`: no test failed (none failed on master either; `shell_batch` writes
no frame in both).

- **Changed by the fixes** (beyond `-fuzz 3%`):
  - `tickslabels`: ticks near the corners are added (D2), for instance `-20` at the bottom left
    and `30` at the bottom right (1351 pixels with fuzz);
  - `grid_labels`, `shading`: grid labels at the grid scale 1.005 instead of 1 (D8), so they move
    slightly outwards; the new southernmost label (D9, -70°) is not visible in either view (on
    the limb in `grid_labels`, behind it in `shading`) (2783 and 4593 pixels);
  - `mapscale`: bar 6 % longer for the same "2000 km" label (D13), grey 80 instead of 77 (D18)
    (384 pixels).
- **Noise** (the known MSAA noise of the Intel driver): `citylight`, `mpihalo`, `particle_stream`,
  `streammotion`, `palette_values*`, `ptypefixed`, `ssmigeopoint*`, `stream_*`, and 1 to 8 pixels
  in `glob025verticaltke`, `isofill_level`, `joachim`, `obstrackbuoy`, `verticaltkelevel`,
  `precipeurope`, `precipfixed`. `precipeurope` and `precipfixed` have grid labels, but in views
  where the labels stay in front of the field; 1 pixel each.

No test has a domain frame, a non-default grid scale in a plane projection, or ticks in a polar
view, so D7 and D15 change no reference image.

# Reference images updated

4 tests: `grid_labels`, `mapscale`, `shading`, `tickslabels` (`share/doc/glgrib/samples/<test>/TEST_0000.png`,
from the branch render).

# What is left

- Decisions: D6 (DP13, labels on kind 0 ticks), D10 (DP14, grid spacing in degrees and label
  format), D11 (DP15, upside-down labels in polar projections), D14 (DP16, where the map scale is
  valid), D17 (DP17, `scene.image.align`), D20 (DP18, positioning of the overlays).
- OpenGL topic (O7): the BMP reader part of D16.
