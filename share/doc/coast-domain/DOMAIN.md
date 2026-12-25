---
title: "glgrib coastlines: restricting lines to a lat/lon domain at read time"
subtitle: "branch coast-domain"
date: 2026-12-25
---

# Problem

`--coast.lines.{lonmin,lonmax,latmin,latmax}` (and the same options of `--border.lines`,
`--rivers.lines`, `--departements.lines`) keep only the points of a line layer inside a lat/lon
domain. On master the domain is applied point by point, after reading everything:

- `GSHHG::read` (`.b` files, the default for coasts, borders and rivers) reads the header and all
  the points of every polygon, byte-swaps them, then tests each point;
- `ShapeLib::read` (shapefiles, `--coast.lines.format shapeline`) reads every shape with
  `SHPReadObject`, then tests each point.

A small domain therefore costs the same read time and file I/O as the whole globe. In addition,
the test that turns the domain on read `latmax` twice and never `latmin`: a domain given by
`latmin` alone was ignored.

# Design

The domain is a small class, `LonLatDomain` (new header `include/glGrib/LonLatDomain.h`), with
the semantics of master unchanged: the domain is on when one of the four bounds is not 0, a point
is kept when `latmin <= lat <= latmax` and `lonmin <= lon + k 360 <= lonmax` for `k` in
{-1, 0, 1}. Besides `contains (lon, lat)` (the old per-point test, moved), it has
`overlaps (west, east, south, north, margin)`: may a point of this bounding box be kept? A
record whose box does not overlap the domain cannot contribute any point, and is skipped without
reading its points.

**GSHHG.** Each polygon header holds its box in micro-degrees. Longitudes are stored from 0 to
360; for the polygons that cross Greenwich, `west < 0` and the points are stored from 0 to `east`
and from `360 + west` to 360, so both `[west, east]` and `[west + 360, east + 360]` are tested.
Antarctica (`west = 0`, `east = 360`, `south = -90`) and the polygons that cross 180 (stored
between 0 and 360 without a jump) need nothing special. The boxes are not exact: rounded by up to
0.024 degree in `gshhs_*.b`, and 0.14 degree for one polygon of `wdb_borders_*.b`; the box is
widened by 1 degree. A skipped polygon is passed over with `ignore` (small polygons) or `seekg`
(64 KiB and more): `seekg` drops the stream buffer, and seeking past each of the 150 000 small
polygons of `gshhs_h.b` re-read 8 KiB each time (1.2 GB of `read` calls in a first try). Polygons
not selected by the mask of the layer (lakes off, river classes) are skipped the same way; master
read their points for nothing.

**Shapefiles.** `SHPReadObject` gives the bounds only after reading the whole record. The `.shx`
offsets are already in memory after `SHPOpen` (`panRecOffset`), and each `.shp` record of a line
or polygon shape starts with its box: the reader seeks to the record, reads 44 bytes (type, box,
number of parts and points) through the shapelib file hooks, and calls `SHPReadObject` only if
the box overlaps the domain. Other shape types, or a short record, go to `SHPReadObject` as
before. The shapelib spatial index (`SHPSearchDiskTree`, `.qix` files) is not used: no `.qix`
file ships with glgrib, `SHPCreateTree` reads all the shapes to build its tree, and a linear scan
of 44-byte box reads is cheap next to the records themselves.

**Same output.** The arrays of points and indices are the same as on master, byte for byte, for
any domain: a skipped record ends the current strip exactly as its dropped points did on master
(GSHHG: the redundant restart index is kept; shapefile: one restart if the shape has points).
Without a domain nothing is skipped (apart from the polygons the mask rejects, which gave
nothing). Land layers (`--land.layers[i]`) use `ShapeLib::read` without a domain: they have no
domain options, and a land polygon cut at the domain edge could not be triangulated; nothing
changes for them.

# Measurements

`tools/lineread.cc` calls the readers of this branch (new) and those of master 18049ab8, compiled
in (old), with the masks of `Coast::setup` (levels 1 to 4); `tools/measure.sh` prints the table.
Times: median of 5 runs with the file in the page cache (warm) and of 3 runs after dropping it
from the cache with `posix_fadvise` (cold; the disk is fast). MB read: `rchar` of
`/proc/self/io`. Memory: maximum resident size of the process.

| file | domain | points | warm ms old | new | cold ms old | new | MB read old | new | RSS MB old | new |
|-----------|------------|---------:|------:|------:|------:|------:|------:|-----:|-----:|-----:|
| gshhs_c.b | globe | 12356 | 0.6 | 0.6 | 1.6 | 1.1 | 0.2 | 0.2 | 16 | 16 |
| gshhs_c.b | France | 91 | 0.5 | 0.3 | 1.0 | 0.8 | 0.2 | 0.2 | 15 | 16 |
| gshhs_c.b | 10x10 | 84 | 0.4 | 0.4 | 0.9 | 0.9 | 0.2 | 0.2 | 16 | 16 |
| gshhs_c.b | across 180 | 83 | 0.4 | 0.4 | 0.9 | 0.9 | 0.2 | 0.2 | 16 | 16 |
| gshhs_h.b | globe | 1890791 | 38.1 | 41.5 | 46.5 | 50.7 | 22.5 | 22.1 | 39 | 39 |
| gshhs_h.b | France | 13709 | 19.9 | 12.4 | 30.8 | 22.5 | 22.5 | 20.0 | 18 | 18 |
| gshhs_h.b | 10x10 | 13384 | 20.6 | 10.4 | 30.8 | 29.2 | 22.5 | 20.0 | 18 | 18 |
| gshhs_h.b | across 180 | 13094 | 22.1 | 8.1 | 28.9 | 21.3 | 22.5 | 18.8 | 18 | 17 |
| gshhs_f.b | globe | 10344508 | 207.9 | 184.3 | 230.2 | 211.0 | 95.8 | 92.1 | 185 | 185 |
| gshhs_f.b | France | 90421 | 61.0 | 24.2 | 84.0 | 51.3 | 95.8 | 66.4 | 27 | 28 |
| gshhs_f.b | 10x10 | 82016 | 60.6 | 24.2 | 99.5 | 54.5 | 95.8 | 66.5 | 27 | 28 |
| gshhs_f.b | across 180 | 81477 | 59.3 | 14.8 | 88.8 | 34.4 | 95.8 | 56.9 | 28 | 19 |
| h_L1.shp | globe | 1626465 | 61.7 | 61.1 | 72.0 | 70.2 | 35.3 | 35.3 | 41 | 41 |
| h_L1.shp | France | 11973 | 47.0 | 24.6 | 58.0 | 35.4 | 35.3 | 28.4 | 23 | 23 |
| h_L1.shp | 10x10 | 13225 | 46.0 | 24.7 | 56.3 | 38.4 | 35.3 | 28.5 | 23 | 23 |
| h_L1.shp | across 180 | 12371 | 45.1 | 22.0 | 54.7 | 40.7 | 35.3 | 26.1 | 23 | 18 |

`h_L1.shp` is `GSHHS_h_L1.shp`. Domains: France = lon -5..10, lat 41..52; 10x10 = lon 100..110, lat 0..10; across 180 = lon
170..190, lat -50..-30 (New Zealand). Times vary by about 10 % between runs (the globe rows
differ by noise only).

- With a small domain the read time is halved at resolution h and divided by 2.5 to 4 at f; for
  the whole globe nothing changes. At resolution c the file is 180 kB and nothing is measurable.
- Bytes read drop less (h: -11 to -16 %; f: -30 to -40 %): `gshhs_h.b` holds 153 000 polygons
  with a median of 5 points, and their headers are spread over the whole file, so most pages are
  read anyway; the large polygons (the 10 polygons of 64 KiB or more hold 17 % of `gshhs_h.b`)
  are the ones jumped over. Going further would need an index of the headers.
- Memory: the kept points were already the only ones stored; the peak drops only when a large
  polygon (Eurasia, 1.1 MB of points at h) is skipped instead of read into the temporary buffer.
- For a shapefile the gain comes from the shapes not decoded; Eurasia, Africa and the Americas
  are single shapes that still have to be read for any domain that touches them. The Natural
  Earth land file (11 multipolygons) gains nothing.

These reads are a small part of glgrib start-up; the gain matters for repeated or batch runs on
a regional domain with the full or high resolution coastlines.

# Checks

`tools/check.sh` (run from the top of the tree after the build; 101 checks, all passing) builds
`lineread` with `tools/build.sh` and checks:

1. Same arrays (number of points, of indices, hash of both) for the old and new readers, for 11
   domains (none, France, a box on the coast of Normandy inside the box of Eurasia, 10x10, across
   180 written 170..190 and -190..-170, the Antarctic band, a box west of Greenwich, a box across
   0 written 350..370, the whole globe, and `lonmin > lonmax`, empty on master) and 7 files
   (`gshhs_c.b` and `gshhs_h.b` with and without lakes, `wdb_borders_i.b`, `wdb_rivers_i.b`,
   `GSHHS_c_L1.shp`, `GSHHS_h_L1.shp`): 77 cases.
2. Across 180: both ways of writing the domain give the same points, on both sides of 180.
3. Polygons partly inside the domain are kept (Normandy box: more than 100 points of Eurasia).
4. No domain: all points.
5. A small domain reads fewer bytes (GSHHG and shapefile).
6. The header boxes of all the GSHHG files shipped are within 1 degree (the margin) of their
   points (largest: 0.14 degree).
7. `latmin` alone turns the domain on.

Two tests are added to `scripts/runtest.pl`, with their reference images:

- `coast_domain`: coasts and lakes of `gshhs_h.b` restricted to the France domain; the domain
  crosses Greenwich, so the polygons with `west < 0` (Eurasia) are involved;
- `coast_domain180`: the shapefile `GSHHS_h_L1.shp` restricted to lon 165..185, lat -48..-33
  (New Zealand and the Chatham Islands, at -176.5).

![coast_domain](fig/coast_domain.png){width=45%} ![coast_domain180](fig/coast_domain180.png){width=45%}

All tests rendered: no existing image changes (next section).

# Render

All 209 tests of `scripts/runtest.pl` rendered with the branch, compared with the render of
master (`compare -metric AE`, and with `-fuzz 3%`): no test fails; 189 images are identical; the 2
new tests have no master image; 18 differ, all in the known run-to-run noise of the Intel driver
(MSAA): `mpihalo`, `particle_stream`, `streammotion`, `ptypefixed` (48 pixels), `citylight`,
`palette_values*`, `ssmigeopoint*`, `stream_*`, and 1 to 10 pixels for `glob025verticaltke`,
`isofill_level`, `obstrackaircraft`, `precipeurope`, `precipfixed`, `verticaltkelevel`. None of
them uses a line domain, and without a domain the readers return the same arrays as master
(check 1). No reference image changes; the references of the 2 new tests are added.

# Possible extensions

- **Domain from the field.** The domain could be taken from the domain of the first field (the
  box of its grid, widened a little) when `--coast.lines.lonmin` and the others are not given, for
  regional fields (AROME, Lambert grids). This is a behaviour choice: coasts outside the field
  would vanish when the view moves.
- **Other line layers.** Borders and rivers use `GSHHG::read`, and the départements use
  `ShapeLib::read`: they get the skip already when their domain options are given. The
  départements shapefile (30 MB, 102 shapes) would gain the most.
- **Header index.** For GSHHG, a side file of the polygon headers (44 bytes each, 6.7 MB for
  `gshhs_h.b`), or a copy of the file sorted by tiles, would bring the bytes read down to the
  polygons kept.
- **Land.** Land layers could skip shapes outside the view, whole shapes only (no cut).
