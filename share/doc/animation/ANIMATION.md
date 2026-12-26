---
title: "glgrib animation and lighting: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

glgrib animates a scene one frame at a time. Each frame, `Scene::update` (`Scene.cc`, 739 lines)
moves the camera (earth rotation, travelling, longitude at a given solar time), moves the light
(rotation, or position of the sun computed from a date), interpolates the fields between their time
steps, and updates the date, the title and the colour bar. There is no clock: every rate is a step
per frame, and the position on the timeline is a frame counter, `d.nupdate`. Off screen, `Batch::run`
calls `update` and writes one PNG per frame, `--render.offscreen.frames` times. In a window, the
loop runs at the display rate. The light is one directional light; the shaders darken a colour by
`night + (1 - night) max (0, n.l)`, where `n` is the normal and `l` the direction of the light.

The parts work on their own, and the tests that use them give the expected images. The weaknesses
are in the combinations and at the edges:

- an interpolation with a field that has fewer time steps than the others crashes;
- the colour bar, the view and the sun lag one frame behind the interpolated field;
- interpolated vector fields lose the sampling of the view;
- several animations override each other silently, and two interactive controls do nothing;
- the sun position ignores the equation of time (error up to 4.1° in longitude);
- the tests stop the travelling at 71 % and the interpolation at 35 % of the way.

Part 1 documents the code. Part 2 lists the problems, each reproduced on master by `tools/run.sh`
(output in `tools/run.out`) unless marked *read from the code*. Part 3 proposes fixes, in two
groups: fixes that need no decision, and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|-----------------------------------|------|------|-----|
| A1 | Frame counts: nothing links `offscreen.frames` to the timeline; the tests `travelling` and `interpolation` stop at 71 % and 35.5 %; the test `offscreen` shows 1 of its 3 cloud layers; no test uses a date | medium | small | yes |
| A2 | Interpolation with a field that has fewer time steps (e.g. a static field): segmentation fault | high | small | no |
| A3 | The colour bar, `lon_at_hour` and `date_from_grib` follow the field of the previous frame; travelling resizes the objects before it moves the view | medium | small | no |
| A4 | Interpolated fields are created again at each frame, without `reSize`: vector arrows are not sampled for the view; user preferences are read from `glGrib.db` at each frame | medium | small | no |
| A5 | Animations override each other silently: a date stops the light rotation and the moves by hand; `lon_at_hour` stops the earth rotation; a travelling suspends it | medium | small | yes |
| A6 | Ctrl-TAB (light rotation) does nothing: `setSceneOptions` drops the light | medium | small | no |
| A7 | A travelling given by the shell jumps to its end or does nothing: the frame counter is never reset | low | small | no |
| A8 | Travelling positions default to `fov` 0: black images | low | small | no |
| A9 | Sun position: no equation of time (up to 4.1° in longitude), sine declination (up to 2.0° in latitude), no leap years | medium | small | no |
| A10 | `rotate_earth` turns the globe backwards; light and view longitudes grow without bound; rotations start before the first image | low | small | yes |
| A11 | Interpolation: the palette range follows each frame, so a value changes colour along the animation | medium | small | yes |
| A12 | Offscreen file numbers skip existing files: numbers are not frame numbers | low | small | yes |
| A13 | Only some layers are lit: contours, streamlines, particles, points, lines stay bright at night | medium | medium | yes |
| A14 | The keys that move the light (Ctrl + arrows) are unreachable | low | small | yes |
| A15 | The title is built again at every frame | low | small | no |
| A16 | Date: three rules to pick the date of the scene; fixed position and format | low | small | no |
| A17 | Code: undefined getters, unused uniform, duplicate lighting code, unchecked options | low | small | no |
| A18 | Travelling path: linear in longitude, latitude and fov, no easing, speed tied to the frame rate | low | medium | yes |

# Part 1: how animation and lighting work

## 1.1 Options

| Option | Default | Meaning |
|---|---|---|
| `--scene.rotate_earth.on`, `.rate` | off, 1 | add `rate` degrees to the view longitude at each frame |
| `--scene.travelling.on`, `.frames` | off, 100 | move the view from `pos1` to `pos2` in `frames` steps |
| `--scene.travelling.pos1/pos2.lon/lat/fov` | 0, 0, 0 | ends of the travelling |
| `--scene.lon_at_hour` | −1 (off) | centre the view where the local solar time is this hour (0..24) |
| `--scene.interpolation.on`, `.frames` | off, 10 | interpolate the fields in time, `frames` steps between two files |
| `--field[i].slot` | 0 | position in the list of files of the field (float) |
| `--scene.light.on` | off | light the scene |
| `--scene.light.lon`, `.lat` | 0, 0 | direction of the light (point under the light) |
| `--scene.light.night` | 0.1 | brightness of the unlit side |
| `--scene.light.rotate.on`, `.rate` | off, 1 | subtract `rate` degrees from the light longitude at each frame |
| `--scene.light.date` | none | put the light at the sun position of this date |
| `--scene.light.date_from_grib.on` | off | same, with the validity date of the first field |
| `--scene.date.on`, `.font` | off | write the date of the current field at the lower right |
| `--render.offscreen.on`, `.frames`, `.format` | off, 1, `snapshot_%N.png` | render `frames` images to files |

`--scene.interpolation` cannot be changed from the shell; the other scene options can.

## 1.2 The frame loop

| Mode | Loop | Per frame |
|---|---|---|
| Offscreen, EGL (`Batch::run`) | `offscreen.frames` times | `scene.update ()`, then `framebuffer ()`: render and write a PNG |
| Offscreen, hidden GLFW window (`WindowOffscreen::run`) | same | same |
| Window (`Window::renderFrame`) | until the window closes, at the display rate (no swap interval set: vsync) | `scene.update ()`, `scene.render ()`, swap |
| `--diff`, `--review` (`Batch::run`) | once per field of the files | `setFieldOptions`, `update`, `framebuffer` |

`Scene::update` calls, in this order:

| Step | What it does |
|---|---|
| `updateColorbar` | colour bar from the palette of the current field (or geopoints) |
| `updateView` | earth rotation, travelling or `lon_at_hour`; `View::setOptions`; resize ticks and map scale |
| `updateLight` | light rotation, then sun position if a date is known |
| `updateInterpolation` | slot of every field; creates every field again |
| `updateDate` | date string of the current field |
| `updateTitle` | title string |
| `updateGeoPoints`, `updateFields` | per-object updates (particles, stream motion, masks...) |
| `updateArrowKey` | reference arrow of the first vector field |
| `d.nupdate++` | frame counter |

Image k (from 0) is therefore rendered with `d.nupdate` = k during its update. The counter starts at
0 in `Scene::setup` and is never reset.

## 1.3 Time model

There is no time in seconds. The timeline is the frame counter:

- **Travelling**: `a = nupdate / travelling.frames`. While `a <= 1`, the view is
  `pos1 + a (pos2 - pos1)` for longitude, latitude and fov. The longitude takes the shorter way
  round (`ffmod`). After `a > 1` the view stays where it is. Reaching `pos2` takes
  `travelling.frames + 1` images.
- **Interpolation**: `slot = nupdate / interpolation.frames`, clamped to `slotmax − 1`, where
  `slotmax` is the largest number of time steps among the fields (number of files, or half of it
  for vector, stream and particle fields). The same slot is given to every field. With N time steps
  the end is reached after `(N − 1) frames + 1` images.
- **Loading a slot**: `Loader::load` splits the slot into `islot` and `b = slot − islot`. An integer
  slot reads one file; otherwise it reads files `islot` and `islot + 1` (two per component for
  vectors) and computes `(1 − b) v1 + b v2`, a missing value where either is missing. The date of
  the result, `meta.term`, is interpolated the same way, on `timegm` seconds.
- **Dates**: `meta.term` is the validity date: base date + forecast time, from the GRIB keys `year`
  .. `second`, `forecastTime` and `indicatorOfUnitOfTimeRange` (minutes to 12 hours, seconds).
  `Scene::getDate` returns the date of the first ready field.
- **Cache**: with interpolation, the loader keeps 4 GRIB handles per field (2 slots × 2 components),
  otherwise 1.

## 1.4 View animations

| Animation | Formula (per frame) | Notes |
|---|---|---|
| `rotate_earth` | `view.lon += rate` | applied first; overwritten by the two below |
| `travelling` | `view = pos1 + a (pos2 − pos1)`, `a <= 1` | calls `reSize ()` for all objects |
| `lon_at_hour` h | `view.lon = 360 (h − UT) / 24`, brought into [0, 360] | UT = hour + minute / 60 of `getDate ()`; used only without travelling |

`lon_at_hour 12` puts at the centre the longitude where it is noon: the point under the sun, with
the same approximation as `updateLight` (no equation of time). The probe shows view and light at
165° for a field valid at 01:00 UT.

## 1.5 The light

**Position.** `updateLight`:

1. With `light.rotate.on`: `light.lon −= rate`. The sun moves westward, as it does over the earth.
2. If `date_from_grib.on`, the date is `getDate ()`; otherwise `light.date` if its year is not 0.
3. With a date: `cday` = day of the year from 0 (February always 28 days), `t` = seconds of the day,
   - `lat = 23.433 sin (2 pi (cday − 79) / 365)`, day 79 being 21 March (the comment says 20),
   - `lon = 360 (12 h − t) / 24 h`, the longitude where it is noon by the clock.

**Uniforms.** `Program::set (const OptionsLight &)` sets `light` (bool); when on, it sets
`lightDir = lonlat2xyz (lon, lat)` (unit vector, earth frame), `frac = night`, and `lreverse = 0`.
`lightCol` is declared in the shaders but never set or used.

**Shaders.** The normal is the unit position on the sphere (`normedPos`, before projection), so the
light is geographic and works the same in plane projections. `enlight.h` (scalar, scalar points,
nearest, vector, vertical) computes:

| Case | Colour |
|---|---|
| `light` | `rgb × (frac + (1 − frac) max (0, n · lightDir))` |
| `light` and `lreverse` (`--field[i].scalar.light.reverse.on`, city lights) | `alpha × tanh (0.2 − 15 n · lightDir)`: visible on the night side only |
| relief (`reliefLight`) | `n` from the screen derivatives of the position with height (`reliefNormal`) |
| vertical sections | normal of the wall, turned towards the light |

`ISOFILL.fs` and `LANDSCAPE.fs` repeat the same Lambert formula without `enlight.h`.

| Lit | Not lit (full brightness at night) |
|---|---|
| scalar fields (all modes), vector arrows and norm, isofill, vertical sections, landscape, geopoints winds | contours, streamlines, particles, geopoints points, tracks and station plots, coast, borders, rivers, grid, cities, land, labels |

`Lines::render` calls `program->set (light)`, but the `MONO` shader has no `light` uniform: the
call does nothing.

## 1.6 Date and title

`updateDate` takes `meta[0].term` of the current field (or `getDate ()` when no field is current),
formats it with `OptionDate::asString` (`YYYY/MM/DD_hh:mm:ss`), and rebuilds the string when it
changes. The string sits at the lower right corner (x = 1, y = 0, aligned SE); its font comes from
`--scene.date.font`. `updateTitle` writes `--scene.title.text`, or the name of the current field.

## 1.7 Offscreen file names

`Render::framebuffer` replaces in `offscreen.format`:

| Code | Value |
|---|---|
| `%N` | snapshot counter on 4 digits; the counter is incremented until the name is a file that does not exist |
| `%D` | `getDate ()` (first ready field), with `/` replaced by `:` |
| `%F` | name of the current field |

Without `%N`, every frame overwrites the same file.

## 1.8 Interactive and shell controls

| Control | Effect |
|---|---|
| TAB | toggle `rotate_earth` (through `setSceneOptions`) |
| Ctrl-TAB | toggle `light.rotate` (through `setSceneOptions`: no effect, A6) |
| L | toggle the light |
| Ctrl + left click | put the light under the cursor |
| Ctrl + arrows | listed as "move light", but bound first to the camera rotation (A14) |
| Page up / down | slot of the current field ± 1, from the options of the start |
| shell `--scene.light`, `--scene.date`, `--scene.lon_at_hour`, `--scene.rotate_earth`, `--scene.travelling` | `setLightOptions`, `setDateOptions`, `setSceneOptions` |

# Part 2: problems

`tools/probe.cc` links `libglGrib` and the EGL backend. It creates a `Batch` from command line
options, runs `Scene::update` N times like the offscreen loop, and prints per frame the view, the
light, the slot, the date and the palette range of the current field, and the range of the colour
bar. Modes reproduce what `Window::toggleRotateLight`, `Window::rotateLightNorth` and the shell do.
`tools/sun.py` compares the glgrib sun formula with the NOAA solar position equations.
`tools/run.sh` runs all the cases; `tools/figures.sh` makes the figures from glgrib renders of master.

## A1: frame counts and tests

Nothing links the number of images to the length of the timeline. The user must compute
`travelling.frames + 1` or `(N − 1) interpolation.frames + 1`; the default `offscreen.frames` is 1.
The tests show the trap (Figures 1 and 2):

| Test | Images | Timeline | Last image |
|---|---|---|---|
| `travelling` | 72 | `travelling.frames` 100 (default) | lon 63.9, lat 31.95, fov 15.8, instead of 90, 45, 10 (71 %) |
| `interpolation` | 72 | 2 files, `interpolation.frames` 200 | slot 0.355, 2019/07/10 13:25:30 instead of 2019/07/11 12:00 |

Two more gaps in the tests:

- The test `offscreen` gives 3 cloud layers to `field[0].path`. Without interpolation only the
  first file is drawn: the medium and high clouds never appear.
- No test uses `light.date`, `date_from_grib`, `lon_at_hour` or `rotate_earth`.

![Test `travelling`: the last image is not at `pos2` (90°, 45°, fov 10).](fig/travel_test.png){width=85%}

![Test `interpolation`: the last image is at 13:25, not at the date of the second file (2019/07/11 12:00).](fig/interp_test.png){width=75%}

## A2: interpolation with fields of different lengths

`updateInterpolation` gives the same slot to every field, clamped to the largest `slotmax`. A field
with fewer files gets a slot beyond its last file, and `Loader::load` reads `file[islot + 1]` past
the end of the vector. A static field (orography, a mask) next to an animated one is the common case:

```
--field[0].path 01.grb 36.grb --field[1].path 01.grb --scene.interpolation.on
```

gives a **segmentation fault** (exit status 139) at the second frame, in glgrib and in the probe.

## A3: one frame late

`update` refreshes the colour bar, the view and the light *before* it interpolates the fields. So
they use the field of the previous frame. With 2 files, `interpolation.frames 4`,
`date_from_grib.on`, `lon_at_hour 12` and `colorbar.on`, the probe gives:

| Frame | Field date | Sun / view longitude | for the date | Colour bar range | Field range |
|---|---|---|---|---|---|
| 1 | 07/10 09:45 | 165.0 | 01:00 | 255.56 .. 304.41 | 259.75 .. 307.32 |
| 2 | 07/10 18:30 | 33.75 | 09:45 | 259.75 .. 307.32 | 263.93 .. 317.56 |
| 4 | 07/11 12:00 | 131.25 | 03:15 | 268.12 .. 327.80 | 271.67 .. 338.03 |

The date string is right (it is updated after the interpolation). In `updateView`, the travelling
calls `reSize ()` *before* `d.view.setOptions (o)`, so the objects that depend on the view (vector
sampling, arrow key) are resized for the previous position, and the last position is never used
(*read from the code*).

## A4: interpolated fields created again at each frame

`updateInterpolation` calls `setFieldOptions (j, d.opts.field[j])` for every field at every frame.
That deletes the field and calls `Field::create`, which:

- does not call `reSize (view)`: a vector field keeps its default sampling. Figure 3 shows the
  same wind with and without interpolation at slot 0: 26435 pixels differ, the arrows are sparser
  and longer;
- reads the user preferences from `glGrib.db` again (`getUserPref`), and centres the view again
  when `scene.center.on`;
- starts from `d.opts.field[j]`, the options of the start: changes made from the shell or the
  keyboard to a field are lost at the next frame (*read from the code*);
- re-reads the GRIB values and recomputes the geometry even when the slot has not changed (after the
  end of the timeline), and for fields with a single file.

The cost was measured on 40 frames of a 0.25° global field (2 levels of `glob025`): 27.8 s with
interpolation against 15.4 s without in `tools/run.out`, 18.4 s against 13.0 s in an earlier run
(the machine is shared). That is 0.13 to 0.31 s more per frame.

`PAGE_UP`/`PAGE_DOWN` (`WindowSet::updateWindows`) and `--diff`/`--review` (`Batch::run`) also go
through `setFieldOptions` and have the same missing `reSize`.

![Wind at 900 hPa: without interpolation (left) and with interpolation at slot 0 (right). The interpolated field is not sampled for the view.](fig/vector_interp.png){width=85%}

## A5: animations override each other

Each animation writes the same option, and the last one wins, without a message:

| Combination | Result (probe) |
|---|---|
| `light.rotate` + `light.date` or `date_from_grib` | the rotation is computed and then overwritten: the light stays at 0°, 23.43° |
| light moved by Ctrl + click, with a date | overwritten at the next frame |
| `rotate_earth` + `lon_at_hour` | the view stays at 165° |
| `rotate_earth` + `travelling` | rotation suspended during the travelling, then resumes from `pos2` |
| Page up / down + interpolation | the slot is overwritten at the next frame (*read from the code*) |

Some of these are reasonable rules, but they are not documented and not reported.

## A6: Ctrl-TAB does nothing

`Window::toggleRotateLight` flips `o.light.rotate.on` in a copy of the scene options and calls
`setSceneOptions (o)`. `setSceneOptions` copies `rotate_earth`, `lon_at_hour`, `travelling`,
`select` and `center`, but not `light`. The probe prints "asked rotate.on = 1, scene has rotate.on
= 0": the key has no effect.

## A7: travelling from the shell

The travelling uses the global counter `d.nupdate`, which is never reset. Given from the shell at
frame n, a travelling of F frames starts at `a = n / F`: it jumps to `pos2` if n = F (the probe:
frame 4, F = 4), and does nothing if n > F, which is the usual case in a window running at 60
frames per second.

## A8: travelling without fov

The positions of the travelling default to `lon` 0, `lat` 0, `fov` 0, and `fov` has no range. A
travelling that gives only longitudes (`--scene.travelling.pos2.lon 90`) renders with fov 0: the
three images of `run.sh` have a mean intensity of 0 (black).

## A9: position of the sun

`tools/sun.py` copies the formula of `updateLight` (it gives the same values as the probe) and
compares it with the NOAA solar position equations:

| Date (UTC) | glgrib lon, lat | NOAA lon, lat | Error lon, lat |
|---|---|---|---|
| 2024-02-11 12:00 | 0.00, −14.26 | 3.55, −14.33 | −3.55, 0.07 |
| 2024-09-22 12:44 (equinox) | −11.00, −1.01 | −12.85, 0.52 | 1.85, −1.53 |
| 2024-11-03 12:00 | 0.00, −16.25 | −4.09, −14.88 | 4.09, −1.37 |
| 2019-07-10 01:00 (`interp/01.grb`) | 165.00, 22.09 | 166.25, 22.41 | −1.25, −0.31 |

Over 2025 the largest errors are 4.10° in longitude (2 November) and 1.96° in latitude
(7 October), Figure 4. The causes:

- no equation of time: the sun is put where the clock says noon, not where the sun is highest
  (up to 16 minutes, 4°);
- the declination is a sine with its zero on day 79, so the autumn equinox falls 4 days early
  (up to 2°);
- the latitude changes once a day, February always has 28 days.

4° is 450 km at the equator: visible on a terminator over Europe. No test uses a date, so a fix
changes no test image.

![Error of the sun position of glgrib against NOAA over 2025, every day at 12 UT.](fig/sun_error.png){width=80%}

## A10: rotations

- **Direction.** `rotate_earth` adds `rate` to the view longitude: the camera moves eastward, so
  the globe turns westward on the screen, against the real rotation. The light rotates westward,
  which is right. With both on at the same rate, the sun crosses the screen twice as fast, instead
  of staying still as it would for a camera fixed in space.
- **No wrapping.** After 40 frames at 10° the view is at 400° and the light at −400°. After a long
  session the values lose float precision (about 46 hours at 60 frames per second and 1°/frame).
- **First image.** Rotations are applied before the first image (frame 0 is already at `rate`),
  while travelling and interpolation start at their origin.

No test uses `rotate_earth`. The tests `offscreen` and `citylight` use `light.rotate` (36 frames).

## A11: palette range during an interpolation

Each frame creates the field again, and the palette takes the range of the interpolated values,
unless `palette.min` and `palette.max` are set (or come from the user preferences). With
`user_pref.off` the range moves from 255.56 .. 304.41 to 271.67 .. 338.03 K over the animation. A
value of 300 K sits at 91 % of the palette in the first frame and at 43 % in the last: the same
temperature changes colour as the animation runs. The test `interpolation` is not affected: its
range comes from the preferences (253.15 .. 313.15).

## A12: offscreen file numbers

`%N` is a counter that skips names of existing files. With `TEST_0001.png` already there, a run of
3 frames writes `TEST_0000`, `0002`, `0003`; a second run in the same directory appends
`TEST_0003` .. Numbers are not frame numbers, and a run does not replace the images of the previous
one. This suits snapshots taken by hand (key S), less an offscreen sequence.

## A13: partial lighting

Only some shaders read the light (table of 1.5). Figure 5 lights a temperature field on a LATLON
map with the sun at 0°, 0°: the field is dark at night, but the contours (yellow), coastlines and
grid keep their full brightness. Streamlines, particles and observations behave the same way. Also,
the Lambert model gives a gradual shading over the whole day side (cos of the solar zenith
angle), not a day/night boundary; `night` sets the floor.

![Light at 0°, 0° on a LATLON map: the scalar field is lit, the contours, coastlines and grid are not.](fig/light_layers.png){width=85%}

## A14: keys of the light

`Window::onkey` binds Ctrl + Up/Down/Left/Right first to "rotate camera", then to "move light"
(when `render.fixlandscape.on` is off). The macro returns at the first match, so
`rotateLightNorth`, `South`, `West` and `East` are never called, but the help lists both actions
(*read from the code*). Only Ctrl + click moves the light.

## A15: title built at every frame

`updateTitle` compares the title with `strtitle`, but never assigns `strtitle`. So it clears and
builds the title string (font, buffers) at every frame. 200 frames take 17.3 s with the title and
16.6 s without, about 3 ms per frame (*cause read from the code*, cost measured).

## A16: date of the scene

- Three rules: the date string uses the current field; `%D`, `date_from_grib` and `lon_at_hour` use
  the first ready field (`getDate`). With fields at different dates they disagree.
- `updateDate` reads `meta[0]` without checking that `meta` is not empty (*read from the code*).
- The position (lower right) and the format (`2019/07/10_01:00:00`, with an underscore) are fixed.
  There is no base date or forecast range.

## A17: code

- `Scene.h` declares `getGridColorOptions`, `getColorBarOptions`, `getTextOptions`,
  `getDateOptions`, `getLightOptions` and `getTitleOptions`, which are not defined (the probe did
  not link with `getLightOptions`).
- `lightCol` is declared in `enlight.h` and `LANDSCAPE.fs`, and never used.
- `ISOFILL.fs` and `LANDSCAPE.fs` copy the Lambert formula; `Lines::render` sets a light that its
  shader does not have.
- `lon_at_hour` uses −1 for "off" and ignores any value outside [0, 24] silently; `night` has no
  range; the help of `night` reads "Fraction of light during for night".
- `setTitleOptions` has an empty `if` block; `ffmod` loops once per turn.

## A18: travelling path and pace

- Longitude, latitude and fov are interpolated linearly. Between two high latitudes the camera
  follows a parallel, not the great circle. A linear fov zooms slowly at first and fast at the end:
  from 30 to 10, the first step changes the fov by 0.7 %, the last by 2 %.
- There is no easing: the camera starts and stops at full speed.
- In a window, every rate is per frame: the speed of all animations depends on the display rate.

# Part 3: proposals

## Fixes that need no decision

### AP1: one slot per field (A2)

In `updateInterpolation`, clamp the slot of each field to its own `getSlotMax () − 1`. Skip the
fields with one time step: they are not created again. The test `interpolation` does not change.

### AP2: update in the right order (A3)

Order `update` as: interpolation, fields, geopoints, then view, light, date, title, colour bar,
arrow key. In the travelling, call `reSize ()` after `d.view.setOptions (o)`, and once more at the
last step. No test image should change (the tests with interpolation have no colour bar and no
light; the travelling test has a scalar field only); `runtest.pl` will tell.

### AP3: create interpolated fields only when needed, and resize them (A4)

- In `setFieldOptions`, call `fieldlist[j]->reSize (d.view)` on the new field. This also fixes Page
  up / down, `--diff` and `--review`.
- In `updateInterpolation`, create a field again only if its slot changed.
- Keep the options set by the shell: store them in `d.opts.field[j]` in `setFieldOptions`.

The interpolated vector field then matches the non-interpolated one. No test uses an interpolated
vector field.

### AP4: Ctrl-TAB (A6)

Make `toggleRotateLight` go through `setLightOptions`, or copy `light.rotate` in
`setSceneOptions`.

### AP5: start the travelling when it is set (A7)

Store the frame at which the travelling options are set (`d.travelling_start`) and use
`a = (nupdate − travelling_start) / frames`. The command line case is unchanged (start 0).

### AP6: check the travelling (A8)

Give `pos1` and `pos2` a fov that is unset by default and replaced by the current fov, and range
`fov` to (0, 180). Positions given without fov then keep the zoom of the view.

### AP7: sun position (A9)

Compute the declination and the equation of time with the NOAA formulas (fractional year with
leap years and the time of day), in one function shared by `updateLight` and `lon_at_hour`. Put
the date of the scene to seconds with `OptionDate::tFromDate`. The error drops below 0.1°. No test
image changes.

### AP8: small fixes (A15, A16, A17)

- Assign `strtitle` in `updateTitle`.
- One rule for the date of the scene: the current field if it is ready, else the first ready field;
  check `meta.size ()`. Use it for the string, `%D`, `date_from_grib` and `lon_at_hour`.
- Add `--scene.date.x`, `.y`, `.a` and `.format` (strftime), with defaults that keep today's
  position and text.
- Remove the undefined getters and `lightCol`; include `enlight.h`'s lighting function in
  `ISOFILL.fs` and `LANDSCAPE.fs`; fix the help of `night`; range `night` to [0, 1] and
  `lon_at_hour` to [−1, 24].
- Add tests for `light.date`, `date_from_grib` and `lon_at_hour` (new reference images only).

## Decisions for the maintainer

### AP9: frame counts and tests (A1)

**Question.** Should glgrib compute the number of images, and should the tests cover their whole
timeline?

- **Option a**: `--render.offscreen.frames 0` means "the whole timeline": the largest of
  `travelling.frames + 1` and `(N − 1) interpolation.frames + 1`, and 1 without animation.
  Today 0 renders nothing, so no use is broken.
- **Option b**: fix the tests: `travelling.frames 71` and `interpolation.frames 71` give 72 images
  from start to end. The 72 images of both tests change. Give the test `offscreen` one cloud
  layer, or interpolate between the three: its 36 images change.

**Recommendation**: both a and b.

### AP10: precedence of animations (A5)

**Question.** What should happen when two animations drive the same value?

- **Option a**: keep the rules, document them in the help, and print one warning at setup:
  travelling over `lon_at_hour` over `rotate_earth`; a date over `light.rotate` and over the moves
  by hand.
- **Option b**: make `light.rotate` with a date advance the date instead (`rate` in minutes per
  frame), so that the sun keeps the right latitude; reject `rotate_earth` with `lon_at_hour`.

**Recommendation**: a now; b if time-lapse of the sun is wanted. No test image changes.

### AP11: rotation direction and start (A10)

**Question.** Should `rotate_earth` turn the globe the real way, and should rotations start after
the first image?

- Change the sign of `rotate_earth` (or document that a positive rate turns it westward). No test
  uses it.
- Wrap the light and view longitudes into [−180, 180): no image changes.
- Start the rotations after the first image: the 36 images of `offscreen` and `citylight` shift by
  one step (10°).

**Recommendation**: change the sign and wrap; start after the first image, accepting the new
references of the two tests.

### AP12: palette range for an interpolation (A11)

**Question.** Which range should the palette use during an interpolation, when the user gives none?

- **Option a**: the range of all the time steps, read once at setup: colours are stable.
- **Option b**: keep the range of each frame (today), and document it.

**Recommendation**: a. The test `interpolation` takes its range from the preferences and does
not change.

### AP13: which layers the light darkens (A13)

**Question.** Should contours, streamlines, particles and observations be lit?

- **Option a**: light every field and geopoints layer, but not the overlays (coast, borders,
  grid, cities, labels), with `--field[i].light.off` to opt out. Tests that change: `tharmonic1`
  (contours with light), and any test with light and streamlines or particles (none today).
- **Option b**: keep today's choice and document the list.
- **Option c** (independent): add `--scene.light.twilight` (a width in degrees) to draw a sharp
  day/night boundary instead of the Lambert shading.

**Recommendation**: a, with c as an option off by default.

### AP14: file numbers off screen (A12)

**Question.** Should `%N` be the frame number off screen?

**Recommendation**: yes, in `Batch::run` and `WindowOffscreen::run`: `%N` = frame number, files
overwritten; keep the skipping counter for snapshots taken by hand. `runtest.pl` deletes the
old `TEST*.png` before each test, so no test changes.

### AP15: keys of the light (A14)

**Question.** Which keys should move the light? Ctrl + arrows belong to the camera.

**Recommendation**: Ctrl + Shift + arrows; or remove the four functions and keep Ctrl + click.

### AP16: travelling path and pace (A18)

**Question.** Should the travelling follow a great circle, with a geometric zoom and easing?

- Slerp between the two positions on the sphere, `fov = fov1 (fov2 / fov1)^a`, and an optional
  `--scene.travelling.ease.on` (smoothstep on `a`).
- In a window, an optional time base (`--scene.fps`) so that rates are per second.

The 72 images of `travelling` change with the path and the zoom. **Recommendation**: great
circle and geometric zoom; easing and time base as options off by default.

## Order

1. AP1, AP4, AP5, AP6 and AP8: small, independent, no image change (except new tests). One PR.
2. AP2 and AP3 together: they touch the same loop; check with `runtest.pl` that no image changes.
3. AP7 (sun), then the new tests of AP8 that use dates.
4. After the decisions: AP9 with AP11 and AP16 (they all renew the references of the animation
   tests, once), then AP12, AP13, AP10, AP14 and AP15.
