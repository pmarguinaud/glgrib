# 2. Contours

Contour lines are computed once, when the field is loaded (`FieldContour::setup`,
`Contour.h`), on the triangles of the grid; changing the view only redraws them.

## Levels

`contour.levels` gives the levels. With `contour.interval` d and `contour.reference` r, they are r + kd
for the integers k (`Levels.cc`, also used by the filled contours): those strictly between the extremes of
the field, or between `contour.min` and `contour.max`, included; 1000 at most. Otherwise `contour.number` levels (n, 10 by default) are
spread between `contour.min` and `contour.max` (the extremes of the field by default): level i is
min + (i + 1)(max − min)/(n + 1), so that no level equals an extreme value.

## Marching triangles

Values are linear inside a triangle, so a level crosses a triangle along one straight segment
between two edges, or not at all. A vertex is *below* level ℓ when v < ℓ, *above* otherwise (a
value equal to the level counts as above): a triangle with 1 or 2 vertices below has exactly two
crossed edges. There is no ambiguous case, unlike marching squares, and the method works on any
triangulation.

The crossing on edge AB is P = (1 − a) A + a B with a = (ℓ − v_A)/(v_B − v_A), computed on the 3D
unit vectors of the vertices and normalised back onto the sphere. The two ends are first sorted by
their index in the grid, so that the two triangles sharing an edge compute the same point to the
last bit: lines are continuous across triangles.

## Following the lines

Segments computed triangle by triangle would be unconnected; glgrib follows each line instead.
From a crossed triangle it leaves through a crossed edge whose neighbour has not been visited,
moves to that neighbour, and goes on until no such edge is left. A flag per triangle (`seen`)
records the visits; it has one extra element in front, set, so that the missing neighbour of a
boundary edge (index −1) looks visited and the walk needs no special case.

For each level, two passes:

1. the *edge triangles* (on the boundary of the domain, or next to an excluded triangle): a line
   entering the domain starts in one of them and is followed to its other end, giving the
   **open lines**. The crossing on the boundary edge itself is emitted at both ends, so open lines
   reach the boundary;
2. all the triangles: a crossed triangle not visited yet is on a **closed line**. To let it close,
   the mark of its first triangle is cleared after a few steps; when the line comes back there it
   finds no unvisited neighbour and stops, and the first point is added once more.

A null point (0, 0, 0) separates the lines in the buffer of a level.

![The contour algorithm on a 9 × 6 grid (from the study `share/doc/contour`). (a) Level 2.5: vertices
below and above, and the order of the points. (b) Three levels: a closed line and open ones.
The dashed end segments were missing at the time of the study; they are drawn
now](../fig/contour-schematic.png)

**What is shared by all levels** (`Contour::Domain`) is computed once per field: the triangles
with a missing vertex, which are *excluded* (marked visited before tracing, so lines stop at the
mask and are open there), the list of edge triangles, boundary and mask included, and, for each
triangle, the range of the sorted levels which cross it (min < level ≤ max; 4 bytes). Levels are
contoured in parallel (OpenMP), one level per thread; the two passes skip the triangles which the
level does not cross. This matters on large reduced Gaussian grids: with triangle strips, the
vertices of a triangle are not stored but computed from its number, and a level crosses few of the
triangles. On a grid of 6.6 million points with 37 levels, the picture takes 0.8 s instead of 3.3 s
on a laptop with 14 threads.

On lat/lon and Lambert grids the diagonal of every cell has the same direction, which makes the
error of the linear interpolation slightly anisotropic: it is invisible at usual resolutions.

## Storage and drawing

Each point is stored as longitude, latitude, height (for `geometry.height`) and the length of
the line so far (for dashes and labels): 16 bytes. All the segments of a level are drawn with one
instanced draw call: instance k reads points k, k + 1 and k + 2, and the vertex shader builds the
segment from points k and k + 1, recomputing the positions from longitude and latitude in the
current projection. Thin lines are line strips of two vertices; wide lines are a quad of the width
of the line plus a wedge that joins it to the next segment (`linevertex.h`). A segment touching a
separator is discarded. Dashes are computed in the fragment shader from the length along the line
and the pattern of the level.

## Labels

With `contour.labels.on`, each line longer than `contour.labels.distmin` degrees gets one label,
where its length passes half of its total, oriented along the line and turned to read from left
to right; with `labels.collision.on`, labels that would overlap one already drawn are hidden.

## Highs and lows

For `hilo.on` (class `HiLo`, for all the types that have values), a point is a high (a low)
when no point within `hilo.radius` degrees has a larger (smaller) value: rings of neighbours are
grown from the point (`getPointNeighbours`), as many as `hilo.radius` divided by the local mesh
size, and the search stops at the first larger value. It works on every grid. On a plateau, an
equal value at a point of smaller index counts as larger, so that only one point of the plateau is
labelled; missing points are crossed but not compared. Points are tested in parallel, and the
labels are then stored in the order of the grid, so that collisions always hide the same ones.

The thresholds (`hi.min`, `lo.max`...) are tested first, on the value of the point only: a high under
`hi.min` is not written, but it still prevents a smaller value nearby from being a high. A letter and its
value are two strings; the class `LabelCollision` receives the box which holds both, so that they are
hidden together, and highs and lows do not overlap.

## Values at grid points

For `values.on` (class `GridValues`), the points are chosen when the view changes.
`Geometry::sample`, which also places the arrows of vector fields, keeps points at an even distance
on the sphere: π × `values.density` / h points from pole to pole, h being the height of the window
in radians. `Geometry::sampleStep` keeps one row in `values.step` and one point in `values.step`
along each row. Missing points and values outside `values.min` and `values.max` are removed, and the
positions of the points left are kept until the density or the step changes. Then, for each view, the points of the
far side of the globe and those outside of the window are left out, so that only the strings to be
drawn are made. On the globe, they pass the depth test always,
since the field has the same height.

## Performance

On a T1798 field (10.2 million triangles) with missing values, the 10 levels take about 1.1 s on
one thread. Most of the time goes into scanning all the triangles for every level; only 0.2 to 4 %
of them are crossed. A single pass for all levels (each triangle filed under the levels between its
extremes) would make the time almost independent of the number of levels; it is not implemented.

## See also

- User manual, [chapter 2](../user/02-fields.md#contours)
- Study: `share/doc/contour/contour.pdf` (verification against matplotlib, accuracy, cost)
