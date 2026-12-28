# GSHHG reads with an index of pieces (NP14 D)

## Problem

A GSHHG file (`gshhs_*.b`, `wdb_borders_*.b`, `wdb_rivers_*.b`) is a sequence of records: a
44-byte header (bounds, level, number of points), then the points. There is no table of
contents, so each read walks every header, and a record is kept or skipped as a whole by its
bounds. At `f`, the outline of Eurasia and Africa is one record of 1.18 million points: any box
in Europe or Asia reads all of it. A box around Brittany at `f` read 1.24 million points to keep
28 000, in about 44 ms, every time the view moved to a new box (`--coast.lines.resolution auto`).

## What the index is

`GSHHG.cc` keeps, for each file read (cache keyed by the resolved path, checked against the size
and modification time of the file, one mutex per file):

- the headers of all the records, with the offset of their points;
- for each record whose points have been read once, its pieces of at most 256 consecutive points,
  with the bounds of the points of each piece and of the segment that joins it to the previous
  piece. Longitudes are unwrapped the short way, as `LonLatStrips` draws the segments, so a piece
  whose bounds miss the box holds no point and no segment in the box.

The file is not changed and nothing is written to disk.

## How a read uses it

- **First read of a file**: one pass over the file, as before; the headers are checked and kept,
  and each record whose points are read is cut into pieces.
- **Next reads**: no walk of the headers. For each selected record whose bounds meet the box, the
  pieces that meet the box are read in runs of consecutive pieces (one seek and one read per run).
  A skipped piece ends the strip, as its points would have. A run after a skipped piece starts with
  the last point of that piece, which is outside the box, so the segment entering the box is drawn
  as before. A record read for the first time is read whole and cut into pieces.

The points and strips are the same, value for value, as reading whole records:
`tools/check.sh` compares them for 11 files (coast `c` to `f`, borders and rivers `i` to `f`),
6 boxes (Brittany, across the date line, the two polar caps, Indonesia, North America) and two
orders (the index filled by the box itself, or by a read without box): 66 of 66 identical.

## Measures (warm, read only, `GLGRIB_LINES_LOG=1`)

Pan across Brittany at `f` in the shell (16 views, fov 0.1, `auto`), master and this branch:

| Read | Points | master | branch |
|:--|--:|--:|--:|
| first (whole file walked) | 1 465 | 44 ms | 50 ms |
| next boxes (5 reads) | 5 366 – 18 328 | 41.2 – 43.2 ms | 3.0 – 4.6 ms |

The 32 frames are identical (0 pixels differ). `gshhs_f.b` boxes, second read against first:
Brittany 4.7 ms against 72 ms, western Europe 11 ms against 78 ms, Indonesia (1 million points
kept) 52 ms against 138 ms.

## Limits

- The first read of a file is about 6 ms (14 %) slower: the pieces of the records read are cut.
- Memory: about 24 MB for the index of `gshhs_f.b` (188 612 records, 215 971 pieces), 3 MB for
  `wdb_rivers_f.b`, 0.2 MB for `wdb_borders_f.b`; kept until the end of the process.
- The index is not kept on disk: each run pays the first read again.
- Shapefiles (`ShapeLib::read`) are not indexed.

## Checks

`share/doc/lines-index/tools/check.sh` (66 cases and times); `lines-resolution` 77 ok,
`coast-domain` 122 ok, `lines` 105 ok; the 8 line tests render identically.
