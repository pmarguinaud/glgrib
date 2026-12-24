---
title: "glgrib line layers and their readers: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

glgrib draws four line layers over the globe: coastlines (`--coast`), political borders
(`--border`), rivers (`--rivers`) and French départements (`--departements`). All four are a
`glGrib::Lines`, which reads a file once at setup and draws it as `GL_LINE_STRIP`s with one
colour. Two readers fill the lines: `GSHHG::read` for the big-endian binary files of GSHHG 2.3.7
(coasts, borders, rivers), and `ShapeLib::read` for shapefiles (départements, and the land
polygons of `--land`). `ShapeLib` converts the `.dbf` attribute table of each shapefile to an
SQLite file once (`DBase`), so that `--*.lines.selector` can pick records with an SQL
condition. A fifth layer, `Cities`, draws the 11,286 towns of `glGrib.db` as points with labels.

The layers are fast (the default coast, 1.6 million points, is read in 0.1 to 0.25 s) and right
in all five projections and across the date line. The weaknesses are in the data handling and in
the edge cases:

- the coast has no Antarctica, because its two levels (5 and 6) are never selected;
- the `.dbf` reader shifts every field by one byte, so the attributes stored in the `.db` files
  are wrong, and selections on numbers fail;
- the `.db` cache is written next to the shapefile: in a read-only installation, or without a
  `.dbf`, glgrib aborts and leaves an empty file;
- any read error aborts glgrib, including a typo in a shell `set`;
- the lon/lat selection ignores `latmin` and needs all four bounds;
- the lines are always 1 pixel wide, ignore the alpha of their colour, and show through the globe.

Part 1 documents the code. Part 2 lists the problems; each one marked *verified* is reproduced on
master by `tools/run.sh` (output in `tools/run.out`) or `tools/render.sh` (figures in `fig/`).
The probe `tools/readers.cc` calls the readers without OpenGL. Part 3 proposes fixes, in two
groups: fixes that need no decision, and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|-----------------------------------|------|------|-----|
| N1 | No Antarctic coastline: the coast keeps levels 1 (or 1–4), Antarctica is levels 5 and 6 | high | small | yes |
| N2 | Lon/lat selection: `latmin` is never tested (typo), and the selection needs all four bounds: `latmin 30 latmax 60` draws nothing | medium | small | no |
| N3 | Level options: rivers draw every class with no choice; `lakes`, `countries`, `regions`, `sea` have no effect on shapefiles, `selector` none on GSHHG files | low | small | no |
| N4 | Shapefiles drawn as lines show the cuts of their polygons: segments along 180° and from the Antarctic coast to the South Pole | medium | small | no |
| N5 | `DBase` reads each field one byte early: last character lost, `level` empty in the GSHHS `.db`; numbers stored as text; NUL padding kept; deleted records kept | high | small | no |
| N6 | `.db` cache written next to the shapefile, even without a selector: abort when read-only (10 shipped shapefiles have no `.db`), abort and empty `.db` left without `.dbf`, never refreshed | high | small | yes |
| N7 | Errors abort glgrib (exit 134): missing file, bad selector, shell `set` with a wrong path; no check of the GSHHG format; the message lacks the path | medium | small | no |
| N8 | Shape type not checked: a point shapefile is drawn as one polyline | low | small | no |
| N9 | Shell `set --coast.off` then `--coast.on` resets all coast options (same for border, rivers, départements, cities and 8 other layers) | medium | small | no |
| N10 | The alpha of `lines.color` is ignored; dead uniforms in `MONO` | low | small | no |
| N11 | Lines are always 1 pixel wide and solid: no width, no dashes; they thin out on large images | medium | medium | yes |
| N12 | On the globe, lines of the far side show through when nothing opaque hides them | low | small | yes |
| N13 | Big-endian hosts: `GSHHG` always swaps bytes, `DBase` reads its header in host order | low | small | no |
| N14 | Code: duplicate option copies, dead code, misnamed `Polygon`, doubled restart indices, a fragile `glGribDBase2SQLite`, sort order of equal scales | low | small | no |
| N15 | Data: mixed default resolutions (coast `h`, borders and rivers `f`); 1.86 million points for the 102 départements | low | small | yes |

# Part 1: how line layers work

## 1.1 Layers

| Layer (class) | Default file | Format | What is read |
|----------|----------------|-----|--------------------|
| `--coast` (`Coast`) | `GSHHS_bin/gshhs_h.b` | GSHHG | level 1 (land); with `lakes.on`, levels 1 to 4 |
| `--border` (`Border`) | `WDBII_bin/wdb_borders_f.b` | GSHHG | level 1 (`countries.on`, default), 2 (`regions.on`), 3 (`sea.on`) |
| `--rivers` (`Rivers`) | `WDBII_bin/wdb_rivers_f.b` | GSHHG | every level |
| `--departements` (`Departements`) | `departements-20180101.shp` | shapefile | records chosen by `selector` |
| `--cities` (`Cities`) | `glGrib.db`, table `CITIES` | SQLite | every town; names above `labels.population_min` |

The GSHHG files are under `coastlines/gshhg/`, the départements under `coastlines/departements/`.

`Coast`, `Border`, `Rivers` and `Departements` derive from `Lines`, which derives from
`Polygon` (a vertex buffer of (lon, lat) pairs in radians, and an index buffer). Each subclass
only turns its options into a list of (mask, code) pairs on the GSHHG `flag` and calls
`Lines::setup`. All are off by default. `Land` (`--land`) also uses `ShapeLib::read`, then
triangulates the rings (see `share/doc/earcut`).

## 1.2 Options of a line layer

Each layer includes an `OptionsLines` block, `--X.lines.*`:

| Option | Default | Meaning |
|---|---|---|
| `path` | see 1.1 | file, resolved in `.`, `~/.glGribrc/`, then `$GLGRIB_PREFIX/share/glgrib/` |
| `format` | `gshhg` (`shapeline` for départements) | `gshhg` or `shapeline` (checked since PR #38); not deduced from the file |
| `color` | white | line colour |
| `scale` | 1.005 | radius of the lines on the globe (0.5 % above the surface, 32 km) |
| `visible.on` | on | draw the lines |
| `selector` | empty | SQL condition on the `.dbf` attributes (shapefiles only) |
| `lonmin`, `lonmax`, `latmin`, `latmax` | 0 | keep the points inside the box (degrees); 0 means "not set" |

There is no width, no dash pattern and no level option.

## 1.3 Data flow

1. `Scene::setCoastOptions` (and the like) calls `clear (object)`, then `setup (options)`. The
   shell `set --coast...` takes the same path, so any change of a line option reads the file again.
2. `Lines::setup` calls `GSHHG::read` if `format` is `gshhg`, else `ShapeLib::read`.
3. The reader returns `lonlat` (two floats per point, radians) and `ind`, the indices of the
   line strips separated by `OpenGL::restart` (0xffffffff).
4. `Polygon::setup` copies both into OpenGL buffers. The CPU copies are dropped.
5. `Lines::render` uses the program `MONO` and draws `glDrawElements (GL_LINE_STRIP)` with
   primitive restart. `Scene::render` repeats it for each pass of a cylindrical projection.

## 1.4 The GSHHG reader

A GSHHG file is a sequence of records: a header of 11 big-endian `int32` (44 bytes), then `n`
points of two `int32` in micro-degrees.

| Header field | Meaning |
|---|---|
| `id`, `n` | record number, number of points |
| `flag` | level (`& 0xff`), version (`>> 8`, 15 in these files), Greenwich/date line crossing (`>> 16 & 3`), source, river-lake bit |
| `west`, `east`, `south`, `north` | extent (micro-degrees) |
| `area`, `area_full`, `container`, `ancestor` | not used by glgrib |

`GSHHG::read` reads each header and its points, swaps the bytes, and keeps the record if
`(flag & mask[i]) == code[i]` for one of the pairs given by the layer. Every point is converted to
radians in single precision. If a box is set, points outside it are skipped and the strip is
broken there. A restart index ends each record.

What the files hold, measured by the probe's own parser (`tools/run.out`):

| File | Records by level | Notes |
|---|---|---|
| `gshhs_h.b` (22.5 MB) | 1: 144,744 (1.63 M points), 2: 6,600, 3: 1,434, 4: 11, 5: 329, 6: 344 | 5 = Antarctic ice front, 6 = grounding line; all closed except the two Antarctica records, which run from −180° to 180° |
| `gshhs_f.b` (95.8 MB) | 1: 179,832 (9.45 M points), 2 to 6 as above | |
| `wdb_borders_f.b` (6.1 MB) | 1: 453, 2: 654, 3: 47 (0.75 M points) | open lines, longitudes 0..360° |
| `wdb_rivers_f.b` (21.4 MB) | 11 levels: 0 (55 closed river-lakes), 1–4, 6–8, 10, 11, 13 (2.53 M points) | open lines |

Coast polygons are closed (first point = last point), so a strip draws the whole ring. Longitudes
are in [0°, 360°] except near Greenwich and for Antarctica, in [−180°, 180°].

## 1.5 Shapefiles, DBase and the SQLite cache

`ShapeLib::read` strips the last 4 characters of the path (`.shp`) and opens it with shapelib
(`SHPOpen`). Before anything else, it calls `DBase::convert2sqlite (path)`: if `path.db` does not
exist, it reads `path.dbf` and writes table `dbase`, one `VARCHAR (length)` column per field, one
row per record. Then:

- with a `selector`, it runs `SELECT rowid FROM dbase WHERE <selector>` on `path.db`, and reads the
  shapes `rowid − 1`;
- without one, it reads every shape.

Each part of a shape starts a new strip. Coordinates are taken as degrees; the `.prj` file is not
read. The box selection works as in `GSHHG::read`.

A `.dbf` file has a 32-byte header (record count, header length, record length), one 32-byte
descriptor per field (name, type `C`/`N`/..., length), the byte `0x0D`, then the records. Each
record starts with a deletion flag (`' '` or `'*'`) followed by the fields at fixed widths.
`DBase` reads the header and the descriptors with `ifstream::read`, and each record field by
field from offset 0.

The tool `glGribDBase2SQLite` (`src/glGrib/glGribDBase2SQLite.cc`, 11 lines) calls
`convert2sqlite (argv[1])`. It is built by `make` as `bin/glGribDBase2SQLite.x` on request, and by
CMake only with `GLGRIB_WITH_TOOLS`; it is not installed. The source tree ships the `.db` of 14 of
the 24 shapefiles (11 MB).

## 1.6 Drawing

`MONO.vs` turns (lon, lat) into a point of the unit sphere:

- **Globe (`XYZ`)**: the point is multiplied by `scale` (after the Schmidt transform if any).
- **Plane projections**: `compProjedPos` of `projection.h` gives (0, X, Y) and the clip
  distances; the depth gets +0.005 so that lines stay in front of the fields.

`MONO.fs` writes `color0.rgb` with alpha 1. The lines are `GL_LINE_STRIP`s of the default width:
glgrib never calls `glLineWidth`, so every line is 1 pixel wide whatever the size of the image.

**Date line.** Coordinates go through the sphere, so a segment from 179.9° to −179.9° is short.
In `LATLON` and `MERCATOR`, `Scene::render` draws each object in up to three passes with
different longitude ranges, and the clip distances drop the primitives near the cut of each pass
(`View::getNumberOfPasses`, `proj_cut`). The coasts and borders across the date line are whole in
both projections (`fig/n4_dateline.png`, right). The polar projections clip the neighbourhood of
the opposite pole.

**Order.** `Scene::render` sorts the 3D objects by `getScale ()` and draws the smaller first. Coast,
borders, rivers, départements and grid all have scale 1.005. The depth test is `GL_LESS`, so at
equal depth the first drawn wins; the order of equal scales is the order of insertion only
because `std::sort` happens to keep it for small lists.

## 1.7 Cities

`Cities::setup` reads `name, lon, lat, size` from table `CITIES` (11,286 rows, population 10 to
35.7 million). Points get the size `log10 (population)`, drawn by `Points` with
`--cities.points.*`. When `labels.on`, the towns with more than `labels.population_min` (default
1,000,000; 498 towns) get a `String3D` label at `1.01 × points.scale`, with collision priority
given by the population. Renders in `XYZ`, `LATLON`, `POLAR_NORTH` and across the date line (Fiji)
are right.

## 1.8 Costs

`tools/readers.cc` times the readers and measures the vectors they return (4 bytes per float and
per index on the GPU):

| File | Read (s) | Points | GPU memory |
|---|---|---|---|
| `gshhs_c.b`, level 1 | 0.001 | 7,270 | 88 kB |
| `gshhs_i.b`, level 1 | 0.02 | 340,344 | 4.1 MB |
| `gshhs_h.b`, level 1 (default coast) | 0.1–0.25 | 1,626,452 | 19.6 MB |
| `gshhs_f.b`, level 1 | 0.44 | 9,453,074 | 111 MB (peak RSS +174 MB) |
| `wdb_borders_f.b`, level 1 | 0.015–0.03 | 384,462 | 4.5 MB |
| `wdb_rivers_f.b`, all | 0.12–0.15 | 2,529,455 | 29.7 MB |
| `departements-20180101.shp` | 0.05 | 1,863,167 | 21.8 MB |

A full run with all line layers on takes 0.5 s and 142 MB, against 0.25 s and 99 MB with none.
Reading is not a problem. Converting the largest `.dbf` (`GSHHS_h_L1`, 30 MB, 144,749 records)
to SQLite takes 0.77 s.

## 1.9 Tests

108 of the 207 tests of `runtest.pl` set `--coast.on`. Borders appear in 2 tests, rivers in 1
(`coastlines`), départements in 1 (`departements`, selector on `code_insee`), cities in 5. No
test sets `lonmin`..`latmax`, `lakes`, `regions`, `sea`, or draws a shapefile with a line layer
other than départements.

# Part 2: problems

## N1: no Antarctic coastline (verified)

`Coast::setup` keeps level 1 (land), or levels 1 to 4 with `lakes.on`. Since GSHHG 2.3.0,
Antarctica is stored apart: level 5 is the ice front, level 6 the grounding line (README of
GSHHG). The default `gshhs_h.b` has 329 records of level 5 and 344 of level 6, which glgrib never
draws. Every map with `--coast.on` lacks the coast of Antarctica (figure 1, left).

![Left: `--coast.on --coast.lakes.on` over the landscape, polar stereographic view: Antarctica has no coastline. Right: the shapefile `GSHHS_i_L5` used as coast (N4): a line runs from the coast to the pole along 180°.](fig/n1_antarctica.png)

## N2: lon/lat selection (verified)

The selection is on if `lonmin`, `lonmax` or `latmax` is not 0 (`latmax` is tested twice and
`latmin` never, in both readers). When on, the four bounds apply, and an unset bound is 0:

| Options | Expected | Result (`gshhs_h.b`, level 1) |
|---|---|---|
| `latmin -60` | north of 60° S | no selection: 1,626,452 points |
| `latmin 30 latmax 60` | 30° N to 60° N | longitude must be 0: 12 points, nothing drawn |
| `lonmin -180 lonmax 180 latmin 30 latmax 60` | 30° N to 60° N | 443,942 points, right |

A box across the date line must be written `170 190`, not `170 -170`. Lines stop at their last
point inside the box rather than at its edge. Each record adds a restart index even when all its
points were dropped (144,755 useless indices in the second case).

![`--coast.lines.latmin 30 --coast.lines.latmax 60` draws nothing (left); with `lonmin -180 lonmax 180` too, the band is drawn (right).](fig/n2_selection.png)

## N3: level options (code reading)

- **Rivers.** `Rivers::setup` passes no mask, so every record is drawn: river-lake outlines
  (level 0), permanent rivers and, in the WDBII classification used by GMT, intermittent rivers
  and canals. No option selects the classes.
- **Shapefiles.** The masks of `Coast` and `Border` go only to `GSHHG::read`. With
  `format shapeline`, `lakes.on`, `countries.on`, `regions.on` and `sea.on` have no effect.
  Conversely, `selector` has no effect on a GSHHG file. Nothing warns.

## N4: seams of shapefile polygons (verified)

GIS shapefiles cannot hold a polygon across the date line or around a pole. GSHHS and Natural
Earth split such polygons at 180° and close Antarctica through the South Pole. Filled (by
`--land`), the seams are invisible. Drawn as lines, they show:

- `GSHHS_h_L1.shp`: 10 segments along the 180° meridian (Chukotka, Wrangel Island; figure 2);
- `ne_10m_land.shp`: 29 such segments;
- `GSHHS_*_L5.shp`: the ring of Antarctica runs from the coast to the pole and back, a 20°
  segment along 176° (figure 1, right).

![Coast from the shapefile `GSHHS_h_L1` (left): a vertical line at 180° through Chukotka and Wrangel Island. The GSHHG binary file (right) has none.](fig/n4_dateline.png)

## N5: the `.dbf` reader (verified)

- **One byte early.** `DBase::read` starts the first field at the deletion flag. Every field
  therefore takes the last byte of the previous field and loses its own last byte. With left-
  aligned text the error is hidden by the trimming of spaces. With right-aligned numbers it is
  not: in the shipped `GSHHS_c_L1.db`, the first record reads `0-E | (empty) | 1WVS | - | 1 |
  050654050.694...` instead of `0-E | 1 | WVS | -1 | 0 | 50654050.69...`. `surf_km2` of the
  départements loses its last decimal.
- **Selections fail.** On `GSHHS_c_L1.db`, `level = 1` selects 0 of the 742 records of level 1.
- **Numbers as text.** Every column is `VARCHAR`, so comparisons are textual:
  `surf_km2 > 5000` selects 77 départements instead of 76 (Métropole de Lyon, 538 km², passes).
- **Padding.** `trim` removes spaces but not NUL bytes: `ne_10m_land.db` has `Land` followed by
  7 NULs. Its loop `for (j = len − 1; j >= 0; j--)` on a `size_t` never ends by the test; for a
  field made only of spaces it reads `str[SIZE_MAX]` (undefined behaviour, harmless so far).
- **Other.** Deleted records (`'*'`) are kept. The field count is derived from the header length
  and the terminator `0x0D` is not checked. `field_t::data_ptr` is a pointer (8 bytes) read with
  4 bytes. Column names are pasted into the SQL without quotes.

The `.db` files of the source tree were made by this reader, so they hold the shifted values.
Because the cache is never refreshed (N6), fixing the reader alone changes nothing for them.

## N6: the SQLite cache next to the shapefile (verified)

`ShapeLib::read` calls `convert2sqlite` before opening the shapefile, with or without a selector:

| Case | Result |
|---|---|
| shapefile in a read-only directory, no `.db` | abort: `Cannot open database ...: unable to open database file` |
| no `.dbf` | abort: `near ")": syntax error` (`CREATE TABLE dbase ()`), and an empty `.db` is left |
| `format shapeline` on `gshhs_c.b` | abort, and an empty `gshhs.db` is left beside the data |
| `.dbf` changed after the `.db` was made | old attributes used: only the existence of the `.db` is tested |

The Debian package installs `share/glgrib/coastlines` read-only. Ten shapefiles are shipped
without `.db` (`GSHHS_c_L6`, `h_L4`, `h_L6`, `i_L4`, `i_L6`, `l_L2` to `l_L6`): using any of them
as a land layer or a line layer aborts glgrib. The empty `.db` left behind also blocks later
runs with a selector (`no such table`).

## N7: errors abort glgrib (verified)

No caller catches the exceptions of the readers:

| Input | Exit status | Message |
|---|---|---|
| `--coast.lines.path nofile.b` | 134 | `Cannot open GSHHG data` (no path) |
| `--departements.lines.selector "foo = 1"` | 134 | `no such column: foo` |
| shell `set --coast.lines.path nofile.b` | 134 | the interactive session is lost |
| `--coast.lines.path` of a shapefile with format `gshhg` | 0 | nothing drawn, no message |

`GSHHG::read` checks nothing: not the version byte, not the size `n` (a corrupt `n` would
allocate up to 16 GB), not the end of the file. Fields, in contrast, catch their errors in
`Field::create` and go on.

## N8: shape types (verified)

`ShapeLib::read` never checks the shape type. A shape without parts (point, multipoint) starts no
new strip, so consecutive records are joined: the probe writes a point shapefile of 3 records and
gets the indices `0 1 2`, one polyline through the three points.

## N9: shell `off`/`on` loses the options (verified)

`Coast::setup` returns at once when `o.on` is false, before `opts = o`. `Scene::setObjectOptions`
has just reset the object (`clear`), so `getOptions ()` then returns the defaults. The shell
builds the next `set` from these options:

```
--coast.lines.color #ff0000ff          (after --coast.on --coast.lines.color red)
set --coast.off ; set --coast.on
--coast.lines.color #ffffffff
```

The same happens to `border` and `cities` (verified) and, by the same code, to `rivers`,
`departements` and 8 other layers (`ArrowKey`, `Colorbar`, `GeoPoints`, `Grid`, `Image`, `Land`,
`LandScape`, `Mapscale`).

## N10: alpha and dead code of `MONO` (verified)

`MONO.fs` sets `color.a = mono_vs.alpha`, always 1. `--coast.lines.color '#ff000040'` gives the
same pixels as `'#ff0000ff'` (0 pixels differ). `Lines::render` also sets `do_alpha` (declared,
never read by the shader) and the light (no light uniform in `MONO`).

## N11: width and dashes (verified)

Lines are drawn with the default `GL_LINE_STRIP` width of 1 pixel, and `OptionsLines` has no
width or dash option. On a 2400 × 2400 image, the coast and the borders are three times thinner
relative to the map than on an 800 × 800 image (figure 3). Contours already have widths and dashes
(`linevertex.h`, `--field[i].contour.widths`, `patterns`), drawn as triangles.

![The same map at 800 × 800 (left) and at 2400 × 2400 reduced to the same size (right): the lines thin out.](fig/n11_width.png)

## N12: far side of the globe (verified)

On the globe, line layers are drawn with the depth test only. Without a landscape or a field to
hide them, the coasts and borders of the far hemisphere show through, mirrored (figure 4: Africa
and Europe seen through the Pacific).

![Globe centred on 180° with coast and borders: without a landscape (left), the far side shows through; with one (right), it is hidden.](fig/n12_farside.png)

## N13: big-endian hosts (code reading)

`GSHHG.cc` swaps every integer unconditionally: right on little-endian hosts only. `DBase` reads
`count`, `length` and `record_length` (little-endian in the file) in host order. On a big-endian
host (the Debian package is built for every architecture, s390x included), the coast would be garbage and the `.dbf` header wrong.
shapelib itself handles the byte order.

## N14: code (code reading)

- **Two copies of the options.** `Lines` keeps an `OptionsLines opts`, and each subclass keeps
  its own options holding another copy (`opts.lines`). `Lines::getOptions` is hidden by the
  subclass one; `visible ()` reads the first copy, the shell the second.
- **Dead code.** `SHPPartTypeName` called for nothing (twice), `maxsize` read and unused in
  `Cities`, unused includes; `#include "OpenGL.h"` in the readers only for `restart`.
- **Names.** `Polygon` draws line strips; `getNumberOfLines` returns the number of indices; the
  format is called `shapeline`.
- **Restarts.** `GSHHG::read` appends a restart after every record, even after another restart.
- **`glGribDBase2SQLite`.** No argument check (`std::logic_error` without argument); it cannot
  update an existing `.db`; without `.dbf` it aborts and leaves an empty `.db`.
- **Order.** Equal scales are ordered by `std::sort`, which does not guarantee the order;
  `std::stable_sort` would.
- **Help.** `latmin`..`lonmax` do not say that 0 means "not set" and that all four are needed;
  `scale` is described as "Line scale".

## N15: data and defaults (measured)

- The default coast is `h` (high), but the default borders and rivers are `f` (full). Rivers at
  `f` hold 2.53 million points (29.7 MB on the GPU), 4.3 times the `h` file (584,695).
- `departements-20180101.shp` holds 1.86 million points (21.8 MB on the GPU) for 102 polygons,
  more than the whole default world coast, and draws each inner boundary twice.
- `gshhs_f.b` needs a peak of 174 MB of memory for 111 MB of data, because the vectors grow by
  doubling.

# Part 3: proposals

## 3.1 Fixes that need no decision

These fixes change no test image.

### NP1: lon/lat selection (N2)

Test each bound on its own: a point is kept if it is within each bound that is set. Use "not
set" values (−90/90, −180/540) instead of 0, or keep 0 but test the four flags. Accept `lonmin >
lonmax` as a box across the date line. Emit one restart per gap, not per dropped point. Say in
the help what the bounds mean.

### NP2: error handling (N7)

- Catch `std::runtime_error` in `Scene::setObjectOptions`: print the message, clear the layer, and
  go on (the shell keeps running). Add the path to every message.
- In `GSHHG::read`, check the version byte (12 to 15), that `n` fits in the rest of the file
  (compare with the file size), and that the file ends on a record boundary. Report "not a GSHHG
  file" otherwise.
- Deduce the format from the extension when the user did not give one (`.shp` → shapefile).

### NP3: a correct `.dbf` reader (N5)

Skip the deletion flag; keep deleted records out of the selection but keep the row numbers
equal to the shape numbers (store the record number in a column). Trim spaces and NULs with
signed indices. Give numeric fields (`N`, `F`) a `REAL` column and convert them, `C` a `TEXT`
column. Quote the column names. Check the `0x0D` terminator. Read the header little-endian
explicitly (N13). The `.db` files must then be regenerated, or dropped (NP10).

### NP4: seams of shapefiles drawn as lines (N4)

In `ShapeLib::read`, when a layer draws polygons as lines, drop the segments whose two ends lie
on the 180° meridian (|lon| = 180) or at the South Pole (lat = −90), by breaking the strip there.
`Land` keeps reading the rings whole.

### NP5: shape types (N8)

Accept `Arc` and `Polygon` (and their `Z` and `M` variants) in `ShapeLib::read`, and report an
error for points and multipoints. Start a new strip at each record in every case.

### NP6: keep the options of a layer that is off (N9)

In the 13 `setup` functions that begin with `if (! o.on) return;`, store the options first
(`opts = o;`). The shell then keeps the colour, path and the rest across `off` and `on`.

### NP7: alpha and `MONO` (N10)

Write `color.a = color0.a` in `MONO.fs`; remove `do_alpha` and the light. Tests use opaque colours,
so their images do not change.

### NP8: byte order (N13)

Swap in `GSHHG` only on little-endian hosts (or read the bytes with shifts, as the probe does).
Read the `.dbf` header with explicit little-endian decoding.

### NP9: levels and code (N3, N14)

- Add `--rivers.levels` (list of WDBII classes, default: all, so no image change), and warn when
  `lakes`, `countries`, `regions`, `sea` are set with a shapefile, or `selector` with a GSHHG file.
- Keep a single copy of the options in each layer; rename `Polygon` to `LineStrips`; remove the
  dead code; use `std::stable_sort`; reserve the vectors from the file size in `GSHHG::read`
  (N15, peak memory).
- `glGribDBase2SQLite`: print a usage line, and overwrite the `.db` (or remove the tool, see NP10).

## 3.2 Decisions for the maintainer

### NP10: where to keep the attributes of a shapefile (N5, N6)

**Question.** Keep the `.db` cache next to the shapefile, move it, or drop it?

| Option | Consequences |
|---|---|
| A. No cache: build an in-memory SQLite table (`:memory:`) only when a selector is given | read-only installations work; nothing is written; 0.77 s for the largest `.dbf` (`GSHHS_h_L1`), under 10 ms for the départements; the 14 `.db` files (11 MB) and `glGribDBase2SQLite` are removed from the tree and the package |
| B. Cache in `~/.cache/glgrib/`, keyed by path and modification time | no write next to the data; stale caches detected; more code; the shipped `.db` are removed or regenerated |
| C. Keep the cache next to the file, fall back to memory when it cannot be written | smallest change; the shipped `.db` must be regenerated with the fixed reader (NP3) and kept in sync with the `.dbf` |

No test image changes (the `departements` test selects on a text field). **Recommendation: A.**
The conversion is cheap, selectors are rare, and it removes a class of failures and 11 MB of
derived data.

### NP11: Antarctica in the coast (N1)

**Question.** Which Antarctic line should `--coast.on` draw?

| Option | Consequences |
|---|---|
| A. Level 5, the ice front (GMT's default) | the coast follows the edge of the ice shelves, where the sea starts; consistent with `--land` (layer `GSHHS_c_L5`) |
| B. Level 6, the grounding line | the coast follows the rock and grounded ice; ice shelves drawn as sea |
| C. An option `--coast.antarctica` (`ice_front`, `grounding_line`, `none`), default A | user choice; one more option |

Any choice except `none` changes the images of the tests whose view shows Antarctica, among the
18 tests that set `--coast.on` and keep the default view latitude (`glob01`, `small`,
`wind_glob25`...).
**Recommendation: C with default `ice_front`**, and update the reference images.

### NP12: line width and dashes (N11)

**Question.** Should line layers get a width and dash patterns?

Reuse the contour code (`FieldContour::isoline_t`, `linevertex.h`): store the points as one
sequence with separators instead of an index list, and draw one instance per segment, as a
`GL_LINE_STRIP` of 2 points when thin, or as 4 triangles when wide, with an optional dash
pattern. Add `--X.lines.width` (pixels; default 0 = the current 1-pixel lines, so no image
changes), `--X.lines.dash.patterns` and `--X.lines.dash.length`, named as for contours. The GPU
memory stays close to the current one (the index list goes; dashes need one more float per
point, the distance along the line). **Recommendation: yes.** A width given as a fraction of the
image height, so that a large image looks like a small one, can be added later for contours and
lines together.

### NP13: hide the far side of the globe (N12)

**Question.** Should line layers discard the points of the far hemisphere in the `XYZ` view?

In `MONO.vs`, set a clip distance from the dot product of the point and the direction of the
camera, as the sphere would hide it. This changes the images of the globe tests that draw lines
without an opaque layer below (coast-only views). An option `lines.far.on` (default off) would keep
the images. **Recommendation: hide by default**, update the few reference images; the far side is
never wanted.

### NP14: default resolutions and data (N15)

**Question.** Should the defaults use one resolution, and should the départements be simplified?

| Option | Consequences |
|---|---|
| A. Borders and rivers at `h`, like the coast | 4.3 times fewer river points; images of `coastlines` (if it does not set the path) and of the 2 border tests change slightly |
| B. A `resolution` option (`c l i h f auto`), `auto` from the field of view | right detail at every zoom; picks the file name; more code |
| C. Simplify `departements-20180101.shp` (Douglas–Peucker to about 100 m) | about 10 times fewer points; a new data file to produce and document |

**Recommendation: A now, B later.** C only if départements are used at small scales.

## 3.3 Order

1. **One PR without image changes:** NP2 (errors), NP6 (options kept), NP1 (selection), NP5
   (shape types), NP7 (alpha), NP8 (byte order), NP9 (levels and code), NP4 (seams).
2. **NP3 with NP10:** the `.dbf` reader and the fate of the `.db` files go together.
3. **NP11 and NP13:** small changes, with new reference images.
4. **NP12:** a feature, after the decision on the options.
5. **NP14:** with NP12, since thicker lines change the trade-off on resolution.
