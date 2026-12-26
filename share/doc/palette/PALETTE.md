---
title: "glgrib palettes and colour bar: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

A palette turns a value into a colour. In glgrib, `glGrib::Palette` (`Palette.h`, `Palette.cc`,
562 lines) builds a table of `ncolors` RGBA entries (256 by default) from the options
`--field[i].palette.*`. The table comes from a palette stored by name in `glGrib.db`, from one of
four built-in names, or from colours and thresholds given by the user. The table is sent to the GPU
as a shader storage buffer, and each shader looks up the colour of a value in it. The CPU looks up
colours too, with `Palette::getColor`, for contour lines and isofill classes. `glGrib::Colorbar`
(`Colorbar.h`, `Colorbar.cc`, 243 lines, shaders `COLORBAR.vs/fs`) draws the palette of the
current field as 256 bands on the left of the window, with labels.

The design is simple and fast, and most images are right. The weaknesses are in the edges:

- inconsistent options read outside the tables, and some crash;
- the colour bar format can crash glgrib;
- the default rainbow is broken;
- two built-in names silently lose their fixed range;
- the colour of a value is computed in eight places, with three different conventions.

Part 1 documents the code. Part 2 lists the problems, each reproduced by `tools/run.sh` (output
in `tools/run.out`) or `tools/render.sh` (figures) on master. Part 3 proposes fixes.

| # | Problem | Severity | Fix |
|---|---------------------------------|--------|--------|
| C1 | Inconsistent palettes read outside the tables: a user min below the first threshold, more thresholds than colours + 1, `generate.levels` without `rainbow.on`, `ncolors` below 3 give random colours; a fixed palette without thresholds crashes | high | small |
| C2 | Colour bar format: `%s` crashes glgrib, a long format aborts it (buffer of 32 characters), `%d` prints garbage | high | small |
| C3 | Rainbow palettes in the default direction (indirect) give black and invalid colours | high | small |
| C4 | `cold_hot_temp` (253.15..313.15 K) and `cloud` (0..100) lose their fixed range: they behave as `cold_hot` and `cloud_auto` | medium | small, changes images |
| C5 | Three conventions to map a value to a colour: the raster rounds, `getColor` (contours, isofill) truncates, the colour bar uses equal bands; with few colours, the three disagree by up to one class | medium | medium |
| C6 | Points, tracks, streamlines and particles ignore the thresholds of a fixed palette | medium | small with C5 |
| C7 | Colour bar of a fixed palette without `linear.on` (the default): colours drawn with equal heights, labels at their value, so labels and colours disagree | medium | small |
| C8 | Colour bar geometry: 2 pixels too high at the top, a transparent band at the bottom, no frame so it merges with the field | low | small |
| C9 | Colour bar not rebuilt when only `scale`, `offset`, `linear` or the inner thresholds change | low | small |
| C10 | The last colour of a gradient is never reached (white gives `#fcfcfc`) | low | small |
| C11 | Short stored palettes (205 of 338) are stretched into gradients; a transparent colour darkens its neighbours; some entries do not match their names; the stored missing colour is never used | low | decision |
| C12 | Code: `Palette` needs an OpenGL context, opens `glGrib.db` for each palette, carries dead code; no list of palette names, no reverse, no missing colour option | low | medium |

# Part 1: how palettes work

## 1.1 Options

`OptionsPalette` (`Options.h`) is included in every field (`--field[i].palette`), in the points of
the geopoints (`--geopoints[i].points.palette`) and in `Points`:

| Option | Default | Meaning |
|---|---|---|
| `name` | `default` | palette of `glGrib.db` or built-in name; checked since PR #38 |
| `min`, `max` | unset | range of values mapped onto the palette; unset: range of the field |
| `colors` | none | user colours; when given, `name` is ignored |
| `values` | none | user thresholds |
| `ncolors` | 256 | size of the table, entry 0 included (entry 0: missing value) |
| `fixed.on` | off | classes delimited by the thresholds, looked up in the shader |
| `linear.on` | off | colour bar with equal heights for the classes |
| `rainbow.on`, `rainbow.direct.on` | off | colours between the first and the last colour, turning around the hue circle |
| `generate.on`, `generate.levels` | off, 10 | thresholds generated between the first and the last |
| `scale`, `offset` | 1, 0 | labels of the colour bar: `offset + value × scale` |

The colour bar has its own options, `--colorbar.*`, shared by all the fields: `on`, `font`,
`format` (`%6.4g`), `levels.number` (11), `levels.values`, and `position` (`xmin` 0.08, `xmax`
0.18, `ymin` 0.05, `ymax` 0.95, in window fractions).

## 1.2 Kinds of palettes

`Palette::Palette (opts, min, max)` receives the options and the range of the field, and calls
`createByOpts`, then `computergba_255`. The kind of palette depends on the options:

| Kind | Options | How the colours are made |
|---|---|---|
| stored | `name` found in table `PALETTES` of `glGrib.db` | `hexa` column: 8 hexadecimal digits per colour, the first one for missing values; 338 palettes, 133 of 255 colours, 205 of 1 to 73 colours |
| built-in | `name` = `cold_hot`, `cold_hot_temp`, `cloud`, `cloud_auto`, or not found | gradient of 2 or 3 colours (blue white red, transparent white to white, black to white) |
| gradient | `colors` and as many `values` | colour interpolated between the thresholds (`createGradient`) |
| discrete | `colors` and one more `values` (or no `values`: evenly spaced) | class colours sampled on the range (`createDiscrete`) |
| fixed | discrete and `fixed.on` | one entry per class; the shader looks up the thresholds (`fixedPaletteClass`) |
| rainbow | `rainbow.on` | `createRainbow` fills the colours between the first and the last, by interpolating hue, saturation and value; then discrete |

Each kind but fixed ends in a list `rgba` of colours. `computergba_255` then interpolates that
list linearly into the table `rgba_` of `ncolors` entries. Entry 0 is the missing colour,
entries 1 to `ncolors − 1` span the range `[min, max]`. A fixed palette keeps one entry per class,
and its thresholds go to a second buffer.

The range is `palette.min` and `palette.max` when given. Otherwise it is the first and the last
threshold, or else the range of the field. A constant field gets a widened range so that it takes
the middle colour (`widenRange`).

## 1.3 Looking up a colour

`Palette::set` binds the table (buffer 33) and the thresholds (buffer 34). It also sets the
uniforms `rgba_size`, `rgba_fixed` and `rgba_nvalues`. The fields add `palmin` and `palmax`. The
lookups are:

| Where | Used by | Formula (x = (v − min) / (max − min)) |
|---|---|---|
| `enlight.h`, `paletteColor` | raster of scalar, vector norm, vertical sections | index `round (1 + (n − 2) x)`; smooth: mix of the two neighbours; fixed: binary search of the thresholds |
| `POINTS.fs`, `TRACK.fs` | points, geopoints, tracks | `int (1 + (n − 2) x)` (truncation), no fixed palette |
| `STREAM.fs`, `PARTICLE.fs` | streamlines, particles | `1 + int ((n − 2) x)`, no fixed palette |
| `Palette::getColor`, `getColorIndex` | contour colours, isofill classes, colour bar (linear) | `int (1 + (n − 2) x)`; fixed: linear search |
| `Colorbar::updateNonLinear` | colour bar | band i of 256 takes entry `1 + i (n − 1) / 256` |

Here n is `ncolors`.

## 1.4 The colour bar

`Colorbar` is an `Object2D` that `Scene` draws when the current field, or else the geopoints,
uses a colour bar. `Scene::updateColorbar` passes it the palette of that field at each frame.
`Colorbar::update` returns at once if the palette is equal to the last one (`Palette::operator==`
compares `min`, `max`, the missing colour and the table).

The bar is made of 256 quads, from `ymin` to `ymax`. The vertex shader computes their position
from `gl_VertexID`. The fragment shader takes, for band `rank`, the colour of entry
`rank2rgba[rank]`, which is a uniform array of 256 integers. There are two layouts:

- **Linear** (`linear.on` and as many thresholds as colours + 1): the thresholds are evenly spaced
  along the bar. The colour of each class is `getColorIndex` of its middle value.
- **Non-linear** (all other cases): the labels sit at their value along the bar. They are the
  `colorbar.levels.values` when given, else the thresholds of the palette within the range, else
  `levels.number` evenly spaced values. The bands follow the table entries in order.

The labels are printed with `sprintf (char[32], format, offset + value × scale)`, padded to 6
characters, and drawn by a `String2D` on the left of the bar.

## 1.5 Palettes in the program

- **Fields.** Each field builds its palette in `setup`, from its options and its range: scalar,
  vector, contour, isofill and vertical use the range of the values, streamlines and particles
  use 0 to the maximum norm. `Field::setPaletteOptions` rebuilds the palette for the shell
  (`set --field[0].palette...`).
- **Preferences.** The preferences of `glGrib.db` give a palette to known fields (40 of 51 entries
  set `palette.name`, 5 set fixed palettes for precipitation). Ctrl-S ("Save current palette")
  saves all the options of the current field, not only its palette.
- **Diffs.** `--diff` and batch diffs use `cold_hot`.
- **Shaders.** The table is a shader storage buffer, so the palette needs OpenGL 4.3. Each
  `Palette` creates its two buffers in its constructor.

# Part 2: problems

`tools/run.sh` builds `tools/probe.cc`. The probe creates palettes from options, with an EGL
context, and prints the colours of some values twice: as given by `getColor`, and as looked up in
the table by the formula of the raster shader. It also runs glgrib with a few colour bar formats.
`tools/render.sh` makes the figures, from the 850 hPa temperature (`t850.grb`) and the wind of
`data_uv.grib` over Europe.

## C1: inconsistent palettes read outside the tables

The sizes of `colors` and `values` are never checked against each other, and neither are `min`
and `max` against the thresholds:

- **Discrete palette, user min below the first threshold.** `createDiscrete` takes `colors[j−1]`
  with j = 0 for the values below the first threshold. It reads the element before the vector.
  The probe gives `#00004100` (transparent) for values 0 and 5, and the bytes change from run to
  run.
- **More thresholds than colours + 1.** The classes beyond the colours read after the vector, and
  the probe prints colours with components over 255 (`#5b603b80731434`). A fixed palette with too
  many thresholds also makes the shader read entry `rgba_[3]` of a table of 3.
- **`generate.on`** creates `generate.levels` thresholds but no colours. Without `rainbow.on`, the
  palette is discrete with too many thresholds, as above.
- **`ncolors` 1** reads `rgba_[1]` from a table of one entry. 2 gives a single colour, and 3 gives
  two colours, with the CPU and the shader disagreeing at mid-range.
- **A fixed palette without thresholds** (`--palette.colors red green --palette.fixed.on`) calls
  `values.front ()` on an empty vector: **segmentation fault**.

## C2: format of the colour bar labels

`Colorbar::createLabels` calls `sprintf (tmp, format, value)` with `char tmp[32]` and the
`--colorbar.format` given by the user:

| Format | Result |
|---|---|
| `%6.4g` (default) | labels |
| `%s` | segmentation fault (exit status 139) |
| `%40.30f` | `*** buffer overflow detected ***`, abort (exit status 134) |
| `%d` | runs, labels are garbage (a float passed for an int) |

A format given on the command line, or stored in preferences, can thus crash glgrib.

## C3: rainbow in the default direction

`createRainbow` interpolates the hue from the first colour to the last. With `rainbow.direct.on`
the hue goes up, and by default it goes down: `h2` is lowered by 360 until it is below `h1`. From
red (0°) to blue (240°), the hue then runs from 0 to −120. The intermediate hues are negative, and
`fmod` keeps their sign. `hsva2rgba` then computes `int (h / 60) % 6` = 0 or −1: −1 matches no
case and gives black, and 0 with a negative fraction gives negative components (`#ffffff81` in
the probe, a green of −127). Figure 1 shows the result: red, two black classes, blue, where red,
magenta, purple, violet and blue were expected. The direct rainbow is right. With 2 thresholds,
`rainbow.on` does nothing: the palette is a gradient in RGB (red, purple, blue).

![Rainbow from red to blue with 6 thresholds: the default (left) gives black classes; the direct direction (right) is right.](fig/c3_rainbow.png)

## C4: built-in palettes with a fixed range

`createByName` builds `cold_hot_temp` on 253.15..313.15 K and `cloud` on 0..100, with a nested
call to `createByOpts`. On return, the outer `createByOpts` executes `opts = o` and then
`setMinMax (min, max)`. That throws away the range of the inner palette, and the table is spread
over the range of the field. The probe shows identical colours for `cold_hot_temp` and `cold_hot`,
and for `cloud` and `cloud_auto`:

```
cold_hot_temp, field 270 .. 290 : palette range 270 .. 290, 280 K white
cold_hot,      field 270 .. 290 : palette range 270 .. 290, 280 K white
```

The tests work around it: 9 of the 15 tests that use `cold_hot_temp` give it an explicit range
(`--palette.min 253.15 --palette.max 313.15`, or 294..296). Fixing the range changes the images of the tests that rely on the current
behaviour: `t1198_3l` and `t1798_3l` draw cloud covers between 0 and 1 with `cloud`, and would
become almost transparent with the range 0..100.

The construction works by accident in another place. `defp` makes thresholds at `min + (max −
min) i / n` instead of `i / (n − 1)`, so white falls at a third of the range. The table is then
stretched over the full range, which puts white back in the middle.

## C5: three conventions to map a value to a colour

With n entries (n − 1 colours), the raster rounds `1 + (n − 2) x`. So the first and the last
colour cover half a class each: with 5 colours, index 1 is used for x < 1/8 and index 5 for
x > 7/8. `getColor` truncates the same number, so index 5 is reached only at x = 1. The colour bar
draws 5 equal bands. For `--palette.name jet --palette.ncolors 6` on 250..300 K, the boundaries
are:

| Lookup | Boundaries between the 5 colours (K) |
|---|---|
| raster (`enlight.h`) | 256.25, 268.75, 281.25, 293.75 |
| `getColor` (contours, isofill) | 262.5, 275, 287.5, never the last colour |
| colour bar | 260, 270, 280, 290 |

![Same palette (jet, 5 colours, 250..300 K): the raster (left) shows the dark red of the last colour over the Sahara; isofill (right), which takes its colours from getColor, never uses it; the colour bar agrees with neither.](fig/c5_ncolors.png)

With the default 256 entries, the shift is at most one entry in 254, invisible. It shows when
`ncolors` is used to get a few classes, and in the stored palettes of few colours (C11).
`POINTS.fs`, `TRACK.fs`, `STREAM.fs` and `PARTICLE.fs` truncate like `getColor`. So a point and
the raster under it can differ by one colour.

## C6: fixed palettes ignored by points, tracks, streamlines and particles

Only `enlight.h` (raster, vector norm, vertical sections) and the CPU lookups handle fixed
palettes. The other four shaders treat the table as evenly spaced over `[palmin, palmax]`. With
thresholds 0, 5, 10 and 40 m/s, the streamlines are blue (0–13.3 m/s) and green (13.3–26.7) where
the colour bar and the raster under them say green (5–10) and red (above 10):

![Wind with a fixed palette (blue below 5 m/s, green to 10, red above): streamlines (left) and norm (right).](fig/c6_stream.png)

## C7: colour bar of a fixed palette without `linear.on`

`updateNonLinear` gives each entry of the table the same height. For a fixed palette, that is one
band per class. The labels are placed at their value. With thresholds 250, 270, 275, 280 and
300 K, the four classes are drawn with equal heights, while the labels 270, 275 and 280 sit at 40, 50
and 60 % of the height of the bar. The colours do not match the labels. `linear.on` gives a correct bar,
with evenly spaced labels. The 5 precipitation preferences of `glGrib.db` set `linear.on`. Every fixed palette with uneven
thresholds and without `linear.on` gets a wrong bar.

![Fixed palette 250 270 275 280 300: default (left), the yellow class 275–280 is drawn at the heights of 275 to 287.5; with linear.on (right).](fig/c7_fixed_bar.png)

## C8: colour bar geometry

- **Top.** `COLORBAR.vs` places band `rank` at `ymin + (rank + iy) (ymax − ymin) / 255` for 256
  bands. The bar ends at `ymin + 256/255 (ymax − ymin)`, 2 pixels above `ymax` in a 600-pixel
  window (rows 28–29 of the images of C7, `ymax` at row 30).
- **Bottom.** In linear mode, `updateLinear` sets `rank2rgba[0] = 0`, the missing colour, which is
  transparent. The bottom band (rows 568–570) shows the field behind.
- **Frame.** The bar has no frame and no background. A band whose colour is the colour of the
  field around it disappears. In the jet case of C5, the yellow class 270–280 merges with the
  field. The tests use `--view.clip.xmin 0.15` to keep the field away from the bar.

## C9: colour bar not rebuilt

`Palette::isEqual` compares `min`, `max`, the missing colour and the table, but not `scale`,
`offset`, `linear` or the thresholds of a fixed palette:

```
jet == jet with scale 100 and offset 5 : 1
fixed 0 1 2 10 == fixed 0 5 8 10       : 1
fixed 0 5 8 10 == same with linear.on  : 1
```

A shell `set --field[0].palette.scale 100` changes the field's palette, but `Colorbar::update`
finds it equal and keeps the old labels. The same happens when a fixed palette changes only its
inner thresholds, or `linear.on`.

## C10: ends of a gradient

`createGradient` samples `ncolors − 2` colours at `min + (i − 1)(max − min) / (ncolors − 1)`, so
the last sample is at (n − 3)/(n − 1) of the range, not at the max. A gradient from black to white
ends at `#fcfcfc`, and `cold_hot` ends at `#ff0404`. `hsva2rgba` and the interpolations also
truncate instead of rounding. The difference is at most 3 levels of 255.

## C11: stored palettes

- **Short palettes become gradients.** 205 of the 338 palettes of `glGrib.db` have fewer than 255
  colours, from 1 to 73. Their names (`blue_red_5`, `green_magenta_6`, `grey_7`) suggest classes.
  `computergba_255` interpolates them into a gradient, so `blue_red_5` shows 5 colours and every
  mix between them.
- **Transparent colours darken.** The interpolation is done on non-premultiplied RGBA, so a mix
  with a transparent colour (`#00000000`) darkens. `blue_red_5` has a transparent middle colour,
  and at 1.5 the probe gives `#a2b6b6cb`, a grey, between light blue and transparent.
- **Entries that do not match their names.** `blue_red1_11` has 1 colour and `white_red_7` has 2.
- **Missing colour.** Every palette stores a missing colour, which is `#00000000` in all 338. No
  shader uses entry 0, because missing values are discarded. Only the bottom band of a linear
  colour bar uses it (C8).

## C12: code

- **OpenGL context.** `Palette` creates its OpenGL buffers in its constructor. Building a palette,
  even for `getColor` only, needs an OpenGL context. It cannot be tested without one: the probe
  creates an EGL context.
- **Database access.** `createByName` opens `glGrib.db` and prepares a statement for each palette,
  at each setup of a field and at each shell `set`.
- **`createByName`.** The lambda `defp` declares a local `opts` that hides the member and sets its
  `name` for nothing. The member `opts` is then overwritten by the caller (C4).
  `OptionsPalette::defaultMin` and `defaultMax` duplicate those of `Palette`.
- **Eight lookups.** The value-to-colour mapping is written eight times (section 1.3). Each new
  kind of palette must be added to each of them, which is how C5 and C6 happened.
- **Missing features.**
  - There is no way to list the palette names. The 338 names are only in `glGrib.db`, and the
    error of PR #38 says so without listing them.
  - There is no `reverse` option.
  - There is no missing colour option. `scalar.discrete.missing_color` exists only for discrete
    scalar fields.
  - The colour bar is vertical only, on the left, without a title or units.

# Part 3: proposals

## P1: check the palette (C1)

Check the options in `createByOpts`, and throw an error that names the option:

| Case | Rule |
|---|---|
| fixed | `values.size () == colors.size () + 1` |
| discrete | as many thresholds as colours + 1, or none |
| gradient | as many thresholds as colours |
| `generate.on` without `rainbow.on` | error, or generate the colours too (to be decided) |
| `ncolors` | `DESC_R (ncolors, 3, 65536)` |
| `min` below the first threshold, `max` above the last | first and last colour, not an error |

`Field::create` already catches a `std::runtime_error` thrown during setup. It prints
"Cannot load field" with the message and skips the field, or stops with `--field[i].fatal.on`. So
a bad palette would give a clear message instead of random colours or a crash.

## P2: safe colour bar format (C2)

Accept a format with exactly one conversion among `e f g E F G a A`, with flags, width and
precision, and with `%%` allowed. Check it when the option is read, with a `checked string`
wrapper like `OptionPaletteName` from PR #38. Print the labels with `snprintf` into a buffer of
the needed size.

## P3: fix the rainbow (C3)

Bring the hue back into [0, 360) with `h − 360 floor (h / 360)` instead of `fmod`. Round the
components in `hsva2rgba`. With 2 thresholds, make `rainbow.on` generate the colours of
`generate.levels` classes, or report that it does nothing.

## P4: built-in palettes with a range (C4)

**Decision needed.** Make `cold_hot_temp` and `cloud` keep their range when the user gives none,
as their names promise. This changes the images of the 6 tests that use `cold_hot_temp` without a
range (`glob01`, `guyane`, `interpolation`, `isofilltemp`, `isofilllambert`, `isofill_light`), and
of `t1198_3l` and `t1798_3l` (`cloud` on values between 0 and 1). The alternative is to document both as aliases of `cold_hot` and
`cloud_auto`. Either way, `defp` should build its thresholds on `i / (n − 1)`.

## P5: one value-to-colour mapping (C5, C6)

Write the mapping once, in `palette.h`: `int paletteIndex (float val)` and `vec4
paletteColor (float val, float dval, bool smooth)`, including fixed palettes. Use them in
`enlight.h`, `POINTS.fs`, `TRACK.fs`, `STREAM.fs` and `PARTICLE.fs`. Make `getColor` and
`getColorIndex` use the same formula, and the colour bar call `getColorIndex`.

The formula should split the range into n − 1 equal classes: `1 + floor ((n − 1) x)`, clamped to
[1, n − 1]. Then the raster, the contours, isofill and the colour bar agree, and each colour covers
the same width. With 256 entries the images change by at most one entry of the table (most tests
unchanged within noise); with few colours they change visibly, to what the colour bar shows.

## P6: colour bar from the classes (C7, C8)

- **Bands by value.** Compute `rank2rgba` from the value of the middle of each band with
  `getColorIndex`, instead of the rank of the entry. Then a fixed palette without `linear.on` gets
  bands whose heights follow its thresholds, and the labels match.
- **Geometry.** Divide by 256 in `COLORBAR.vs`, and give band 0 the first colour.
- **Frame.** Add an outline and a background, `colorbar.frame.color` and
  `colorbar.background.color`, off by default to keep the images of the tests.

## P7: compare all the inputs (C9)

Make `Palette::isEqual` compare the options that shape the palette (`OptionsPalette::operator==`
exists since PR #38) in addition to the range and the table.

## P8: exact ends and rounding (C10)

Sample the gradient on [min, max] inclusive (`(i − 1)/(ncolors − 2)`), and round in
`hsva2rgba` and in the interpolations. The colours change by at most 3 levels of 255.

## P9: stored palettes (C11)

**Decision needed.**

- **Short palettes.** Draw palettes of fewer than, say, 32 colours as classes (discrete) rather
  than gradients, or add a column `kind` to `PALETTES`. No test of `runtest.pl` uses such a palette.
- **Interpolation.** Interpolate in premultiplied alpha, so that transparent colours do not
  darken.
- **Entries.** Fix or remove `blue_red1_11` and `white_red_7`.
- **Missing colour.** Drop the stored missing colour, or make it the default of a new option
  `palette.missing` that the shaders use instead of discarding missing values.

## P10: code and features (C12)

- Split `Palette` into a table built on the CPU, testable without OpenGL, and its GPU buffers,
  created on first `set`.
- Read the `PALETTES` table once, in a cache.
- Remove the duplicate `defaultMin` and `defaultMax`, and the local `opts` of `defp`.
- Add `--palette.list`, or list the names in `--help-long palette.name`, and `palette.reverse`.
- Name Ctrl-S "Save field options".
- A title, units and a horizontal layout for the colour bar can come later.

## Order

P1, P2, P3, P7 and P8 are small, independent and change no test image (P8 changes a few by 1 to
3 levels). They can go in one PR. P5 and P6 should come together, because the colour bar must
follow the new mapping. They change some images slightly, and the tests with few colours visibly.
P4 and P9 need decisions first. P10 can follow.
