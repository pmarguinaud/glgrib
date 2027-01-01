# 5. Vertical sections

A vertical section (`FieldVertical`) is a wall standing on the globe along a chain of
great-circle arcs, made of one field per level. Its columns are the points where the arcs cross
the edges of the grid triangles, so the section uses the same linear interpolation as the other
field types, without resampling.

## The walk along an arc

The arc from p₁ to p₂ lies in the plane of normal n = p₁ × p₂; each of its points has an angle t
from p₁, between 0 and T (the angle between p₁ and p₂). A triangle crossed by the plane has
exactly two edges whose vertices lie on either side of it: the arc enters by one and leaves by the
other. Each crossing is computed in double precision, with its weight on the edge and its t.

1. **A first triangle.** A point of the arc just after the start (t₀ + 0.1 h, h being half the
   median edge of the grid) is located with `Geometry::getTriangle`; starting a little past the
   end point avoids the ambiguity of an end point on a grid point. The start triangle is the
   first one, searched breadth first among the neighbours, whose crossings enclose that point (an
   arc along a grid edge could otherwise start on the wrong side).
2. **Walk back** across the lower crossing, to the triangle that holds p₁, or to the edge of the
   domain.
3. **Walk forward:** push p₁ (or the point where the arc enters the domain), then in each triangle
   push the exit crossing and move to the neighbour across that edge, until the exit is beyond T;
   push p₂.
4. **Holes.** At the edge of a limited-area domain the piece is closed; the next entry is the first
   crossing of the arc with one of the boundary edges of the domain, listed once per field (exact,
   one pass). The polar caps of Gaussian grids, which the triangles do not cover, and any hole
   smaller than one grid cell are bridged without a break; an end point inside a cap takes its
   value from the nearest triangle (barycentric weights, negative ones set to 0).

t is unwrapped along the walk (one large triangle on the far side of a stretched grid can span
the jump from +π to −π); a `seen` flag per triangle and bounds on every loop make the walk safe.
Crossings closer to the previous point than 1 % of the length of their edge (the arc goes through a vertex) are dropped. On T1798 (4.3 M points), 32
sections take 0.46 s, the time of reading the field alone; the former method, which contoured the
function n · p on the whole grid for each section, took 6.6 s.

The columns are then laid out by their angle along the chain, and each level is interpolated at
the crossings with the same weights: an Nx × Nz grid of values.

## Heights

Each level gets a height, in Earth radii above the surface:

| Source (`vertical.height.*`) | Height of level k |
|:--|:--|
| `uniform.on` (default) | k × dz, with dz = `top`/(Nz − 1) (`top` = 0.1 Earth radius) by default |
| `constant.levels` | the values given, in Earth radii |
| `level.on` | from the GRIB level of each file: pressure levels through the standard atmosphere, heights above the ground, model levels through their hybrid coefficients |
| `path` | one geopotential or height field per level: a height per point and level |

Heights in metres are multiplied by `exaggeration` / a (automatic: the top of the wall at
`top`). For model levels, the pressure of level L is the mean of its half levels,
p = ½ (A_{L−1} + B_{L−1} p_s + A_L + B_L p_s), then its standard-atmosphere height; the surface
pressure p_s is the standard 1013.25 hPa, or the field of `height.surface.path` (in Pa or its
logarithm), which makes heights vary along the section and hides the levels below the ground.
`height.ground.path` (orography) hides the points under the ground too.

![Model level, pressure level and level above the ground across the Andes: with the standard
surface pressure (left), and with a surface pressure field, where 950 hPa is below the ground
and hidden (right)](../fig/vertical-hybrid.png)

With `geometry.height.on`, the wall stands on the relief of `geometry.height.path`, at the scale
of the relief.

## Drawing

`VERTICAL.vs` builds the quads between two columns and two levels; a separator between pieces
puts its quads outside the clip volume. A single level is drawn as a ribbon from the ground to
`top`. With the light on, the normal of each quad (the plane through its two columns) is turned
towards the light, so both faces are lit. A wall has no meaning on a plane projection, where it is
not drawn.

## Panel

`--section.on` draws the same values in a plane (class `Section`). `FieldVertical` keeps, in a
`SectionData`, the distance of each column along the path (angle × 6371 km), the values, and the
pressure and the height of each point:

| Level | Pressure | Height |
|:--|:--|:--|
| pressure level | its own | standard atmosphere, or the height file of the level |
| model level | from A, B and p_s | standard atmosphere, or the height file |
| height above the ground or the sea | standard atmosphere | its own |

The pressure axis is logarithmic. In each column, the levels are put in the order of their heights:
a level at 20 m and a level at 950 hPa cross where the ground rises. The values are linear in the
triangles between two columns and two levels, and the fragment shader looks up the palette for each
pixel. A triangle with a missing point is not drawn.

The ground comes from `ground.path` (height), `surface.path` (pressure) or the relief. To draw a
height on a pressure axis, or a pressure on a height axis, the column of the height files is
interpolated if there is one, and the standard atmosphere is used otherwise. The ground is drawn over
the values, which continue under it.

Labels are taken from a list of usual pressures (1000, 500, 200 ..., then 700, 300, 850 ...), each
one kept if it has room, or are multiples of 1, 2 or 5 × 10ⁿ. Without any known level, the axis has
no labels and the levels are equidistant.

## See also

- User manual, [chapter 2](../user/02-fields.md#vertical-sections)
- Study: `share/doc/vertical` (`WALK.pdf`, `HEIGHTS.pdf`, `FIXES.pdf`)
