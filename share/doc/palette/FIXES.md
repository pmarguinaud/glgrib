---
title: "glgrib palettes and colour bar: fixes"
subtitle: "branch palette-fixes; decision P9 on branch palette-p9"
date: 2026-12-28
---

# Summary

This branch fixes the problems of `PALETTE.pdf` that need no decision: C1 to C3, C5 to C10, and
C12 in part, with proposals P1, P2, P3, P5, P6, P7, P8 and P10 in part. Two more problems came up
while testing, and are fixed too:

- **C13.** Palettes with classes were quantised into the table, so classes narrower than one entry
  took the wrong colour.
- **Halo range.** `scalar.widen.merge` packed the values with one range and unpacked them with
  another. Two are left for later
because they need a decision:

- **C4.** `cold_hot_temp` and `cloud` still behave like `cold_hot` and `cloud_auto`. Settled
  since by decision P4: both names are removed, and there are no built-in palettes left (section
  "Decision P4").
- **C11.** Short stored palettes are still drawn as gradients.

`tools/check.sh` checks each fix (41 cases, all passing). It uses `tools/probe.cc`, updated to the
new code, and a few images.

| # | Before | After |
|---|---------------------------------|---------------------------------|
| C1 | random colours or a crash for inconsistent palettes | values below the first threshold take the first colour; the other cases stop with a message |
| C2 | `%s` crashes glgrib, `%40.30f` aborts it, `%d` prints garbage | the format is checked when the option is read; labels of any length |
| C3 | default rainbow black | red, pink, magenta, violet, blue; continuous rainbow with 2 thresholds |
| C5 | raster rounds, `getColor` truncates, colour bar in equal bands | one mapping everywhere: n − 1 classes of equal width |
| C6 | points, tracks, streamlines, particles ignore fixed thresholds and the user min and max | same lookup as the raster |
| C7 | bar of a fixed palette: colours and labels disagree | bands placed by value |
| C8 | bar 2 pixels too high, transparent bottom band | exact; optional frame |
| C9 | bar not rebuilt for `scale`, `offset`, thresholds, `linear` | rebuilt |
| C10 | white ends at `#fcfcfc` | `#ffffff` |
| C12 | buffers in the constructor, one database query per palette | buffers on first use, palettes read once; `reverse.on` |
| C13 | classes quantised into 255 entries: thin classes lost | classes looked up with their thresholds |
| halos | values outside the halos unpacked as the minimum | unpacked with the range of the packing |

# Changes

## The table (C1, C5, C10)

`Palette` (`Palette.cc`, rewritten) builds its table in one pass. Entry 0 is the missing colour.
Entry k, for k from 1 to n − 1, stands for the class [(k − 1)/(n − 1), k/(n − 1)) of the range:

- **Named palettes** (`glGrib.db` and built-in) spread their colours evenly over the range, with
  the first and the last colour exactly at both ends.
- **Gradients** (as many thresholds as colours) interpolate between the thresholds, with the first
  and the last colour exactly at both ends.
- **Palettes with classes** (one more threshold than colours), with or without `fixed.on`, keep
  one entry per class. The shaders look up the class of a value with its thresholds, as they did
  for fixed palettes (C13). Values below the first threshold take the first colour, and values
  above the last threshold take the last colour.

The previous code sampled the colours once, then interpolated the samples into the table. That
blurred the boundaries of the classes over one entry, and never reached the last colour. Worse, a
class narrower than one entry, (max − min)/255, could vanish or take the colour of its neighbour.
In `southamerica` (precipitation from 0 to 0.25 m), the classes 0–0.0005, 0.0005–0.001 and
0.001–0.002 all fell within the first two entries. In `wind4`, the class −0.00011..−0.00009 was
drawn light blue in the colour bar instead of green. `fixed.on` now only makes the number of
thresholds mandatory.

More colours than classes was accepted silently: the extra colours were not used. It is still
accepted, with a warning. `tempcontour` was such a case: its 2 unused colours are removed from the
test, and the image is unchanged.

The options given back by `Palette::getOptions` are the options given, with the range used. They
end up in snapshots and in the preferences saved by Ctrl-S. Generated thresholds, rainbow colours
and reversed colours are kept apart, so reading the options again gives the same palette. Before,
the generated values and colours were written back into the options.

Inconsistent options now stop with a message, through `Field::create` ("Cannot load field: ...")
or the shell:

```
Fixed palette : 2 colours need 3 values, not 4
Palette : 2 colours need 2 values (gradient) or 3 values (classes), not 5
Palette : values must be in increasing order
Palette : generate.levels 5 needs rainbow.on, or 4 or 5 colours, not 2
```

The parser also checks two ranges:

- `--palette.ncolors` goes from 3 to 65536.
- `--palette.generate.levels` goes from 2 to 65536.

A fixed palette without thresholds gets classes evenly spaced over the range, like a discrete
palette. Before, it crashed.

## One mapping (C5, C6)

`shaders/include/palette.h` now declares `palmin` and `palmax`, which `Palette::set` sets, and
holds the lookup:

```glsl
int paletteIndexFrac (float x)   // clamp (1 + floor ((n - 1) x), 1, n - 1)
int paletteIndex (float val)     // fixed: class of the thresholds; constant: n / 2
vec4 paletteColor (float val)
```

`enlight.h` (raster, vector norm, vertical sections), `POINTS.fs`, `TRACK.fs`, `STREAM.fs`,
`PARTICLE.fs` and `COLORBAR.fs` use it. `Palette::getColorIndex` computes the same index on the
CPU, and `getColor` returns the colour of that entry. So the raster, contours, isofill, points,
streamlines and the colour bar give the same colour to a value.

The smooth raster (`scalar.smooth.on`) blends the two entries nearest to the value, between the
middles of the entries. Fixed palettes keep their blend of one pixel at the thresholds.

`STREAM.fs` and `PARTICLE.fs` used the norm divided by its maximum, so they ignored `palette.min`
and `palette.max`. They now use the range of the palette, like the other shaders. In
`stream_eurat01`, the palette goes from grey at 0 to green at 40 m/s, and the strongest winds,
around 25 m/s, were drawn green: they are now between grey and green.

## The rainbow (C3)

The hue is brought back to [0, 360) with `h − 360 floor (h / 360)`, and the components are
rounded. With two thresholds, `rainbow.on` makes a continuous rainbow: a gradient of 64 colours.

## The colour bar (C2, C7, C8, C9)

- **Format.** `colorbar.format` has a new type, `OptionNumberFormat`. Its check accepts text with
  exactly one conversion among `e f g E F G a A`, with flags, width and precision, and `%%`. A bad
  format is rejected by the parser:

  ```
  Option --colorbar.format: format needs one conversion among e f g E F G a A (eg %6.4g)
  ```

  The labels are printed with `snprintf` into a buffer of the needed size.
- **Bands.** Each of the 256 bands takes the colour of the value of its middle (`getColorIndex`).
  In the linear layout, each band takes the colour of its class. A fixed palette without
  `linear.on` thus shows classes whose heights follow the thresholds, in agreement with the labels.
- **Geometry.** `COLORBAR.vs` divides by 256, and the bottom band is no longer transparent.
- **Frame.** New options `colorbar.frame.on`, `colorbar.frame.color` (white) and
  `colorbar.frame.width` (0.002 of the window height) draw a rectangle under the bar. The frame is
  off by default.
- **Refresh.** `Palette::isEqual` compares the thresholds, `fixed`, `linear`, `scale`, `offset`
  and the number of colours, in addition to the range and the table.

## Code (C12)

- The OpenGL buffers are created by the first `Palette::set`, so a palette can be built and
  queried without an OpenGL context.
- The colours of the named palettes are read from `glGrib.db` once per name, then kept in a cache
  protected by a mutex.
- `Palette::defaultMin` and `defaultMax` call those of `OptionsPalette`. The nested `createByOpts`
  of the built-in palettes and `computergba_255` are gone. `Palette.h` includes less.
- New option `palette.reverse.on` reverses the colours.
- Ctrl-S is described as "Save field options".
- `ShellRegular.cc` now includes `<fstream>`, which it used without including.
- A shell `set` that gives an inconsistent palette prints "Palette not changed", and keeps the
  palette. When a field is loaded, the message goes through `Field::create`.

## Halo range

`FieldScalar::setup` saved the metadata of the field, then `mergeRegion` (`scalar.widen.merge.on`)
extended its range to the merge value (−1 in `mpihalo1` and `mpihalo3`). The values were packed
with the extended range, but the shader unpacked them with the saved one, so −1 came back as the
minimum of the field, 1. In `mpihalo3` this went unnoticed only because the old table gave the
value 1 the transparent colour of the class below 1. The exact lookup showed it: the whole globe
turned red. The saved metadata now take the extended range.

Not done: a list of the palette names (`--palette.list`), a title and units for the colour bar,
and a horizontal colour bar.

# Figures

The figures of `PALETTE.pdf`, made again by `tools/render.sh` with the branch (bottom rows).

![C3: rainbow from red to blue. The default direction now goes through magenta.](fig/fixes/c3_rainbow.png)

![C5: jet with 5 colours. The raster and isofill now agree with each other and with the colour bar. The captions are those of the master figures.](fig/fixes/c5_ncolors.png)

![C6: streamlines with a fixed palette now take the colours of the norm.](fig/fixes/c6_stream.png)

![C7, C8: fixed palette 250 270 275 280 300. Without linear.on, the bands now follow the thresholds and the labels.](fig/fixes/c7_fixed_bar.png)

![C13: southamerica. The thin classes of small precipitation are now drawn with their colours.](fig/fixes/c13_classes.png)

# Rendering

All 207 tests were rendered with the branch, and compared with the render of master. No test
failed. The only new warning is that of `tempcontour`, whose test line is corrected. Of the 206
tests that make images:

| Images | Tests | Cause |
|---|---|---|
| identical | 49 | |
| colours within 3 % | 74 | one mapping (C5) and exact ends (C10): a shift of at most one entry of 255 |
| up to 300 pixels beyond 3 % | 49 | the colour bar: 2 rows at the top, the bottom band (C8) |
| more | 34 | see below |

The 34 tests that differ more:

- **Noise.** `streammotion`, `palette_values`, `palette_values_grad` and `mpihalo` vary from run
  to run on master too.
- **User range of streamlines and particles (C6).** `stream_eurat01`, `stream_glob025`,
  `stream_lambert`, `particle_glob025` and `particle_lambert` all give `--min 0 --max 40`.
- **Exact classes (C13).** `wind4`, `southamerica`, `contour5`, `contour9`, `shading`, `sst`,
  `windlatlon`, `windaustralia3`, `z500t850`, `joachim` and `tempcontour`.
- **Colour bar of fixed palettes (C7, C8).** `ptypefixed`, `ptypenearest`, `precipfixed`,
  `precipeurope`, `fixedpaltemp`, `fixedpalscalsmooth` and `fixedpalscalrough`. The band edges move
  by the 2 rows of the bar fix.
- **Gradients of named palettes (C10).** `verticalrelief`, `orography_height`,
  `glob025verticaltke`, `contour_height`, `verticaltkelevel`, `roughvertical` and `wirevertical`.
  The last colours of `topo` and of the other named palettes are now reached.

`mpihalo3` differs only by its colour bar, after the halo fix.

**Reference images.** The 124 images of `share/doc/glgrib/samples` that differ from the new render
by more than 3 % are updated: 72 PNG files, plus the animated GIFs of 3 particle tests. The tests
that vary on master (`mpihalo`, `particle_stream`, `streammotion`, `ssmigeopoint*`) keep their
references. The 175 images that differ by less than 3 % keep theirs: updating them would add 84
MB for shifts of one level.

# Decision P4

The maintainer chose to remove the built-in palettes (2026-12-25). Three changes follow.

## `cold_hot_temp` and `cloud` removed

Because of C4, `cold_hot_temp` and `cloud` drew exactly like `cold_hot` and `cloud_auto`: the
same colours, spread over the range of the field or over the range given by the user. The two
names are gone, and every use is switched to `cold_hot` or `cloud_auto`:

- `scripts/runtest.pl`: 12 lines with `cold_hot_temp` (15 uses), 2 lines with `cloud` (6 uses);
- the preferences of `glGrib.db`: `SURFNEBUL.TOTALE` and `SURFTEMPERATURE` in `CLNOMA2OPTIONS`,
  and four rows of `GRIB2OPTIONS` (total cloud cover 0 6 1, temperature 0 0 0, 192 128 235 and
  2 3 18), with their ranges unchanged;
- `README.md`, the test pages of `share/doc/glgrib` (`CLOUD.md`, `GLGRIB.md`, `ISOFILL.md`,
  `MISC.md`, `MPI.md`, `SCALAR.md`), `scripts/graphics/halo2.sh`, and the tools of the isofill and
  scalar reports.

The reports themselves (`PALETTE.md`, `OPTIONS.md`, `run.out`) keep the old names, since they
describe the code of their time. `attic/glgribdb.sql` is left as it is. The Tk palette picker
reads table `PALETTES`, so it now lists `cold_hot`, `cloud_auto` and `default` too.

An unknown name stops glgrib with the message of the option parser (exit status 1):

```
Failed to parse options : Option --field[0].palette.name : `cold_hot_temp' is not a valid
PALETTE-NAME (unknown palette cold_hot_temp : not in table PALETTES of glGrib.db)
```

A name that gets past the parser but is missing from `glGrib.db` (the default `default`, the
palette of the diff mode, or a database without the row) stops the loading of the field with
`Cannot load field : Unknown palette NAME : not in table PALETTES of glGrib.db`. There is no
silent fallback any more: before, any unknown name gave black to white.

## `default`, `cold_hot` and `cloud_auto` in `glGrib.db`

The three palettes are now ordinary rows of table `PALETTES`, with the missing colour first like
the other rows:

| Name | `hexa` | Colours |
|---|---|---|
| `default` | `00000000 000000ff ffffffff` | black, white |
| `cold_hot` | `00000000 0000ffff ffffffff ff0000ff` | blue, white, red |
| `cloud_auto` | `00000000 ffffff00 ffffffff` | transparent white, white |

(spaces added here for reading). `namedColors` (`Palette.cc`) has lost its built-in lists, and
`OptionPaletteName::check` (`Options.cc`) its list of built-in names: only `none`, which means no
palette (points of one colour), is accepted without the database; it takes the colours of
`default`, as before. `default` stays the palette of a field that has none, and `cold_hot` that
of the diff mode (`Batch.cc`, `WindowDiffSet.cc`). `share/glgrib/glGrib.db` is a tracked file,
not a link; the change of its dump is in `glGrib.db.p4.diff`.

## Thresholds on i / (n − 1)

C4 ended on `defp`, which placed the colours of a built-in palette at `min + (max − min) i / n`.
`defp` and the nested palette went away with the rewrite of `Palette.cc` (section "Code"): the
colours of every named palette are placed by `createTable (true)`, where entry k takes the
position (k − 1)/(n − 2) of the colours, so the colour i of nc sits at i / (nc − 1) of the range,
the first and the last exactly at both ends. Nothing is left to change, and no image changes:
white falls in the middle of `cold_hot` (entry 128 of 256, and 280 K on 270..290 K in the probe).

## Checks and images

`tools/check.sh` has 12 new checks (50 in all, all passing):

- `cold_hot_temp` and `cloud` are rejected by the probe and by glgrib (status 1, message);
- no option of `glGrib.db` uses them any more; `glGrib.db` is a file;
- the tables of `default`, `cold_hot` and `cloud_auto` (256 and 5 entries, reversed or not, and
  `getColor` at 7 values) are identical to `tools/p4-tables.ref`, made with the built-in
  colours before the change;
- with a copy of `glGrib.db` without the row, in the current directory (searched first),
  each of the three palettes gives the error;
- the diff mode (`--diff.path`) gives the same image as the difference drawn with `cold_hot`,
  and the error when `cold_hot` is not in the database.

All 207 tests were rendered again and compared with the render of the branch before P4. No test
failed. 191 of the 206 tests that make images are identical, among them 16 of the 17 tests whose
command line changed (`glob01`, `guyane`, `interpolation`, `isofill`, `isofillwire`,
`isofilltemp`, `isofilllambert`, `isofill_light`, `myproc`, `myproc22`, `myprocpoints`,
`mpitrans`, `mpihalo1`, `mpihalo2`, `t1198_3l`, `t1798_3l`) and the diff tests; the 17th is `mpihalo`. The 15 others are
the known noise: `mpihalo` (random partition) and `streammotion`, `citylight`, `ptypefixed` (48
pixels), `palette_values`, `palette_values_grad`, and 9 tests by 1 to 7 pixels.
`particle_latlon` differed in frames 1 to 19 in the full render; rendered again alone, it is
identical to the render before P4. No reference image is updated.

# Decision P9

The maintainer agreed (2026-12-28) to (a), (b) and (c) of P9, and to keep the stored missing
colour as it is (d). Branch `palette-p9`, from master 22271cda.

## (a) Palettes of classes

Table `PALETTES` has a new column `kind`, `gradient` or `classes` (`tools/p9.sql`). The 198
palettes whose name ends with a number (`blue_red_5`, `grey_7`, `brown_green_9`), sets of colours
for that many intervals, are `classes`; the 141 others are `gradient`: the 133 tables of 255
colours, and `default`, `cold_hot`, `cloud_auto` and the 5 `norway_*`. A rule on the number of
colours would have made `cold_hot` and `cloud_auto` classes.

A palette of `classes` is drawn with one class per colour, in equal intervals of the range (or
at the user values, when there is one more value than colours), like the user palettes of N
colours and N+1 values: the raster, `getColor`, the shaders and the colour bar all follow the
thresholds. `--palette.gradient.on` draws it as a gradient again. A `glGrib.db` of the user
without the column (it is searched first) reads as `gradient`, which is the drawing of before.

![blue_red_12 on t850: classes (left, the new default), and with --palette.gradient.on (right). The middle class is transparent.](fig/p9/classes.png)

## (b) Blending with transparency

The colours of a gradient are now mixed with premultiplied alpha (`mix` in `Palette.cc`): a
colour mixed with a transparent one stays that colour, more and more transparent, instead of
going dark. Red mixed half-way with `#00000000` gives `#ff000080` at entry 128 (it gave `#80000080`). Mixes
of opaque colours, and of colours that differ only by alpha (`cloud_auto`), do not change.

![palette_values_grad: master (left), branch (middle), differing pixels (right): the dark rim around the transparent class is gone.](fig/p9/premultiplied.png)

## (c) Broken palettes removed

`blue_red1_11` (one transparent black) and `blue_red1_15` (five transparent blacks) drew nothing
and are removed. `white_red_7` (2 colours), `yellow_navy_8` (7), `rainbow_black_tan_22` (21) and
`brown_green_9` (10) draw fine and keep their names: with (a) they give as many classes as they
have colours.

## (d) Missing colour

Unchanged: each palette keeps a first colour (`#00000000` in all of them), which nothing uses
since C8, so that every `glGrib.db` stays valid. The comment of `namedPalette` says so.

## Checks and images

`tools/check.sh` has 10 new checks (60 in all, all passing): the colours of `blue_red_5` as
classes at 0.5, 1.5, 2.5 (transparent) and 4.5 on 0..5, with user values, with
`--palette.gradient.on`; the premultiplied mix; the counts of `kind`; the removed palettes; a copy
of `glGrib.db` without the column.

The tests whose palettes hold colours that are not opaque (16), and a few others, were rendered
with `CHECK=1` on master and on the branch and compared exactly: all are identical except
`tharmonic3` (an overlay from `#00ff0044` to `#00000100`, now green near zero instead of dark)
and `palette_values_grad` (the rim of its transparent class); their references are updated. No
test used a palette of classes: the new test `palette_classes` (blue_red_12 on t850) does.
`citylight` (`#bbbb0000` to `#bbbb00ff`) is unchanged by (b).

*Limits.* The Tk palette picker shows every stored palette as a gradient. The `kind` of a palette
is not shown anywhere (P10 proposes `--palette.list`).
