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
| N2 | fixed (NP1) | each bound applies on its own; default box −90..90, all longitudes; `lonmin > lonmax` crosses 180°; one restart per gap; lines cut at the edge of the box (see *Items left, done*) |
| N3 | fixed (NP9) | `--rivers.levels`; warnings for `lakes`, `countries`, `regions`, `sea`, `levels` with a shapefile, `selector` with a GSHHG file |
| N4 | fixed (NP4) | shapefiles drawn as lines drop their points at the South Pole and their segments along 180°; `--land` keeps whole rings |
| N5 | fixed in part (NP3) | the `.dbf` reader; the shipped `.db` are not regenerated and the cache stays where it is (decision NP10) |
| N6 | left: decision (NP10) | `.db` cache next to the shapefile |
| N7 | fixed (NP2) | read errors of line layers, cities and `--land` are reported, the layer is switched off, glgrib goes on; GSHHG files checked; a `.shp` is read as a shapefile |
| N8 | fixed (NP5) | only arcs and polygons are accepted; a new strip at each record |
| N9 | fixed (NP6) | the 13 `setup` functions store the options before `if (! o.on) return;` |
| N10 | fixed (NP7) | `MONO.fs` writes the alpha of `color`; dead uniforms removed |
| N11 | left: decision (NP12) | width and dashes |
| N12 | left: decision (NP13) | far side of the globe |
| N13 | fixed (NP8) | GSHHG and the `.dbf` header decoded byte by byte |
| N14 | fixed in part (NP9) | one copy of the options, `Polygon` renamed `LineStrips`, dead code, restarts, `glGribDBase2SQLite`, help; the order of equal scales is left (it changes 3 images, see below; decided later as OP14, done on `opengl-fixes`) |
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
  `GL_LEQUAL`. (Decided later as OP14: stable order with `GL_LEQUAL`, implemented on
  `opengl-fixes`.)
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

# Decisions NP10–NP14

Decisions of the maintainer of 2026-12-25 (`share/doc/decisions`, rows NP10 to NP14), one commit
each, in the order NP10, NP13, NP11, NP14, NP12.

| Decision | Done | Options |
|---|---|---|
| NP10: no attribute cache | `.dbf` read into an in-memory SQLite table only with a selector; 14 `.db` files and `glGribDBase2SQLite` removed | none |
| NP13: far side of the globe | hidden in `XYZ` by a clip distance (`MONO.vs`, `CONTOUR.vs`); plane projections unchanged; no option | none |
| NP11: Antarctica | GSHHG level 5 or 6 added to the coast; for `GSHHS_x_L1.shp`, `GSHHS_x_L5.shp` or `_L6.shp` added | `--coast.antarctica` `ice_front` (default), `grounding_line`, `none` |
| NP14: default resolutions | `wdb_borders_h.b` and `wdb_rivers_h.b` by default, like `gshhs_h.b` | none (`resolution auto` later) |
| NP12: width and dashes | contour line code (`linevertex.h`, program `CONTOUR`) for wide or dashed lines | `--X.lines.width`, `--X.lines.dash.patterns`, `--X.lines.dash.length` |

## NP10: no attribute cache

`DBase::convert2sqlite` becomes `DBase::toSQLite (path, db)`: the fixed reader fills table `dbase`
of a database given by the caller. `ShapeLib::read` opens `SQLite (":memory:")` only when a
selector is given, runs `SELECT rowid FROM dbase WHERE <selector>` and drops the database; without
a selector the `.dbf` is not read. Nothing is written to disk, so read-only installations and
shapefiles without `.db` work. The 14 `.db` files are removed from git (`git rm --cached`; the
data directories are not touched), as are `glGribDBase2SQLite.cc`, its make and CMake rules
(`GLGRIB_WITH_TOOLS` now builds `gshhs_clean` only), and the line about `.db` files in
`packaging/debian/copyright`. The `.dbf` checks of N5 use a small tool, `tools/dbf2db.cc`, that
copies the in-memory table to a file with `VACUUM INTO`.

Cost, measured by `check.sh` with the probe on `GSHHS_h_L1.shp` (144,749 records, the largest
`.dbf`): 0.08 s and 42 MB without selector, 0.24–0.35 s and 46 MB with `level = 1`: about
0.2 s and 4 MB more, less than the 0.77 s and 10 MB of the report (which wrote the `.db` on
disk). The `departements` test was identical after this commit.

## NP13: far side of the globe

`View::getFarSidePlane` returns (n, c) such that a point p of the unit sphere is hidden by the
sphere when p · n < c: n is the camera position and c = 1 for the perspective camera (beyond the
horizon), n the direction towards the camera and c = 0 for the orthographic one; nothing is
hidden when the camera is inside the sphere. `Lines::render` passes it to the shader and enables
`GL_CLIP_DISTANCE0` in the `XYZ` view only; `MONO.vs` (and `CONTOUR.vs` for wide lines, see NP12)
set `gl_ClipDistance[0] = dot (normalize (p), n) − c`. There is no `lines.far` option. The grid is
not a line layer and still shows its far side.

![NP13: coast and borders, globe centred on 180°, before (left) and after (right).](fig/np13_farside.png)

## NP11: Antarctica in the coast

`--coast.antarctica` (checked values `ice_front grounding_line none`, default `ice_front`). For a
GSHHG file, `Coast::setup` adds the pair (0xff, 5) or (0xff, 6) to the levels read. For a
shapefile named `GSHHS_x_L1.shp`, the shapes of `GSHHS_x_L5.shp` or `GSHHS_x_L6.shp` are added
(`Lines::setup` takes a list of extra shapefiles; `ShapeLib::read` now numbers the points after
those already in the vectors); a warning is printed if that file is missing, and other shapefiles
get no Antarctica. The seams of the L5/L6 polygons are dropped as for any shapefile drawn as
lines (N4).

![NP11: `ice_front`, `grounding_line`, `none` (GSHHG file, view from the South Pole).](fig/np11_antarctica.png)

## NP14: default resolutions

`--border.lines.path` and `--rivers.lines.path` default to `wdb_borders_h.b` and
`wdb_rivers_h.b`. The `resolution` option with `auto` is left for later.

## NP12: width and dashes

`OptionsLines` gets `width` (pixels, default 0), `dash.patterns` (a string; a character equal to
the first one is drawn, as for `--field[i].contour.patterns`) and `dash.length` (pixels, default
10; dashes are on when `dash.patterns` is not empty), so every line layer has them: `coast`,
`border`, `rivers`, `departements` (the grid has its own code and no new option). With width 0
and no pattern, `LineStrips` keeps the vertex and index buffers and `MONO`: images are unchanged.
Otherwise `LineStrips::setup` writes the strips as one sequence of points separated by
(0, 2π), as `FieldContour::isoline_data_t`, plus the distance along the line when dashed, and
`LineStrips::render` draws one instance per segment with the program `CONTOUR`: a 2-point
`GL_LINE_STRIP` when thin, 4 triangles when wide, width and dash length converted with
`View::pixelToDistAtNadir` as for contours. GPU memory: 8 bytes per point plus 4 when dashed,
against 12 bytes (vertices and indices) for thin lines.

![NP12: width 0 (left); coast width 3 and borders width 2 (middle); coast dashed `XXXX----`, borders width 3 dashed `XX--` of 20 pixels (right).](fig/np12_width.png)

## Checks

`check.sh` has new sections NP10 to NP14 (the N5 and N14 cases of `glGribDBase2SQLite` are
replaced): selector in a read-only copy without `.db`, no `.db` written anywhere, timing; far
side hidden for a coast and borders limited to 60° W–60° E on a globe centred on 180°
(perspective, orthographic, wide and dashed lines), drawn in `LATLON` and on a globe centred on 0°;
the three `antarctica` values for GSHHG and shapefiles, and a wrong value rejected; default paths;
width 0 identical to the default, width 3 and dashes visible, options for the 4 layers.
`check.sh` now prints 83 cases; all pass.

## Rendering

All 207 tests were rendered with the branch (`merge-render/lines-decisions`) and compared with
the render before the decisions (`merge-render/lines-fixes`, identical to master) and with a
render made after NP14 and before NP12 (`merge-render/lines-np14`). No test failed.

- **NP12 changes no image**: between `lines-np14` and the final render, only the noisy tests differ
  (`citylight`, `mpihalo`, `palette_values*`, `particle_latlon`, `particle_lambert`,
  `particle_stream`, `streammotion`, `ptypefixed`, and 1 or 2 pixels in `contourlabels`,
  `glob025verticaltke`, `precipeurope`, `precipfixed`, `verticaltkelevel`).
- **53 tests change** beyond `-fuzz 3%`, outside the noisy tests; their reference images are
  updated (`TEST.gif` rebuilt for `interpolation`, `particle_glob025`, `particle_t1198c22`):
  - `coastlines` (22,461 pixels): borders and rivers at `h` (NP14);
  - `mercator_origin`, `polar_origin`, `windlatlon` (plane projections): the Antarctic coast (NP11);
  - the 49 globe tests (`aro`, `coastlines`, `contour_aro2`, `contourlabels2`, `departements`, `fixedpalscalrough`, `fixedpalscalsmooth`, `fixedpaltemp`, `gauss_greenwich`, `gauss_wireframe`, `glob01`, `interpolation`, `isofill_light`, `isofill_missing`, `isofilltemp`, `landscape_eurat01`, `missingvalue`, `obsall`, `obskmglobe`, `obslevel`, `obsocean`, `obsombmodel`, `obspickchannel`, `obsqc`, `obsqcflag`, `obsqchide`, `obssalinity`, `obswindarrows`, `obswindbarbs`, `obswindow`, `particle_glob025`, `particle_t1198c22`, `points_scalar`, `points_scalar_rot`, `small`, `stream_t1198c22`, `vector`, `vector_glob25`, `vector_t1798`, `verticalcap`, `verticalgeopotential`, `verticalground`, `verticalhybrid`, `verticallevel`, `verticallight`, `verticalshort`, `verticalsingle`, `wind_arp`, `wind_glob25`, `wind_t1798`): the coasts and départements of the far hemisphere are no longer
    drawn through the globe (NP13), from 37 pixels when only the antipodes show through a regional
    field (`aro`, `vector`, `contour_aro2`) to 13,683 (`obskmglobe`); and the Antarctic coast where
    the view shows it (NP11: `glob01`, `small`, `wind_glob25`, `particle_glob025`...).

Spot checks of the differences (`departements`, `aro`, `verticalcap`, `glob01`, `windlatlon`)
showed only these changes. The particle tests have a data race fixed on `tests-fixes` only;
`particle_glob025` and `particle_t1198c22` (Antarctica over the landscape) were identical to
master at frame 0 before the decisions and are updated, `particle_latlon` (growing differences
from frame 1, identical frame 0) is left as noise.

# Items left, done

Two items of "What is left" that need no decision, one commit each.

## Lines cut at the edge of the box (N2)

Before, a line limited by `latmin`, `latmax`, `lonmin`, `lonmax` stopped at its last point inside
the box, short of the edge by up to one segment (about 0.4° at resolution `h`, several degrees at
`c`). Now each segment that crosses the edge is cut there: the class `LonLatStrips`
(`include/glGrib/LonLatSelection.h`), used by `GSHHG::read` and `ShapeLib::read`, computes the
parts of each segment inside the box (`LonLatSelection::clip`, an interval of the segment
parameter for the latitudes and one for each turn of the longitude box) and adds the crossing
points. The segment goes the short way, so a segment across 180° is cut right, and a box across
180° (`lonmin > lonmax`) works the same way; a segment that leaves the box and comes back gives
two pieces. Lon and lat are interpolated linearly, as the lines are drawn between their points.
Without a box nothing changes (same points, same restarts); the seams of N4 (South Pole,
segments along 180°) are handled before the cut. The band 30° N–60° N of `gshhs_h.b` now has
444,128 points (186 crossing points added), none outside the box.

![N2: coast and borders at resolution `c` limited to 42° N–52° N, 6° W–14° E; after, the lines reach the edges of the box.](fig/fix_n2_edge.png)

## Errors of `--land` (N7)

`Scene::setLandOptions` now goes through `setLayerOptions`, like the line layers and the cities:
an error of `ShapeLib::read` (missing file, bad selector, wrong shape type) prints
`Error: Cannot open Shapefile data : nofile.shp`, the land is set up again switched off with the
options given, and glgrib goes on (exit status 0); in the shell, `set` with a wrong path leaves
`--land.off` and a later `set` with a right path and `--land.on` draws it.

## Checks

`check.sh` has new cases: segments of a one-segment shapefile cut at the lon edges, the lat edges,
across 180° with a box across 180°, leaving and entering the box, and unchanged inside it; for
four boxes of `gshhs_h.b` (band, box, box across 180°, box across 0°) and a box of the shapefile
`GSHHS_h_L1`, no point outside the box, points on the edge, and no segment longer than without a
box; `--land` with a missing file (exit status, message) and in the shell. The probe
`tools/checkprobe.cc` counts the points outside the box and on its edge, the longest segment, and
has a mode `arc` that prints the points of one segment. `check.sh` now prints 105 cases; all pass.
The figure was made with the glgrib of this branch before and after the change.

## Rendering

All 207 tests were rendered (`merge-render/lines-left`) and compared with the render of the
decisions (`merge-render/lines-decisions`). No test failed and the warnings are the same. Of the
206 tests that make images, 186 are identical; the 20 others are the noisy tests (`citylight`,
`mpihalo`, `palette_values`, `palette_values_grad`, `particle_stream`, `ptypefixed`,
`ssmigeopointlatlon`, `ssmigeopointspolar`, `stream_eurat01`, `stream_glob025`,
`stream_lambert`, `streammotion`, `isofill_level`, `obstrackaircraft`, `precipfixed`) and 1
pixel in `contourlabels`, `glob025verticaltke`, `precipeurope`, `verticalground`,
`verticaltkelevel`. No test uses a lon/lat box or a wrong `--land` path, so no image was expected
to change. **Reference images.** None updated.

# What is left

- **Later** (NP14): a `resolution` option with `auto`, the cost of the line layers, and lines
  limited to a lat/lon domain at read time are deferred by the maintainer; the départements file
  is not simplified.
- **Not proposed in the report.** Uncaught exceptions of other objects (`--scene.image`, fields,
  ...) at the top level belong to the windows topic (W7). The format value `shapeline` keeps its
  name (an option value).
- The order of equal scales (N14) is no longer left here: it was decided as OP14 (stable draw
  order, `GL_LEQUAL`, last drawn wins) and is implemented on the branch `opengl-fixes`.
