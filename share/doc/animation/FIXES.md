---
title: "glgrib animation and lighting: fixes"
subtitle: "branch animation-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `ANIMATION.md` that need no decision (proposals AP2 to AP8).
The decisions (AP9 to AP16) are left for the maintainer. A2 is fixed in the branch of the loading
study, which owns the slot checks.

| # | Problem | Status | How |
|---|---------------------------------|------|---------------------------------|
| A1 | frame counts and tests | decision (AP9) | |
| A2 | interpolation with fields of different lengths crashes | fixed in loading-fixes (L1) | |
| A3 | colour bar, view and sun one frame late; travelling resizes before it moves | fixed | new order of `Scene::update`; `reSize` after `View::setOptions` |
| A4 | interpolated fields created at every frame, without `reSize` | fixed | `setFieldOptions` resizes and keeps the options; a field is created again only when its slot changes |
| A5 | animations override each other | decision (AP10) | |
| A6 | Ctrl-TAB does nothing (also windows W3, Ctrl-TAB part) | fixed | `setSceneOptions` copies `light.rotate` |
| A7 | travelling from the shell jumps to its end | fixed | the travelling starts at the frame where it is set |
| A8 | travelling without fov: black images | fixed | fov 0 keeps the fov of the view; fov ranged to [0, 180] |
| A9 | sun position: up to 4.1° in longitude, 2° in latitude | fixed | NOAA equations, shared by the light and `lon_at_hour` |
| A10 | rotations | decision (AP11) | |
| A11 | palette range during an interpolation | decision (AP12) | |
| A12 | offscreen file numbers | decision (AP14) | |
| A13 | partial lighting | decision (AP13) | |
| A14 | keys of the light (Ctrl + arrows) | decision (AP15) | |
| A15 | title built at every frame | fixed | `strtitle` assigned |
| A16 | three rules for the date; fixed position and format | fixed | one rule; `--scene.date.x`, `.y`, `.a`, `.format` |
| A17 | undefined getters, `lightCol`, duplicate lighting code, unchecked options | fixed | removed; `light.h`; ranges and help |
| A18 | travelling path and pace | decision (AP16) | |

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
A14 and is left.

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

- Decisions: A1 (AP9), A5 (AP10), A10 (AP11), A11 (AP12), A13 (AP13), A12 (AP14), A14 (AP15),
  A18 (AP16).
- A2: fixed in loading-fixes (L1). On this branch the crash remains (the clamp of each field's slot
  is part of L1).
- A shell change of a palette (`setFieldPaletteOptions`) is not stored in `d.opts.field[j]`, so an
  interpolation still loses it when the slot changes; the field options given with
  `--field[i]...` from the shell are kept.
