# 6. Lines and land

## Reading lines (`Lines`, `GSHHG`, `ShapeLib`, `TextData`)

Line layers read a GeoJSON or text file (below), a GSHHG/WDBII binary file (big-endian records: a header with the level,
the bounding box in micro-degrees and the number of points, then the points) or an ESRI shapefile
through shapelib. The result is a list of (lon, lat) points and an index buffer of strips, with
a restart marker between lines; they are drawn by the `MONO` program with the instanced segment
technique of the contours (chapter 2): widths, dashes, joins.

**Selection.** A record is kept by its level (coasts 1, lakes 2–4, Antarctica 5 or 6; border
and river classes). A shapefile selector is an SQL condition on the attributes: the `.dbf` is read
into a temporary in-memory SQLite table, queried once.

**GeoJSON and text files** (`TextData`). The JSON parser is recursive and keeps numbers as written; the
geometries of features and of collections, nested or not, are gathered in one list, and polygons give their
rings. The properties are put in an in-memory SQLite table for the selector; a property whose values are all
numbers is compared as a number, except codes such as `01`. A segment is straight in longitude and latitude and
goes the short way in longitude; a point is added every degree at most, otherwise the chord of a long segment
would pass under the surface of the globe.

**Domains.** A layer may keep only a lat/lon box (`lines.latmin` ...; the box of the fields with
`lines.fit.on`; the box of the view with `resolution auto`, below):

- a record whose bounding box does not meet the domain is skipped without reading its points:
  for GSHHG the header holds the box (both [west, east] and [west + 360, east + 360] are tested
  for polygons across Greenwich), for shapefiles the reader seeks to each record through the
  `.shx` offsets and reads only its 44-byte header (type and box) before deciding;
- the points of the records kept are tested one by one (longitudes modulo 360°, so a box may
  cross 180°), and the lines are cut at the edge of the box: the segment that leaves the box ends
  on its edge.

Shapefile polygons drawn as lines would show their seams: the edges along ±180° and the segments
to the South Pole of Antarctica are dropped.

**The far side.** On the globe, a line on the far side of the Earth would show through the
transparent parts of the scene. The vertex shader sets a clip distance `dot (p, n) − c`, with n
and c from the camera (the horizon plane in perspective, the plane through the centre in
orthographic view): hidden parts are clipped.

## Choosing the resolution

GSHHG simplifies its full resolution with tolerances of 25, 5, 1 and 0.2 km for `c`, `l`, `i`,
`h`. `resolution auto` takes the coarsest file whose tolerance is not above the size of a pixel at
the centre of the view (`View::pixelToDistAtNadir`, measured over an eighth of the screen height
for accuracy), multiplied by the width of the lines: the lines are then within about a pixel of
the full resolution. A *hysteresis* keeps the current file until a pixel is 1.25 times past a
threshold: the new level is the current one clamped between the levels of a pixel 1.25 times
larger and 1.25 times smaller.

At `h` and `f`, the whole world is 1.6 and 9.5 million points (43 and 147 ms), while the view
covers less than 1000 km: only the box of the view is read, from the latitudes and longitudes of
64 points of the edge of the screen (all longitudes when a pole is visible; the whole file when the
edge leaves the Earth), widened by half its size, and kept while the view stays inside it.
`Scene::updateLinesResolution` compares, at each frame, what the view asks for with what each layer
holds, and reads a layer again only when they differ.

**The index of pieces.** A GSHHG file has no table of contents, and a record is kept or skipped
as a whole: at `f`, the outline of Eurasia and Africa is one record of 1.18 million points, so any
box in Europe or Asia would read all of it (1.24 million points read to keep 28 000 around
Brittany, 41–43 ms for each new box). `GSHHG` therefore keeps in memory, for each file read
(checked against its size and modification time), the headers of all the records with the
offsets of their points, and cuts each record read into pieces of at most 256 points, with the
bounds of the points of each piece and of the segment that joins it to the previous one
(longitudes unwrapped the short way, as the strips are drawn). The first read is one pass over
the file, as without index (about 6 ms slower, the pieces being cut); the next ones read only the
pieces that meet the box, in runs of consecutive pieces (one seek and one read per run). A run
after a skipped piece starts with the last point of that piece, so the segment that enters the
box is kept: the points and the strips are the same as when reading whole records. A new box over
Brittany at `f` then takes 3–5 ms. The index of `gshhs_f.b` takes about 24 MB, kept until the end
of the process; nothing is written to disk, and shapefiles are not indexed.

**Reads in the background.** In a window, once a layer has lines, a new read (another resolution
or box) runs on another thread (`std::async`), and the layer keeps drawing its current lines until
the result arrives. Between two frames the scene collects the reads that have finished and
uploads the latest one; the results of older requests are dropped (the view has moved on), and the
thread wakes the window when it ends. A frame then waits at most a few ms, instead of the 30–60 ms
of a first read at `f` or of the départements. Off screen, in the synchronous shell, at the first
frame and when options change, the lines are read in the frame, and an image written
(offscreen frame, `snapshot`) waits for the reads running: images do not depend on timing.

The départements have one file only; `share/glgrib/coastlines/departements` holds simplified copies
for `i` and `h` (`src/departementsSimplify/simplify.py`): shared boundaries are simplified once
(Douglas–Peucker, as TopoJSON does), so neighbours still fit.

## Land (`Land`, `ConstrainedDelaunay`, `Subdivide`)

Land is filled with a constrained Delaunay triangulation (the CDT library) of each ring of the
GSHHS shapefiles. The largest ring, Eurasia, has 34 000 points at `i` and 140 000 at `h`; rings
cross the 180° meridian, and Antarctica runs through the South Pole.

1. **Order.** Rings are sorted by size, largest first, and triangulated in parallel (OpenMP,
   dynamic schedule), so that the few large rings do not finish last.
2. **Projection.** The points become unit vectors; c is their normalised sum. The ring is
   projected stereographically from −c onto the plane tangent at c: the projection is conformal
   and covers the whole sphere but −c, so a ring around a pole or across the date line becomes an
   ordinary planar polygon. The axes are chosen so that counter-clockwise in the plane is
   counter-clockwise seen from outside the sphere: triangles face outwards.
3. **Triangulation.** Identical points are merged; the edges of the ring are inserted as
   constraints, and where two edges cross, a point is added at the crossing instead of failing.
   The triangles inside the ring are kept by the even–odd rule. CDT computes in double precision
   with robust predicates.
4. **Added points** are projected back to (lon, lat) and stored right after the points of their
   ring. A ring that cannot be triangulated is left unfilled with a warning; this does not happen
   with the shipped files or Natural Earth 10m.

**Subdivision.** Large flat triangles would cut below the sphere: `Subdivide` splits every edge
longer than `subdivision.angle` (1°), inserting points on the great circle, and triangulates the
affected triangles again (in two passes: triangles with one or two long edges, then the rest).

Each layer (land, lakes, islands in lakes, Antarctica) has its buffers, colour and radius (1.000,
1.001, 1.002), so that lakes are drawn over land and islands over lakes.

![The Lena at Yakutsk at `h` resolution: the river is part of one lake ring (L2) of 2 096 points, a
few pixels wide, filled completely](../../glgrib/samples/land_rivers/TEST_0000.png)

**Data.** The shapefiles are those of GSHHG 2.3.7, with the self-crossing rings repaired by
`src/gshhsClean/gshhs_clean`: it finds crossings exactly (with CDT, crossing edges not allowed, on
the float coordinates glgrib uses) and repairs them by the nonzero winding rule (a loop outside the
ring becomes a ring of its own, a fold inside it is dropped). `README.cleaning.txt` lists every
change. Natural Earth 10m land is cleaned the same way.

Until November 2026 glgrib used its own ear clipping (`EarCut`), which left long rivers partly
unfilled and failed on Natural Earth; CDT is 2.7 times faster on 14 threads, for 90 MB more memory
at `h`.

## See also

- User manual, [chapter 4](../user/04-maps.md)
- Studies: `share/doc/lines` (`LINES.pdf`, `FIXES.pdf`), `share/doc/coast-domain`,
  `share/doc/lines-resolution`, `share/doc/lines-index` (`INDEX.md`), `share/doc/lines-async`
  (`ASYNC.md`), `share/doc/earcut` (`triangulation-comparison.pdf`)
