---
title: "glgrib animation and lighting: fixes"
subtitle: "branch animation-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `ANIMATION.md` that need no decision (proposals AP2 to AP8),
then implements the decisions AP9 to AP14, AP16 and DP18 (decorations) taken by the maintainer on
2026-12-25 (section "Decisions"). AP15 (keys of the light) was decided as X3 and is implemented on
windows-fixes. A2 is fixed in the branch of the loading study, which owns the slot checks. The last
section keeps a palette changed from the shell across the slot changes of an interpolation.

| # | Problem | Status | How |
|---|---------------------------------|------|---------------------------------|
| A1 | frame counts and tests | decided (AP9) | `--render.offscreen.frames 0` = whole timeline; tests fixed |
| A2 | interpolation with fields of different lengths crashes | fixed in loading-fixes (L1) | |
| A3 | colour bar, view and sun one frame late; travelling resizes before it moves | fixed | new order of `Scene::update`; `reSize` after `View::setOptions` |
| A4 | interpolated fields created at every frame, without `reSize` | fixed | `setFieldOptions` resizes and keeps the options; a field is created again only when its slot changes |
| A5 | animations override each other | decided (AP10) | rules kept, in the help, one warning at setup |
| A6 | Ctrl-TAB does nothing (also windows W3, Ctrl-TAB part) | fixed | `setSceneOptions` copies `light.rotate` |
| A7 | travelling from the shell jumps to its end | fixed | the travelling starts at the frame where it is set |
| A8 | travelling without fov: black images | fixed | fov 0 keeps the fov of the view; fov ranged to [0, 180] |
| A9 | sun position: up to 4.1° in longitude, 2° in latitude | fixed | NOAA equations, shared by the light and `lon_at_hour` |
| A10 | rotations | decided (AP11) | real direction, wrapped longitudes, start after the first image |
| A11 | palette range during an interpolation | decided (AP12) | range of all the time steps, read at setup |
| A12 | offscreen file numbers | decided (AP14) | `%N` = frame number off screen |
| A13 | partial lighting | decided (AP13) | fields and geopoints lit, not the overlays; `light.off`; `--scene.light.twilight` |
| A14 | keys of the light (Ctrl + arrows) | decided (AP15 = X3), windows-fixes | light on `Alt`-arrows, camera on `Ctrl`-arrows |
| A15 | title built at every frame | fixed | `strtitle` assigned |
| A16 | three rules for the date; fixed position and format | fixed | one rule; `--scene.date.x`, `.y`, `.a`, `.format` |
| A17 | undefined getters, `lightCol`, duplicate lighting code, unchecked options | fixed | removed; `light.h`; ranges and help |
| A18 | travelling path and pace | decided (AP16) | great circle, geometric zoom; `ease.on`, `--scene.fps` |

No image of the 207 tests changes beyond the known noise. Three tests are added: `lightdate`,
`lightgrib` and `lonathour`.

# Changes

## Update order (A3)

`Scene::update` now runs: interpolation, view, light, date, title, geopoints, fields, colour bar,
arrow key. The view (`lon_at_hour`), the light (`date_from_grib`) and the colour bar use the field
of the frame. The geopoints and the fields are still updated after the view, as before: the
proposal put them before the view, but particles and stream motion may depend on the view, and
nothing in the fields depends on the view, the light or the date. With 2 files,
`interpolation.frames 4`, `date_from_grib.on`, `lon_at_hour 12` and `colorbar.on`:

| Frame | Field date | Sun / view longitude, master | branch | Colour bar = field range |
|---|---|---|---|---|
| 1 | 07/10 09:45 | 165.0 (01:00) | 35.02 | master no, branch yes |
| 2 | 07/10 18:30 | 33.75 (09:45) | −96.22 | master no, branch yes |
| 4 | 07/11 12:00 | 131.25 (03:15) | 1.31 | master no, branch yes |

In `updateView`, the travelling now calls `Scene::reSize` after `d.view.setOptions (o)`, so the
objects that depend on the view (vector sampling, arrow key, ticks, map scale) are resized for the
new position, including the last one. Without travelling only the ticks and the map scale are
resized, as before. The last image of a travelling of a vector field to `pos2` now matches the
image of the same field viewed from `pos2`.

## Interpolated fields (A4)

- `Scene::setFieldOptions` calls `reSize (d.view)` on the new field. This also fixes Page up /
  down, `--diff` and `--review`, which go through it.
- `setFieldOptions` stores the options it is given in `d.opts.field[j]`: the interpolation starts
  from the options given by the shell, not from those of the start.
- `updateInterpolation` creates a field again only when its slot changes. After the end of the
  timeline, the fields are no longer read again; the user preferences are read only when the field
  is created.

The interpolated wind now has the arrows of the non-interpolated one (1 pixel differs instead of
26435, Figure 1). 40 frames of a 0.25° field: 4.8 s with interpolation against 3.8 s without
(27.8 s against 15.4 s on master, same machine, other day).

![Wind at 900 hPa with interpolation, frame 0: master (arrows not sampled for the view) and branch.](fig/fix_vector_interp.png){width=85%}

## Ctrl-TAB (A6, windows W3)

`setSceneOptions` copies `light.rotate`, so `Window::toggleRotateLight` (Ctrl-TAB) starts and
stops the rotation of the light, and the options written by `D` include it. The probe: "scene has
rotate.on = 1", the light longitude goes 0, −1, −2. The Ctrl-arrows part of W3 is the key choice of
A14, decided as X3 and done on windows-fixes (light on `Alt`-arrows).

## Travelling (A7, A8)

- `Scene::_data` has `travelling_start`, the frame at which the travelling was set. It is set by
  `setSceneOptions` when the travelling options change (`on`, `frames`, `pos1`, `pos2`), and the
  position is `a = (nupdate − travelling_start) / frames`. A travelling from the shell at frame 4
  starts at `pos1` at frame 4 and reaches `pos2` at frame 8. On the command line the start is 0, as
  before.
- A position with `fov` 0 (the default) takes the fov of the view at the first frame of the
  travelling, kept in `travelling_fov`. `--scene.travelling.pos1.fov` and `pos2.fov` are ranged to
  [0, 180] (0: keep the fov of the view). `--scene.travelling.pos2.lon 90` alone now turns the globe
  at fov 20 instead of rendering black images (mean intensity 0.14 to 0.18 instead of 0).

![Travelling with `--scene.travelling.pos2.lon 90` only, 3 frames: the fov of the view is kept (black images on master).](fig/fix_travel_fov.png){width=70%}

## Sun position (A9)

`sunPosition` (in `Scene.cc`) computes the fractional year with leap years and the time of day,
the equation of time and the declination with the NOAA equations, and returns the declination and
the longitude where the local solar time is a given hour. `updateLight` uses hour 12 (the point
under the sun), `lon_at_hour` the hour of the option, so both agree. The date is put to seconds
with `OptionDate::tFromDate`.

| Date (UTC) | master lon, lat | branch lon, lat | NOAA lon, lat |
|---|---|---|---|
| 2024-02-11 12:00 | 0.00, −14.26 | 3.549, −14.326 | 3.55, −14.33 |
| 2024-09-22 12:44 | −11.00, −1.01 | −12.846, 0.519 | −12.85, 0.52 |
| 2024-11-03 12:00 | 0.00, −16.25 | −4.090, −14.881 | −4.09, −14.88 |
| 2019-07-10 01:00 | 165.00, 22.09 | 166.254, 22.406 | 166.25, 22.41 |

As the report said, no test used a date, so no test image changes.

## Small fixes (A15, A16, A17)

- **A15.** `updateTitle` assigns `strtitle`: the title string is built only when it changes.
- **A16.** `Scene::getDate` returns the date of the current field if it is ready, else of the first
  ready field, and checks that `meta` is not empty. It is used by the date string, `%D`,
  `date_from_grib` and `lon_at_hour`. With one field, or fields at the same date, nothing changes.
  New options `--scene.date.x` (1), `.y` (0), `.a` (SE) and `.format` (`%Y/%m/%d_%H:%M:%S`,
  strftime): the defaults keep the position and the text.
- **A17.**
  - the undefined getters `getGridColorOptions`, `getColorBarOptions`, `getTextOptions`,
    `getDateOptions`, `getLightOptions` and `getTitleOptions` are removed from `Scene.h`;
  - `shaders/include/light.h` holds the uniforms `light`, `lightDir`, `frac` and the function
    `lightFactor (normal)`; `enlight.h`, `ISOFILL.fs` and `LANDSCAPE.fs` include it; `lightCol` is
    removed;
  - `--scene.light.night` is ranged to [0, 1] and its help reads "Fraction of light during the
    night"; `--scene.lon_at_hour` is ranged to [−1, 24] (−1: off);
  - `ffmod` uses `std::fmod`; the empty block of `setTitleOptions` is removed.
  - `Lines::render` still sets a light that the `MONO` shader does not have: which layers are lit is
    decision AP13.
- **Tests.** `lightdate` (sun on 2024/11/03 12:00), `lightgrib` (`date_from_grib` with an
  interpolation of 5 frames and the date string) and `lonathour` (`lon_at_hour 9`) in
  `scripts/runtest.pl`, with their reference images and the entries of `MISC.md`.

# Checks

`tools/check.sh` (run from the top of the source tree) builds `tools/probe.cc` (the probe of the
report) and `tools/check.cc` (title and date strings, options given by the shell), and checks:

| Problem | Checks |
|---|---|
| A3 | colour bar range = field range at every frame; sun and view at frame 1 follow its date; last image of a travelling of a vector field = view at `pos2` |
| A4 | interpolated wind = non-interpolated wind (< 100 pixels); 40 frames with a constant slot cost less than 1.5 times the frames without interpolation; options given by the shell kept by the interpolation |
| A6 | Ctrl-TAB starts the light rotation |
| A7 | travelling from the shell starts at its frame and reaches `pos2` |
| A8 | fov kept; images not black; fov 200 rejected |
| A9 | three dates within 0.05° of NOAA; `lon_at_hour 12` = longitude of the sun |
| A15 | title string kept between frames |
| A16 | date of the current field; default format; `--scene.date.format`; `x`, `y`, `a` accepted |
| A17 | no undefined getter, no `lightCol`, one Lambert formula, help of `night`, ranges of `night` and `lon_at_hour` |

All 28 checks pass.

# Rendering

The 207 tests were rendered with the branch (`merge-tools/renderall.sh`) and compared with the
master render (`options-fixes`): no test fails.

| Images | Tests | Cause |
|---|---|---|
| identical | 188 | |
| 1 to 54 pixels, known noise | 17 | citylight, glob025verticaltke, isofill_level, obstrackaircraft, palette_values, palette_values_grad, particle_stream, precipeurope, precipfixed, ptypefixed, ssmigeopoint*, stream_*, verticaltkelevel |
| more, known noise | 2 | mpihalo, streammotion (the same between two master renders) |

The tests with lighting are identical (`offscreen`, `isofill_light`) or within the noise
(`citylight`, 5 pixels): `light.h` gives the same formula. The tests with interpolation and travelling are
identical: they have no colour bar, no light, no date and no vector field.

# Reference images

No reference image of the existing tests is changed. The three new tests `lightdate`, `lightgrib`
(5 frames and `TEST.gif`) and `lonathour` have new reference images.

# Left

Nothing is left on this branch:

- A2 (interpolation of fields of different lengths): fixed in loading-fixes (L1), which clamps the
  slot of each field; on this branch alone the crash remains until both branches are merged.
- A14 / AP15 (keys of the light): decided as X3 and implemented on windows-fixes (light on
  `Alt`-arrows, `Ctrl+Shift`-arrows where `Alt` is taken; camera on `Ctrl`-arrows).
- The decisions AP9 to AP14, AP16 and DP18 are implemented (section "Decisions").
- The palette changed from the shell is kept by the interpolation (last section).

# Decisions AP9–AP14, AP16, DP18

The maintainer's answers (`share/doc/decisions/ANSWERS.md`, 2026-12-25), one commit per decision
(AP11 and AP16 share one commit: both rest on the new time base of the animations).

| Decision | What is done | Options |
|---|---|---|
| AP9 | `--render.offscreen.frames 0` renders the whole timeline (`Scene::getTimelineFrames`): the largest of `travelling.frames + 1` and `(N − 1) interpolation.frames + 1`, 1 without animation; tests fixed | (help of `frames`) |
| AP10 | precedence rules kept and written in the help; one warning per conflicting pair at setup | (help) |
| AP11 | `rotate_earth` turns eastward; longitudes wrapped into [−180, 180); rotations start after the first image | |
| AP12 | interpolation without a palette range: range of all the time steps, read once at setup | |
| AP13 | every field and geopoints layer lit, overlays not; opt-out; sharp day/night boundary | `--field[i].light.off`, `--geopoints[i].light.off`, `--scene.light.twilight` |
| AP14 | off screen `%N` = frame number, files overwritten; counter kept for snapshots by hand | |
| AP16 | travelling on the great circle, geometric zoom; easing and time base as options | `--scene.travelling.ease.on`, `--scene.fps` |
| DP18 | side of the date and the title | `--scene.date.side` (RIGHT), `--scene.title.side` (LEFT) |

## AP9: frame counts and tests

`Batch::run` and `WindowOffscreen::run` render `Scene::getTimelineFrames ()` images when
`--render.offscreen.frames` is 0 (0 rendered nothing before). The tests:

- `travelling`: `--scene.travelling.frames 71`, its 72 images now end at `pos2` (90°, 45°, fov 10);
- `interpolation`: `--scene.interpolation.frames 71` (was 200), its last image is at the date of the
  second file, 2019/07/11 12:00 (Figure 4);
- `offscreen`: one cloud layer (`SURFNEBUL.BASSE`). I chose one layer rather than interpolating the
  three: low, medium and high clouds are three levels, not three times, and an interpolation between
  them would show clouds that never exist; the interpolation is covered by `interpolation` and
  `lightgrib`. Without interpolation only the first file was drawn, so the images are those of
  before, apart from the shift of AP11.

The tests keep an explicit `--render.offscreen.frames 72`, so that the number of reference images
does not depend on the new rule; `check.sh` checks the rule itself.

![Test `travelling`, last image before (63.9°, 31.95°, fov 15.8), and with the decisions: middle image (on the great circle) and last image (at `pos2`).](fig/dec_travelling.png){width=95%}

![Test `interpolation`, last image: before (13:25, slot 0.355) and with the decisions (2019/07/11 12:00).](fig/dec_interpolation.png){width=75%}

## AP10: precedence of animations

The rules are unchanged: travelling over `lon_at_hour` over `rotate_earth`; a date of the light
(`light.date`, `date_from_grib`) over `light.rotate` and over the moves by hand. The help of
`--scene.lon_at_hour`, `--scene.rotate_earth.on`, `--scene.travelling.on` and
`--scene.light.rotate.on` states them. `Scene::warnAnimations` prints, once at setup, one line per
pair that drives the same value, for example
`Warning: --scene.lon_at_hour overrides --scene.rotate_earth`. A move of the light by hand while a
date is set cannot be seen at setup: the help of `light.rotate` covers it. No image changes.

## AP11: rotations

- `rotate_earth` subtracts `rate` from the view longitude: the globe turns eastward on the screen,
  as the earth does. With `rotate_earth` and `light.rotate` at the same rate the sun stays still on
  the screen. No test uses `rotate_earth`.
- The longitudes written by the animations (rotations, travelling, sun position, `lon_at_hour`)
  are wrapped into [−180, 180) (`wrapLon`). `lon_at_hour` gave [0, 360) before: same view.
- The rotations advance by `rate × dstep`, where `dstep` is 0 at the first update: the first image
  is at the given longitudes. The 36 images of `offscreen` and `citylight` are shifted by one step:
  image k + 1 of the branch is image k of master (0 pixels with `-fuzz 3%` for `offscreen`, 5 for
  `citylight`).

## AP12: palette range of an interpolation

With `--scene.interpolation.on`, `Scene::setInterpolationRange` reads once at setup the minimum and
maximum of every file of each scalar, contour or isofill field (GRIB keys `minimum` and `maximum`,
through the loader, without unpacking the field) and puts them in `palette.min` / `palette.max` when
the command line gives none. The interpolated values lie between the values of the two files, so the
range holds for every frame. The user preferences, read when the field is created, still win: the
test `interpolation` keeps 253.15 .. 313.15. With `user_pref.off` the range is 255.56 .. 338.03 at
every frame (it moved from 255.56 .. 304.41 to 271.67 .. 338.03 before). Vector, stream and
particle fields keep the range of each frame: their palette is on the norm, which would need every
field to be read and combined at setup.

## AP13: which layers the light darkens

`Scene::render` gives the light of the scene to the landscape, the fields and the geopoints, and no
light to the overlays (coast, borders, rivers, departements, grid, cities, land). Labels, high/low,
the colour bar, the title, the date, the texts and the ticks never had it. The shaders that ignored
the light now apply `lightFactor` with the normal to the sphere passed by the vertex shader:
`CONTOUR`, `STREAM`, `PARTICLE` (lines, `lineNormal` in `linevertex.h`), `POINTS` (observation
points; cities get no light), `TRACK` and `STATION` (circles of the station plots; their numbers are
labels).

- `--field[i].light.off` and `--geopoints[i].light.off` (`light.on`, on by default) keep a layer at
  full brightness.
- `--scene.light.twilight W` (degrees, 0 by default: the Lambert shading) replaces the shading by a
  boundary `W` degrees wide: `frac + (1 − frac) smoothstep (−W/2, W/2, e)`, `e` the elevation of the
  light. On a white landscape with the sun at 90°E, 29 % of the pixels are between night and day with
  the Lambert shading, 2 % with `twilight 4`.

The test `tharmonic1` (contours with light) changes: its white and black contours are dark on the
night side (Figure 5). No other test has light with contours, streamlines, particles or
observations.

![Test `tharmonic1`: before (contours at full brightness at night) and with the decision.](fig/dec_tharmonic1.png){width=85%}

![Low clouds with the sun at 60°E, 20°N: Lambert shading and `--scene.light.twilight 6`.](fig/dec_twilight.png){width=85%}

## AP14: `%N` off screen

`Render::framebuffer` and `Render::snapshot` take a frame number (−1 by default). `Batch::run`
(frames, `--diff` and `--review`) and `WindowOffscreen::run` give it: `%N` is the frame number on 4
digits and an existing file is overwritten. The keys S and D take no frame number and keep the
counter that skips the names of existing files. `runtest.pl` removed the old images before each
test, but two tests are made of several runs in the same directory (`mpihalo`, 10 runs, and
`tharmonic4`, 41 runs): their runs now write `RUN_%N.png`, renamed `TEST_NNNN.png` after each run,
so their images keep their names (the first render of the branch had only `TEST_0000.png` for
them).

## AP16: travelling path and pace

- Path: slerp between the unit vectors of `pos1` and `pos2`; for equal or antipodal positions
  (no single great circle) longitude (shortest way) and latitude are interpolated as before. From
  (0°, 0°) to (90°E, 45°N) the midpoint is (35.26°, 30°), not (45°, 22.5°).
- Zoom: `fov = fov1 (fov2 / fov1)^a`, the same ratio at every step (30, 22.8, 17.3, 13.2, 10 in
  four steps).
- `--scene.travelling.ease.on`: `a ← a² (3 − 2a)`, the camera starts and stops slowly.
- `--scene.fps F`: the animations have a time in frames (`Scene` `tstep`, `dstep`). Off screen, and
  in a window with `F` 0 (default), it advances by one per update, as before. In a window with
  `F > 0` it advances by `F` frames per second of real time, whatever the display rate; all the rates
  (rotations, travelling and interpolation frames) are then per `1/F` second. Particles and stream
  motion keep their own clocks.
- A travelling set from the shell starts at the next update (`travelling_reset`).

The 72 images of `travelling` change (Figure 3).

## DP18: side of the date and the title

`--scene.date.side` (default `RIGHT`) and `--scene.title.side` (default `LEFT`), with the meaning of
`--scene.text.side`: the side of the window `x` is measured from. The defaults are the sides used
before, so no image changes. The date already had `x`, `y`, `a` and `format` (A16).

## Checks

`tools/check.sh` adds 48 checks (76 in all, all pass); `tools/check.cc` has the modes `timeline` and
`snapshot`, `tools/probe.cc` the mode `realtime` (updates 0.1 s apart, as in a window).

| Decision | Checks |
|---|---|
| AP9 | frames 0: 6 images for travelling 5, 4 for an interpolation of 2 files at 3 frames, the longer of both, 1 without animation; timeline of 3 files; the tests have frames 71 and 72 images; last image of `interpolation` at 2019/07/11 12:00 and of `travelling` at `pos2`; `offscreen` has one layer; help |
| AP10 | 4 warnings for 4 pairs over 3 frames, the right texts; none without conflict; the rules in the help; the date wins over `light.rotate` |
| AP11 | first image not rotated; view −10 and light −10 at frame 1; frame 39 at −30 (wrapped); all longitudes in [−180, 180); `lon_at_hour` wrapped |
| AP12 | range 255.56 .. 338.03 at every frame; preferences kept (253.15 .. 313.15); range of the command line kept |
| AP13 | contours, streamlines and geopoints lit (light at the antipode of the view); `--field[0].light.off`, `--geopoints[0].light.off` give the unlit image; coast, grid, cities, title, ticks unchanged by the light; twilight 4: 2 % intermediate pixels against 29 %; twilight 0 = default; twilight 200 rejected |
| AP14 | two runs of 3 frames write `TEST_0000` .. `0002` only, an existing `TEST_0001.png` overwritten; snapshots by hand skip an existing file |
| AP16 | midpoint (35.264, 30.000, 17.321); fov 22.795, 17.321, 13.161, 10; easing at a = 0.25 (fov 25.268); ends kept with easing; `--scene.fps 20` in a window: 2 frames per 0.1 s; `fps` 0 and off screen: 1 per update |
| DP18 | defaults = explicit defaults; `date.side LEFT` and `title.side RIGHT` move them in a 400 × 200 window; side `UP` rejected |

## Rendering

The 210 tests were rendered with the branch (`merge-render/animation-decisions`) and compared with
`merge-render/options-fixes`: no test fails.

| Images | Tests | Cause |
|---|---|---|
| identical | 188 | |
| changed by the decisions | 5 | `travelling`, `interpolation` (AP9, AP16), `offscreen`, `citylight` (AP11), `tharmonic1` (AP13) |
| known noise | 17 | contourlabels (1 pixel), glob025verticaltke (1), isofill_level (11), isofill_light (4), palette_values (2), palette_values_grad (13), particle_stream (1), precipeurope (4), precipfixed (1), ptypefixed (47), ssmigeopointlatlon (5), ssmigeopointspolar (6), stream_eurat01 (12), stream_glob025 (6), stream_lambert (21), mpihalo (random processor sets), streammotion |

`isofill_light` (light on isofill) is within the noise: the formula of `lightFactor` is unchanged
without `twilight`. A first render showed two unexpected changes, both fixed before the commits:
`mpihalo` and `tharmonic4` had one image instead of 10 and 41 (AP14, fixed in `runtest.pl`), and
`z500t850` and the `stream_*` tests differed by up to 2900 pixels because I had replaced
`std::sort` by `std::stable_sort` in `Scene::render`: the order of objects at the same scale changed.
`std::sort` is back; the order of objects is the subject of the decision OP14.

## Reference images

`travelling`, `interpolation`, `citylight` (`TEST.gif`), `offscreen` (36 images and `TEST.gif`) and
`tharmonic1`. `MISC.md` has the new options of `travelling`, `interpolation` and `offscreen`.

# Palette changed from the shell, kept by the interpolation

`set --field[i].palette...` goes to `Scene::setFieldPaletteOptions`, which changed the palette of
the field object only. An interpolation creates the field again from `d.opts.field[i]` whenever
its slot changes (at every frame while the slot moves between two files), so the palette went back
to the one of the command line at the next frame. `setFieldPaletteOptions` now stores the palette in
`d.opts.field[i]`, as `setFieldOptions` does for the other field options given from the shell; any
later creation of the field (slot change, `--field[i]` from the shell) starts from it.

Check (`tools/check.sh`, 2 checks, 78 in all, all pass): a glgrib window (GLFW) on Xvfb runs the shell
script `set --field[0].palette.name cold_hot`, `sleep 2`, `get`, `snapshot`, with 2 files,
`interpolation.frames 200` and `--scene.fps 20`: 2 s later the slot is 0.26 (it has changed at
every frame since the `set`), `get` gives `cold_hot` and the snapshot is in colours (mean HSL
saturation 0.58). Before the fix `get` gave `default` and the snapshot was grey (saturation 0).

The 210 tests were rendered (`merge-render/animation-left`) and compared with
`merge-render/animation-decisions`: no test fails, 191 tests have identical images and the 19 others
differ only by the known noise (citylight 1 to 4 pixels, contourlabels, isofill_level,
obstrackaircraft, palette_values, palette_values_grad, particle_stream, precipeurope, precipfixed,
ptypefixed 42, `ssmigeopoints*`, `stream_*` (0 with `-fuzz 3%`), verticaltkelevel, mpihalo (random
processor sets), streammotion). No reference image changes: no test sets a palette from the
shell during an interpolation.

