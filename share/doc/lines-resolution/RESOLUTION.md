---
title: "glgrib line layers: a resolution option with auto (NP14 B)"
subtitle: "branch lines-resolution = coast-domain (#42) + lines-fixes (#50) + resolution"
date: 2026-12-26
---

# Summary

The line layers (`--coast`, `--border`, `--rivers`, `--departements`) get an option
`--*.lines.resolution` with the values `path c l i h f auto`:

- `path` (default): the file of `--*.lines.path`, as before. **No image changes by default.**
- `c l i h f`: that resolution letter in place of the one in the file name of `path`.
- `auto`: the resolution is chosen from the size of a pixel at the centre of the view, with
  hysteresis; at `h` and `f` only the box of the view is read, and read again when the view leaves
  it.

This is decision NP14 (B) of the line layers report (`share/doc/lines/LINES.md`); NP14 (A),
borders and rivers at `h` by default, is in #50. The branch starts with the merge of the two open
pull requests that change line reading, #42 (`coast-domain`: records outside a lat/lon box skipped
at read time, `--*.lines.fit.on`) and #50 (`lines-fixes`: lines cut at the box edge, readers
checked, `h` by default); section *Merge* records how the conflicts were resolved.

# Design

## Option and files

`OptionsLines::resolution`, declared with `DESC_C (resolution, "path c l i h f auto", ...)`: any
other value is refused by the option parser (`Option --coast.lines.resolution : 'x' is not a valid
STRING (accepted values : path c l i h f auto)`), on the command line and in the shell `set`.

The letter is substituted in the file name of `path`; the files with a letter are those of GSHHG
2.3 (`gshhs_X.b`, `wdb_borders_X.b`, `wdb_rivers_X.b`) and its shapefiles (`GSHHS_X_Ln.shp`),
recognised by the regular expression `(gshhs|wdb_borders|wdb_rivers|GSHHS)_[clihf](\.b|_L[1-6]\.shp)$`
(`Lines::pathOfResolution`). Choices:

- **`path` keeps working.** The default value `path` reads `path` as given; with a letter or
  `auto`, `path` still says *which* data set (directory, coast or borders, shapefile level) and
  the resolution says *which file of it*. `--coast.lines.path .../gshhs_i.b --coast.lines.resolution c`
  reads `gshhs_c.b`: the letter wins over the one of the path.
- **A file without a letter** (an own file, the départements, which exist at one resolution) is
  read as is, with `Warning: resolution auto ignored for the file ... (no resolution letter in its
  name)`; `auto` then never reads it again.
- **A missing file**: with an explicit letter, the read error of #50 (N7) applies (`Error: Cannot
  open Shapefile data : coastlines/shp/GSHHS_l_L1.shp`, layer switched off, glgrib goes on). With
  `auto`, the nearest resolution whose file exists is read, finer first: the GSHHG shapefiles have
  no `GSHHS_l_L1` and no `f` level, so `auto` at `l` reads `GSHHS_i_L1.shp`.

`Lines::prepare` (called first by the `setup` of each layer) computes once the options given to
the readers: the path of the resolution and the box (explicit bounds, else the box of the fields
with `fit`, else the box of the view of `auto`). The options of the layer itself are not changed,
so the shell `get`, `Scene::getOptions` (review, diff, saved options) keep `auto` and the path.
`Coast` uses the path read to find the Antarctica of a shapefile (`GSHHS_X_L5/L6.shp`).

## auto: choice of the resolution

The measure is the size of a pixel at the centre of the view, in km: `View::pixelToDistAtNadir`
over an eighth of the height of the screen (one pixel is too small for its float computations at
large zooms; one pixel if this goes off the Earth). It covers the globe (perspective and
orthographic, `view.distance`, `view.fov`, the Schmidt zoom through the frame) and the plane
projections (their scale at the centre).

**Thresholds.** GSHHG simplifies the full resolution with tolerances of 25, 5, 1 and 0.2 km for `c
l i h`. `auto` takes the coarsest resolution whose tolerance is not above the size of a pixel: the
lines are then within about a pixel of the full resolution.

| pixel (km) | ≥ 25 | 5 – 25 | 1 – 5 | 0.2 – 1 | < 0.2 |
|---|---|---|---|---|---|
| resolution | `c` | `l` | `i` | `h` (box of the view) | `f` (box of the view) |
| globe, 800 pixels high | — | fov ≥ 7.2 (default fov 20: 14 km) | fov 1.45 – 7.2 | fov 0.29 – 1.45 | fov < 0.29 |

Figure 2 shows why the threshold is not larger: at 3.1 km per pixel, `l` (tolerance 5 km) is
visibly coarser than `i`, and `i` and `h` can hardly be told apart.

**Hysteresis.** The resolution read changes only when the size of a pixel is 1.25 times past a
threshold: from `l`, `i` is taken below 4 km per pixel; from `i`, `l` is taken back above 6.25 km.
Implementation: the new level is the current one clamped between the levels that a pixel 1.25
times larger and 1.25 times smaller would give. A first read (start, shell `set` of the layer) has
no current level and uses the thresholds as they are.

## auto: box of the view

At `h` and `f`, the whole file costs 43 and 147 ms (coasts, warm) and 1.6 and 9.5 million points;
the view at these resolutions covers less than 1000 km. `auto` then reads only a lat/lon box, with
the read-time skip of #42:

- the box of the view (`Scene::getViewBox`): the lat/lon of 64 points of the edge of the screen,
  their arc of longitudes (`LonLatBox::fromPoints`, the largest gap, so across 180 works), all
  longitudes if a pole is on the screen and faces the camera; no box (whole file) if a point of
  the edge is off the Earth;
- widened by half its size, at least 1 degree (`LonLatBox::widen`);
- kept while the view stays inside it (`LonLatBox::contains`), so zooming in and small moves do
  not read again; leaving it, or another resolution, reads a new box.

The lines are cut at the edge of the box (#50), outside the screen. The box of the view applies
only when the layer has no explicit bounds (`lonmin`... win, as for `fit`) and is not fitted to a
limited-area field (`fit.on` with a field box): the box of the fields is then used at every
resolution. With `fit.on` and a global field (no field box), the box of the view is used.

## When the layers are read again

`Scene::setLinesOptions` chooses the state of `auto` (resolution, box) when a layer is set
(start, shell `set`, `fit` update). `Scene::updateLinesResolution` compares the state that the
current view gives with the one of each layer in `auto`, and sets the layer again only if it
differs. It runs:

- at each frame, from `Scene::update`, after `updateView` (mouse, keys, travelling, rotation):
  the read happens in the frame where the view changed, before it is drawn;
- in `Scene::setViewOptions`: the shell `set --view...` takes effect without a frame (EGL
  without a window has none).

With the render on demand of #41 (`windows-fixes`, WP17: a frame only when something changes), a
zoom event marks the window dirty, the next frame runs `Scene::update`, so the layer is read in
that frame; nothing else is needed. The reads happen in the render thread under the shell lock, as
the other setters; they are short enough not to need a thread (next section).

`GLGRIB_LINES_LOG=1` (environment) prints one line per read, used by the checks:

```
Lines: resolution auto h (0.556 km/pixel) file coastlines/gshhg/GSHHS_bin/gshhs_h.b
       box -7.43 1.73 43.74 51.34 points 6819 read_ms 15.6 total_ms 15.8
```

## Reader change

With a box, `GSHHG::read` now makes a single pass: the checks of the headers of #50 are made while
reading, and the first pass (count of the points to reserve the arrays) only runs without a box,
where it pays. At `f` the cost of a box is one scan of the 180 000 headers spread over 148 MB
instead of two. Without a box the reader is unchanged.

# Measurements

Read times of the readers of this branch with `share/doc/coast-domain/tools/lineread` (median of 5
warm runs, of 3 cold runs after dropping the file from the page cache), coasts level 1 and borders
class 1, as `auto` reads them; the boxes are those of `auto` around Brittany at the limits of `h`
(1 km per pixel: h view, lon -13..6, lat 41..54) and `f` (0.2 km per pixel: f view, lon
-5.5..-0.5, lat 45.5..49.5), 800 pixels high. `tools/measure.sh` prints the table.

| file | box | points | warm ms | cold ms | MB read |
|--------------------|------------|----------:|--------:|--------:|--------:|
| gshhs_c.b | globe  | 7270 | 0.6 | 1.0 | 0.4 |
| gshhs_l.b | globe  | 56336 | 2.1 | 3.4 | 2.4 |
| gshhs_i.b | globe  | 340344 | 7.6 | 21.6 | 10.4 |
| gshhs_h.b | globe  | 1626452 | 43.3 | 52.3 | 40.9 |
| gshhs_h.b | h view | 19930 | 20.9 | 32.7 | 20.0 |
| gshhs_f.b | globe  | 9453074 | 147.4 | 204.7 | 148.0 |
| gshhs_f.b | f view | 27755 | 71.7 | 104.7 | 66.2 |
| wdb_borders_c.b | globe  | 2123 | 0.3 | 0.9 | 0.2 |
| wdb_borders_l.b | globe  | 7193 | 0.3 | 1.1 | 0.3 |
| wdb_borders_i.b | globe  | 25256 | 0.8 | 1.5 | 0.8 |
| wdb_borders_h.b | globe  | 69886 | 1.7 | 2.9 | 2.1 |
| wdb_borders_h.b | h view | 1107 | 0.8 | 1.8 | 1.1 |
| wdb_borders_f.b | globe  | 384462 | 6.8 | 9.8 | 12.0 |
| wdb_borders_f.b | f view | 0 | 1.1 | 5.0 | 5.9 |

In glgrib (`total_ms` of the log: read and upload to the GPU, warm, median of 3, 800 × 800, view
centred on Brittany; coasts with all levels, borders, rivers):

| view | resolution | coasts | borders | rivers |
|---|---|---|---|---|
| fov 20 (14 km/pixel) | `l`, globe | 57 769 points, 2.8 ms | 7 193, 0.6 ms | 78 544, 4.6 ms |
| fov 5 (3.5 km/pixel) | `i`, globe | 347 484, 11.5 ms | 25 256, 1.1 ms | 216 483, 5.9 ms |
| fov 0.6 (0.42 km/pixel) | `h`, box | 7 361, 13.9 ms | 0, 0.4 ms | 1 186, 1.9 ms |
| fov 0.1 (0.07 km/pixel) | `f`, box | 15 573, 45 – 61 ms | 0, 1.1 ms | 0, 4.0 ms |
| default (`h`, globe, any view) | `h` | 1 924 105, 49.5 ms | 69 886, 2.4 ms | 584 695, 11.3 ms |

- **Worst case.** The slowest read of `auto` is a box at `f`: 45 – 72 ms warm, about 105 ms cold,
  for the coasts, the borders and rivers adding 5 ms. It happens once when zooming past 0.16 km
  per pixel, and again only when the view leaves the box. In the zoom sweep of the checks (32
  views from fov 20 to 0.05 and back) the slowest read is below 150 ms (check), and there are 8
  reads. The whole files at `f` (150 – 200 ms, 9.5 million points, 185 MB of memory) are never
  read by `auto`.
- **Globe.** `auto` reads `l` (2.8 ms) where the default reads `h` (49.5 ms): the default
  coasts, borders and rivers at `h` cost 63 ms and 2.6 million points to draw at every frame, `auto`
  8 ms and 144 000 points.
- **Threshold `h`.** A box at `h` costs 14 – 21 ms against 43 ms for the whole file; the box
  matters less than at `f` (most of the time is the scan of the 153 000 headers).

# Figures

![Gulf of Morbihan with `--*.lines.resolution auto` (coasts with lakes, borders red, rivers blue), 600 × 600: fov 20 (19 km/pixel, `l`), fov 3 (2.8 km/pixel, `i`), fov 0.6 (0.56 km/pixel, `h`, box -7.4..1.7 43.7..51.3), fov 0.12 (0.11 km/pixel, `f`, box -4.3..-1.4 46.3..48.9).](fig/zoom.png)

![Fov 4.5 at 600 pixels (4.6 km/pixel; crop): `l`, `i` (the choice of `auto`), `h`. `l` is visibly coarser; `i` and `h` are nearly the same at this scale.](fig/threshold.png)

![Lat/lon projection, fov 0.4 (0.37 km/pixel): `auto` reads `gshhs_h.b` in the box 10..14 41..45.](fig/latlon.png){width=40%}

# Tests

Three tests are added to `scripts/runtest.pl`, with their reference images; coasts, borders and
rivers with `--*.lines.resolution auto` on a white landscape:

- `coast_auto_globe`: globe, fov 20, 1200 pixels wide: `l`;
- `coast_auto_latlon`: `LATLON`, fov 2.5 over Italy: `i` (whole files);
- `coast_auto_local`: Gulf of Morbihan, fov 0.15, coasts with lakes: `f`, box of the view.

**No reference image changes.** The 118 existing tests whose options mention a line layer were
rendered with `share/doc/merge-tools/renderall.sh` after the merge (before the option), and again
with the 3 new ones at the end, and compared with the references (`compare -metric AE`):

- at the end, 246 of the 265 images are identical to the render after the merge; the 19 others
  are the tests that vary from run to run (the list of `share/doc/lines/FIXES.md`:
  `ssmigeopoints*`, `stream_*`, `ptypefixed`, `particle_stream`, `precipeurope`,
  `obstrack*`, 1 – 48 pixels, plus 1 pixel in `contourlabels`, `joachim`, `obspick`);
- against the references the differences are the same noisy tests; no test failed and there is no
  warning.

The default being `path`, the option changes nothing unless set; `check.sh` also compares the
default image with `--*.lines.resolution path` for the three layers.

# Checks

`tools/check.sh` (run from the top of the tree after the build; 67 checks, all
passing; output in `tools/run.out`) runs glgrib off screen (EGL) or with a shell script, with
`GLGRIB_LINES_LOG=1`, and checks:

1. **Option**: an invalid value is refused (exit status 1, accepted values listed); the option is
   accepted for the four layers.
2. **Default**: the files read are `gshhs_h.b`, `wdb_borders_h.b`, `wdb_rivers_h.b` (resolution
   `path` in the log); the image equals that of `resolution path`; `path gshhs_i.b` reads
   `gshhs_i.b`.
3. **Letters**: `c l i h f` read the matching files of the three layers; the letter wins over the
   one of the path; a shapefile `GSHHS_h_L1.shp` with `c` reads `GSHHS_c_L1.shp`; an own file
   without a letter is read as is with a warning; the départements: warning, one read; an
   explicit letter whose file is missing (`GSHHS_l_L1.shp`): error, layer off, exit status 0.
4. **Choice per view**: globe at fov 20, 5, 0.6, 0.1: `l`, `i`, `h`, `f` for the three layers,
   whole file at `l` and `i`, a box at `h` and `f`; 16 views from fov 40 to 0.05: the resolution
   agrees with the thresholds and the logged pixel size; plane projections (`LATLON`,
   `MERCATOR`, `POLAR_NORTH`, `POLAR_SOUTH`).
5. **Box of the view**: six views at `h` or `f` (globe, `LATLON`, `POLAR_NORTH`, the North Pole,
   across 180): the image with `auto` equals the image of the whole file at the same resolution
   (no line of the screen is lost); the North Pole view reads all longitudes; the view across 180
   reads a box across 180.
6. **Reads and hysteresis** (shell): 32 views from fov 20 to 0.05 and back: 8 reads, `l i h f h h i
   l`, slowest below 150 ms, `get` still says `auto`; back and forth between 4.6 and 5.4 km per
   pixel (around the threshold 5, inside the factor 1.25), from `l` and from `i`: no read; past the
   factor (3.9 then 6.5 km): `l`, `i`, `l`.
7. **Moves at `f`**: three steps of 0.05 degree: no read; 1.5 degrees: one read, whose box holds
   the new view.
8. **fit and bounds**: with `fit.on` and the AROME field, `f` is read in the box of the field
   (lon -14.39..18.81); with a global field, in the box of the view; explicit bounds are read as
   given; zooming out and in with `fit.on`: `f`, `l`, `f`, same box.
9. **Shapefiles, shell, frames**: `auto` on `GSHHS_h_L1.shp` at `l` reads `GSHHS_i_L1.shp`; shell
   `set --coast.lines.resolution auto` then `path`: `h`, `l`, `h`; a travelling from fov 20 to 0.1 in
   40 frames reads `l`, `i`, `h`..., `f` in this order (the per-frame path), at most 10 reads (4 in the run: `l i h f`).
10. **Times**: the `total_ms` of the three layers at the four zooms (table above).

The checks of the two merged branches pass on this branch: `share/doc/lines/tools/check.sh`
105 of 105, `share/doc/coast-domain/tools/check.sh` 122 of 122 (after the merge and at the end).

# Merge of #42 and #50

The branch is `coast-domain` (#42) with `git merge --no-ff lines-fixes` (#50), commit
04458b44, before any change for the option. Six files conflicted:

| file | resolution |
|---|---|
| `Lines.h`, `Lines.cc` | #50 keeps the options in the subclasses (`getLinesOptions`); the box of the fields of #42 (`fieldbox`, `setFieldBox`, `fitsFieldBox`) is a member of `Lines`; the readers get a copy of the options with the box of the fields applied, the shapefile extras (Antarctica) included |
| `Options.h` | `fit.on`, `fit.margin` (#42) with the descriptions, `width` and `dash` of #50 |
| `Scene.h` | `setLinesOptions` of #42 (box of the fields set after `glGrib::clear`, before `setup`) with the error handling of `setLayerOptions` (#50): a read error switches the layer off |
| `GSHHG.cc` | reader of #50 (byte order, file checks, first pass, `LonLatStrips`) with the skip of #42: records outside the box are not read, in both passes; `ignore` instead of `seekg` for jumps below 64 KiB (the first pass of #50 used `seekg` for every record: 1.7 GB of `read` calls for `gshhs_f.b`, 320 – 410 ms, now 61 MB) |
| `ShapeLib.cc` | reader of #50 with the skip of #42 (bounds from the record header); a shape wider than 180 degrees is not skipped |

Semantic conflict: the two branches defined the box differently. #42's `LonLatDomain` was "on if
any of the four bounds is not 0", longitudes `lonmin <= lon + k 360 <= lonmax`; #50's
`LonLatSelection` has the defaults `latmin -90`, `latmax 90`, `lonmin = lonmax` for all
longitudes, and `lonmin > lonmax` across 180. The merge keeps `LonLatSelection` (the defaults of
#50 are those of the options) and adds to it `overlaps`, the test of #42 on the bounds of a
record; `LonLatDomain` is removed and `LonLatDomain.h` keeps only `LonLatBox` (the box of the
fields, whose `apply` writes bounds valid for both). The check of #50 *segment across 180* found
that the bounds of a shapefile record do not hold a segment crossing 180 the short way (the arc
(170, 10)–(-170, 10) has bounds -170..170): shapes wider than 180 degrees are therefore never
skipped; GSHHG bounds are exact (checked by #42).

After the merge, `coast-domain/tools/check.sh` compares with the readers of the tip of #50
(31b03abd, same output without the skip) instead of master (whose readers no longer build with the
merged headers and give other points since #50 cuts the lines at the box edge): `build.sh`
takes `BASE=`, `lineread.cc` passes the `lines` flag of #50. All 122 checks pass; the 105 of #50
too.

Reference images: three images of #42 change with the merge (commit 030d82ab): `coast_fit` and
`coast_fit_latlon` (borders and rivers at `h` and far hemisphere hidden, NP13 and NP14 of #50) and
`coast_domain` (18 pixels: lines cut at the edge of the box). The other images rendered after the
merge equal the references up to the noisy tests.

For the final merge into master: merging #42 and #50 separately gives these same conflicts; this
branch can be merged instead of both (it contains them), or used as the resolution.

# What is left

- **Header index.** At `f`, a box still scans all the headers of `gshhs_f.b` (66 MB read, 45 – 72
  ms warm): an index of the record bounds (a small side file, or built at the first read and
  kept) would bring a box at `f` to a few ms. Not needed for the current thresholds.
- **Asynchronous reads.** The reads are synchronous in the frame where the view changes (worst
  about 100 ms cold at `f`); a reader thread with the previous lines drawn meanwhile would remove
  the hitch, at the cost of locking with the shell.
- **Wide lines (NP12).** With `width` larger than 1 pixel, a coarser resolution would do; the
  thresholds could be multiplied by the width. Not done: thresholds are fixed constants
  (`lines_kmpp` and `lines_hyst` in `Scene.cc`), with no option.
- **Box with fit.** With `fit.on` and a limited-area field the box of the field is used at every
  resolution, not its intersection with the view (an AROME box at `f`: 30 ms, 460 000 points).
- **Natural Earth and other files** have no resolution letter: `auto` warns and reads them as is.
- **Départements**: one resolution; simplifying them (NP14 C) is still open.
