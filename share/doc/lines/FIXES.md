---
title: "glgrib line layers and their readers: fixes"
subtitle: "branch lines-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `LINES.pdf` that need no decision: N2, N3, N4, N5 (the reader,
not the cache), N7, N8, N9, N10, N13 and N14, with proposals NP1 to NP9. The decisions NP10 to
NP14 (N1, N6, N11, N12, N15) are left to the maintainer. `tools/check.sh` checks each fix
(53 cases, all passing), with the probe `tools/checkprobe.cc`, a few runs of glgrib and the
converter `glGribDBase2SQLite`.

| # | Status | How |
|--|------------|----------------------------------------------|
| N1 | left: decision (NP11) | no Antarctic coastline |
| N2 | fixed (NP1) | each bound applies on its own; default box −90..90, all longitudes; `lonmin > lonmax` crosses 180°; one restart per gap |
| N3 | fixed (NP9) | `--rivers.levels`; warnings for `lakes`, `countries`, `regions`, `sea`, `levels` with a shapefile, `selector` with a GSHHG file |
| N4 | fixed (NP4) | shapefiles drawn as lines drop their points at the South Pole and their segments along 180°; `--land` keeps whole rings |
| N5 | fixed in part (NP3) | the `.dbf` reader; the shipped `.db` are not regenerated and the cache stays where it is (decision NP10) |
| N6 | left: decision (NP10) | `.db` cache next to the shapefile |
| N7 | fixed (NP2) | read errors of line layers and cities are reported, the layer is switched off, glgrib goes on; GSHHG files checked; a `.shp` is read as a shapefile |
| N8 | fixed (NP5) | only arcs and polygons are accepted; a new strip at each record |
| N9 | fixed (NP6) | the 13 `setup` functions store the options before `if (! o.on) return;` |
| N10 | fixed (NP7) | `MONO.fs` writes the alpha of `color`; dead uniforms removed |
| N11 | left: decision (NP12) | width and dashes |
| N12 | left: decision (NP13) | far side of the globe |
| N13 | fixed (NP8) | GSHHG and the `.dbf` header decoded byte by byte |
| N14 | fixed in part (NP9) | one copy of the options, `Polygon` renamed `LineStrips`, dead code, restarts, `glGribDBase2SQLite`, help; the order of equal scales is left (it changes 3 images, see below) |
| N15 | left: decision (NP14) | default resolutions, départements; the peak memory of `gshhs_f.b` is fixed with N14 |

No problem of this report is owned by another topic in `OWNERS.md`; N9 is owned by this one and is
fixed for the 13 layers.

# Changes

## Lon/lat selection (N2)

A new class `LonLatSelection` (`include/glGrib/LonLatSelection.h`) is used by both readers. A
point is kept if `latmin <= lat <= latmax` and if its longitude is in the box that goes east from
`lonmin` to `lonmax`, modulo 360°. The defaults are `latmin -90`, `latmax 90`,
`lonmin = lonmax = 0`; `lonmin = lonmax` means all longitudes. So `latmin 30 latmax 60` alone
gives the band 30° N to 60° N (443,942 points, as with `lonmin -180 lonmax 180` before), `latmin
-60` alone is applied, and `170 -170` is the same box as `170 190`. With the defaults no
selection is made, so the `--land` layers and every test are unchanged. A restart is added only
after a point that is kept: 484,341 indices for the band instead of 588,805. The help says what
each bound does.

![N2: `--coast.lines.latmin 30 --coast.lines.latmax 60`. Before, nothing; after, the band (the far side shows through, N12).](fig/fix_n2.png)

## Level options (N3)

`--rivers.levels` lists the WDBII classes to draw (default: empty, all of them, so the images do
not change). A warning is printed when `--coast.lakes.on`, `--border.countries.off`,
`regions.on`, `sea.on` or `--rivers.levels` is given with a shapefile, and when
`--X.lines.selector` is given with a GSHHG file.

## Seams of shapefiles drawn as lines (N4)

`ShapeLib::read` has a new argument `lines`, true for line layers (`Lines::setup`) and false for
`--land`. When true, a point at the South Pole is dropped (the strip is broken there), and the
strip is broken between two points that both lie on ±180°. The 10 segments of `GSHHS_h_L1`, the
28 of `ne_10m_land` and the two segments from the Antarctic coast to the pole of `GSHHS_i_L5`
are gone. `--land` gets the same rings as before.

![N4: the shapefile `GSHHS_h_L1` drawn as a coast across the date line, before and after.](fig/fix_n4_dateline.png)

![N4: the shapefile `GSHHS_i_L5` (Antarctic ice front) drawn as a coast, before and after.](fig/fix_n4_pole.png)

## The `.dbf` reader (N5, no-decision part)

`DBase` now:

- skips the deletion flag, so that every field is read at its place (`GSHHS_c_L1`: `0-E | 1 |
  WVS | -1 | 0 | 50654050.69`); the last character of each field is kept;
- trims spaces and NUL bytes with signed indices (no `str[SIZE_MAX]`);
- gives the numeric fields (`N`, `F`) a `REAL` column, an empty number being `NULL`, and the
  others a `TEXT` column: `surf_km2 > 5000` selects 76 départements, `level = 1` the 742 records
  of level 1 of `GSHHS_c_L1`;
- leaves out deleted records, and stores each record with `rowid` = record number + 1, so that
  `rowid − 1` is still the shape number;
- reads the field descriptors up to the terminator `0x0D` and checks the record length, quotes the
  column names, reads the header little-endian (N13), and no longer reads a 4-byte pointer;
- does not leave a `.db` behind when the conversion fails (missing `.dbf`, SQL error).

**Left for the decision NP10.** The cache is still written next to the shapefile, as before
(read-only directories, stale `.db`). The 14 `.db` files of the source tree were made by the old
reader and are not regenerated: they still hold the shifted values, and selections on them behave
as before (the `departements` test selects on `code_insee`, a text field read right by both
readers). To regenerate one: `glGribDBase2SQLite PATH` (it now overwrites `PATH.db`).

## Errors (N7)

- `Scene::setLayerOptions` wraps the setup of coast, borders, rivers, départements and cities:
  a `std::runtime_error` is printed (`Error: ...`), the layer is set up again switched off with
  the options given (so the shell shows them and the user can correct the path), and glgrib goes
  on. A missing file, a bad selector or a shell `set` with a wrong path no longer abort glgrib
  (exit status 0, the shell keeps running). Other objects (`--scene.image`, fields, ...) are
  unchanged: they belong to other topics.
- Every message holds the path given.
- `GSHHG::read` checks the file first: the version byte (12 to 15), that each record fits in the
  rest of the file (a corrupt `n` can no longer allocate gigabytes), and that the file ends on a
  record boundary. Otherwise: `Not a GSHHG file (...) : PATH`.
- A path ending with `.shp` is read as a shapefile, whatever `format` says.
- `ShapeLib::read` checks that the shapefile opens before converting the `.dbf`, so that a wrong
  path no longer leaves an empty `.db` (case `wrongfmt` of N6).

## Shape types (N8)

`ShapeLib::read` accepts `Arc` and `Polygon` and their `Z` and `M` variants; any other type stops
with `Shapefile PATH holds Point shapes, not lines or polygons`. Each record starts a new strip.

## Options of a layer that is off (N9)

In `Coast`, `Border`, `Rivers`, `Departements`, `Cities`, `ArrowKey`, `Colorbar`, `GeoPoints`,
`Grid`, `Image`, `Land`, `Landscape` and `Mapscale`, `setup` stores the options before returning
when the layer is off. Shell `set --X.off` then `set --X.on` keeps the colour, path and the rest
(checked for 10 layers through `get`; `Colorbar` and `Image` take their options from the scene,
not from the object, and `GeoPoints` needs a data file).

## Alpha (N10)

`MONO.fs` writes `color = color0`, so the alpha of `--X.lines.color` is used (blending is on in
glgrib). The uniform `do_alpha`, the interface block `MONO_VS` (alpha always 1) and the light set
by `Lines::render` are removed. Tests use opaque colours, so their images do not change.

![N10: coast `#ff000040` and borders `#ffff0040` over the landscape, before and after.](fig/fix_n10.png)

## Byte order (N13)

`GSHHG::read` decodes every integer with shifts from big-endian bytes, and `DBase` decodes its
header from little-endian bytes: both readers give the same values on any host.

## Code (N14)

- **One copy of the options.** `Lines` no longer holds an `OptionsLines`: each subclass returns
  `opts.lines` through `getLinesOptions ()`, and `Lines` provides `getScale` and the visibility.
  `hide` and `show` now change the options the shell sees.
- **Names.** `Polygon` becomes `LineStrips` (`include/glGrib/LineStrips.h`,
  `src/glGrib/LineStrips.cc`), `getNumberOfLines` becomes `getNumberOfIndices`. The format name
  `shapeline` is an option value and is kept.
- **Dead code.** `SHPPartTypeName` calls, the `max (size)` query of `Cities`, the light and
  `do_alpha` of `Lines::render`.
- **Restarts.** `GSHHG::read` adds a restart only after a kept point; no doubled restart.
- **Memory (N15).** `GSHHG::read` reads the headers first, then reserves the vectors: the peak of
  `gshhs_f.b` drops from +174 MB to +121 MB, for 111 MB of data.
- **Order: left.** `std::stable_sort` in `Scene::render` was tried and dropped. Equal scales are
  not kept in insertion order by `std::sort`: the list always holds the 10 geopoints slots, so it has more than 16
  objects and introsort is used, and `mpihalo2` draws its `field[2]` (MPI task borders, scale 1.01) before
  `field[0]` (same scale). With `std::stable_sort`, `field[0]` comes first and hides the borders
  (depth test `GL_LESS`), and `z500t850` and `stream_t1198c22` change by 92 pixels. Which object
  should win at equal scale (the first given, or the last) is a choice for the maintainer; a
  stable order where later objects win would be `std::stable_sort` with the list reversed, or
  `GL_LEQUAL`.
- **`glGribDBase2SQLite`.** It prints a usage line without argument, overwrites the `.db`, and
  reports errors with exit status 1.
- **Help.** `scale`, `selector`, `latmin`..`lonmax` say what they mean.

# Checks

`share/doc/lines/tools/check.sh` (run from the top of the source tree after the build) prints
`ok` or `FAILED` for 53 cases and exits with the number of failures; all pass. The probe
`tools/checkprobe.cc` calls `GSHHG::read` and `ShapeLib::read` and counts points, strips, doubled
restarts, segments along 180° and points at the South Pole. The `.dbf` checks convert copies of the
shipped `.dbf` in a temporary directory. The figures above are made by `tools/fixfigs.sh` (before:
the glgrib of a tree with the master line code).

# Rendering

All 207 tests were rendered with the branch (`merge-render/lines-fixes`) and compared with the
render of master (`merge-render/options-fixes`). No test failed and there is no new warning. Of the
206 tests that make images, 188 are identical. The 18 others are the tests that vary from run to
run on master: `citylight`, `mpihalo`, `palette_values`, `palette_values_grad`,
`particle_stream`, `ssmigeopoints`, `ssmigeopointlatlon`, `ssmigeopointspolar`, `stream_eurat01`,
`stream_glob025`, `stream_lambert`, `streammotion`, `ptypefixed` (42 pixels), and `isofill_level`
(10), `precipfixed` (2), `precipeurope`, `obstrackaircraft` and `roughvertical` (1 pixel). The
ones checked again (`precipeurope`, `ptypefixed`, ...) change from one run of the branch to the
next.

As the report expected, no fix changes a test image: the tests use opaque colours, no lon/lat
box, no shapefile line layer other than the départements, and no `rivers.levels`. The first
render was made with `std::stable_sort`, which changed `mpihalo2` (11,572 pixels), `z500t850` and
`stream_t1198c22` (92 pixels); after dropping it, the three tests are identical to master (see
N14, Order).

**Reference images.** None updated.

# What is left

- **Decisions** NP10 to NP14: the `.db` cache (N6, and the regeneration of the 14 shipped `.db`
  files, N5), Antarctica (N1), width and dashes (N11), the far side of the globe (N12), default
  resolutions and the départements file (N15).
- **Order of equal scales** (N14): which object wins at equal scale.
- **Not proposed in the report.** Lines stop at their last point inside the box instead of at
  its edge (N2). Errors of `--land` (also read with `ShapeLib`) and of other objects still abort
  glgrib: `--land` is not a line layer, and uncaught exceptions at the top level belong to the
  windows topic (W7). The format value `shapeline` keeps its name (an option value).
