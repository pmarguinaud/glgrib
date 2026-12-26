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
The decisions DP13 to DP17, taken since, are implemented: see the last section.

`tools/check.sh` checks each fix (58 cases, all passing). It uses `tools/probe.cc`, updated to the
new code (map scale formula, grid labels, a new `labels` case), and a few images.

| # | Status | Before | After |
|---|---|---------------------------|---------------------------|
| D1 | fixed | no W/E ticks in `POLAR_SOUTH` and rotated views, ticks lost near a latitude maximum | ticks found whatever the direction |
| D2 | fixed | first and last 1/39 of each side and intervals at the limb without ticks | sides sampled every 2 pixels, corners included, limb found by bisection |
| D3 | fixed | `%s` crashes, `%40.30f` aborts, `%d` prints garbage | format checked when read (one conversion `e f g E F G a A`); labels of any length |
| D4 | fixed | N and S labels keep leading spaces | trimmed on the four sides |
| D5 | fixed | shell `set --ticks.labels.*` applied only after the view changes | applied at once |
| D6 | decided (DP13) | labels under the kind 0 marks | labels beyond the marks (last section) |
| D7 | fixed | grid and frame at depth +0.005 in plane projections | depth from their scale, as every other layer |
| D8 | fixed | grid labels at radius 1 in `XYZ`, hidden by any field | at the grid scale |
| D9 | fixed | southernmost parallel without label | labelled |
| D10 | decided (DP14) | spacing as a number of bands, fixed label format | `grid.dlat`, `grid.dlon`, `grid.labels.format`, `grid.labels.nswe.on` (last section) |
| D11 | decided (DP15) | labels upside down in polar views | turned by 180° when needed (last section) |
| D12 | fixed | empty grid, division by zero in the shaders, ticks silently absent | ranges checked when the options are read |
| D13 | fixed | map scale +6 % in `XYZ` (×2.2 at `fov` 60), ×2 in `LATLON` at 60°N | horizontal scale at the centre of the view |
| D14 | decided (DP16) | point where the scale is valid not said | latitude of the centre in the label (last section) |
| D15 | fixed | domain frame 0.3 times too narrow in plane projections | requested width |
| D16 | part | missing or unreadable image aborts glgrib; path used as given | message `Cannot load image : ...`; path resolved with `Resolve`; the BMP reader is left to the OpenGL topic (O7) |
| D17 | decided (DP17) | `scene.image.align` without effect | aspect ratio kept, picture aligned (last section) |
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

- Decisions: none pending. D6, D10, D11, D14 and D17 were decided on 2026-12-25 and are
  implemented (DP13 to DP17, last section). D20 (DP18, positioning of the overlays) was decided too
  and is implemented on `animation-fixes`, where the date options are (`--scene.date.side`,
  `--scene.title.side`).
- Later, as answered by the maintainer: the 20° default grid (DP14 c), which needs new references
  for the 68 grid tests.
- OpenGL topic (O7): the BMP reader part of D16 (odd widths), fixed on `opengl-fixes`.

# Decisions DP13–DP17

The maintainer took the decisions DP13 to DP17 on 2026-12-25 (`share/doc/decisions`); they are
implemented on this branch, one commit per decision. DP18 (positioning of the overlays, D20) is
done on the animation branch.

| Decision | Problem | Implemented | Options |
|----|----|--------------------|------------|
| DP13 (b) | D6 | tick labels offset by `ticks.lines.length` beyond the marks when `ticks.lines.on` and kind 0; kind 1 unchanged | — |
| DP14 (b) | D10 | grid lines at the multiples of a spacing in degrees, label format, N/S/E/W; defaults unchanged; default tick format `%.0f` | `grid.dlat`, `grid.dlon`, `grid.labels.format`, `grid.labels.nswe.on` |
| DP15 (b) | D11 | 3D labels of polar projections tangent, turned by 180° when upside down | — |
| DP16 (c) | D14 | map scale valid at the centre of the view; outside `XYZ` the label gives its latitude | — |
| DP17 (b) | D17 | `scene.image.align` keeps the aspect ratio inside the box and aligns the picture; empty: stretched | `scene.image.align` (meaning) |

## DP13: tick labels beyond the marks (D6)

`Ticks::labelOffset` gives, per side, the offset of the labels: `lines.length` towards the
inside of the window (down on the N side, up on S, right on W, left on E) when `lines.on` and
`lines.kind` is 0, nothing otherwise. `Ticks::reSize` applies it to the labels only, the marks
stay on the edge. `tickslabels` (kind 1) does not change.

![Kind 0 ticks with labels, LATLON, 600 × 600 (top left corner, ×2): the labels are below and beside the marks](fig/dp13-ticks.png){width=50%}

## DP14: grid spacing in degrees, label format, N/S/E/W (D10)

- `grid.dlat`, `grid.dlon` (degrees, 0 to 90 and 0 to 180; 0 by default): parallels at the
  multiples of `dlat` (poles excluded), meridians at the multiples of `dlon` in [-180, 180), so
  the equator and Greenwich are always drawn. 0 keeps `grid.resolution` for that direction, so
  `--grid.dlat 10` alone keeps the meridians of `resolution`. In `GRID.vs` the line index `k`
  gives the latitude `k * dlat`; the dash pattern keeps every `interval`-th line solid, counted from
  the equator and from Greenwich (`|k| % interval`). `Grid::parallels` and `Grid::meridians` list
  the lines (same values for the labels and the probe).
- `grid.labels.format`: `printf` format of the labels, checked as the tick format; default
  `%+4.0f`, the former fixed format (leading spaces kept, as before, so the default labels are
  unchanged).
- `grid.labels.nswe.on`: absolute value followed by N/S/E/W; the sign and the leading spaces of the
  formatted value are dropped; no letter at 0 (equator, Greenwich) nor at 180°.
- The default tick label format is now `%.0f` (was `%+06.2f`): `-40`, `0`, `20`. No test uses
  the default (`tickslabels` sets its own format).

Choice: with `dlon` not dividing 360 the multiples are taken in [-180, 180) (`--grid.dlon 7`
draws -175 … 175), not from 0 to 360.

![grid.dlat 15, grid.dlon 30, grid.labels.nswe.on, grid.labels.format %.0f (left); LATLON, grid.dlat 10, grid.dlon 7 (right)](fig/dp14-grid.png)

## DP15: labels in polar projections (D11)

In `FONT.vs`, after the angle of a 3D label is made tangent to its parallel (POLAR_NORTH,
POLAR_SOUTH), it is turned by 180° when `cos (A) < 0`, i.e. for angles between 90° and 270°. The
rule is in the shared font shader: grid, city and contour labels. In the polar tests of the
suite (`z500t850`, `precipeurope`, `precipfixed`, `z500europe`), all the labels are already
upright (below the pole in `POLAR_NORTH`), so no reference image changes.

![Grid labels, POLAR_SOUTH lat -70 (left; compare with fig/grid-labels.png of the report) and POLAR_NORTH lat 70 (right), fov 40](fig/dp15-polar.png)

## DP16: map scale with the latitude (D14)

The scale is computed at the centre of the view (D13). In plane projections (`View::isPlane`) the
label adds the latitude of the centre, rounded to the degree: `1000 km at 60°N`, `at 46°S`,
`at 0°` (no letter at the equator). The label holds 24 characters (was 15). In `XYZ` the label is
unchanged (`mapscale` identical).

![MERCATOR lat 60, POLAR_SOUTH lat -45.7, LATLON lat 0 (fov 10, 400 × 400)](fig/dp16-mapscale.png)

## DP17: `scene.image.align` (D17)

`Image::box` computes the corners of the picture: without alignment (default empty value) the
box `x0 … y1`, as before (`image` unchanged); with an alignment, the largest rectangle with the
aspect ratio of the picture inside the box, placed by `str2align` (`W`/`E`/centre in x,
`S`/`N`/centre in y). The unused `align_t` enum and `str2align` of `Image.h` are now used.

![B.bmp (100 × 100) in the box 0.1 … 0.9 × 0.1 … 0.5: no alignment (stretched), NE, SW, C](fig/dp17-image.png)

## Checks

`tools/check.sh` has 31 new cases (89 in all, 0 failures), with three new probe cases
(`offsets`, `gridlines`, `polar`):

- DP13 (6): offsets of the four sides for kind 0, with `lines.length 0.05`, none for kind 1 or
  without lines; labels moved in the image; default tick format `%.0f`.
- DP14 (9): parallels at the multiples of 15 and of 7 (equator included, poles excluded),
  meridians at the multiples of 40; `labels.format %.1f`; N/S/E/W labels; default lines and labels
  those of `resolution 9`; `--grid.dlat -5` rejected; the default grid with labels identical to the
  reference image of `grid_labels`; `dlat 10 dlon 10` identical to `resolution 18` (image); equator
  drawn with `dlat 10` (image).
- DP15 (3): probe of the label angles in `POLAR_SOUTH` (11 of 13 labels upside down without the
  rule, none with it); in `POLAR_SOUTH` and `POLAR_NORTH`, `--grid.labels.angle 180` gives the same
  picture as 0 (true only if upside-down labels are turned).
- DP16 (4): label at 60°N and 60°S different in `LATLON` and `MERCATOR`, same in `XYZ`; `mapscale`
  test identical to its reference.
- DP17 (8): bounding box of the picture in pixels for no alignment, NE, SW, C, N (wide box) and
  N, S, C (tall box).

## Render comparison

All 207 tests rendered (`merge-render/decorations-decisions`), compared with
`merge-render/options-fixes` and with the render of the first fixes of this branch
(`merge-render/decorations-fixes`): no test failed (`shell_batch` writes no frame, as before).
Against `decorations-fixes`, no test changes beyond the known noise: `contourlabels`, `joachim`,
`precipeurope` (1 pixel with fuzz), `isofill_level`, `precipfixed` (no pixel with fuzz), the noisy
tests, and `particle_latlon` (up to 208535 pixels). `particle_latlon` is not deterministic: two
renders of it in a row with the same binary gave 0 and 186751 pixels against `options-fixes`; no
particle code is touched. Against `options-fixes`, the only other changes are the four tests
already changed by the first fixes (`grid_labels`, `mapscale`, `shading`, `tickslabels`), identical to
their references.

So the defaults of DP14 reproduce the grid of the 68 grid tests, `tickslabels` (kind 1) and
`mapscale` (`XYZ`) are unchanged, `image` (no alignment) is unchanged, and DP15 changes no test.

## Reference images updated

None: no test changes because of DP13 to DP17.

## What is left

- DP14 (c): defaults 20° (`dlat`, `dlon`) with new references for the 68 grid tests, later.
- DP18 (D20) on the animation branch; the BMP reader (D16) in the OpenGL topic (O7).
