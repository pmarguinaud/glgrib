# 1. Grids and their triangulation

glgrib never resamples a field onto a display grid. Every point of the native grid becomes a
vertex, the grid is covered by triangles whose corners are grid points, and the GPU interpolates
linearly inside each triangle. A `Geometry` (`Geometry.h`) therefore gives:

- the triangles (an index buffer), with the neighbours of each triangle and of each point;
- the position of every point, either as a buffer of (longitude, latitude) or as a formula that
  the vertex shader evaluates from the index of the point (`--field[N].geometry.gencoords.on`,
  which saves 8 bytes per point);
- the angle between the grid axes and the north (to turn grid-relative winds), and the scale
  factor of a stretched grid (to correct wind speeds);
- the search of the triangle that holds a point (`getTriangle`), used by the value under the
  cursor, contour labels, stream lines and the observation minus model.

`Geometry::load` reads the GRIB key `gridDefinitionTemplateNumber` and creates one of four
classes:

| Templates | Class | Grids |
|:--|:--|:--|
| 0 | `GeometryLatLon` | regular latitude/longitude, global or limited |
| 33 | `GeometryLambert` | Lambert conformal of AROME: tangent cone, grid placed by its centre |
| 1, 10, 13, 20, 30, 140 | `GeometryProjected` | rotated lat/lon, Mercator, polar stereographic, Lambert conformal, Lambert azimuthal equal area |
| 40 to 43 | `GeometryGaussian` | Gaussian grids, regular or reduced, octahedral, rotated, stretched (ARPEGE, IFS) |

Geometries are shared: two fields on the same grid (same MD5 of the grid description) use the
same object and the same GPU buffers.

The formulas that place the points are written once, in `src/glGrib/shaders/include/grids.h`, a
file that is both GLSL and C++ (with `glm`); the shaders and the C++ code include the same text,
and `share/doc/projection/tools/gridcheck` checks that both give the same positions on every
point of six grids.

**Projected grids.** `GeometryProjected` handles every grid which is regular on the plane of a map
projection: the points are at (x₀ + i dx, y₀ − j dy), where (x₀, y₀) is the projection of the first point
of the message; a small class gives the projection and its inverse. The Earth is the sphere or the
ellipsoid of the message (formulas of Snyder, *Map projections: a working manual*, 1987), and the latitudes
drawn are the geodetic ones. The coordinates are computed by the CPU in double precision, and stored:
`gencoords.on` has no effect. Rotated and Mercator grids may go round the globe; a grid may hold a pole.

- The wind is along the axes of the plane, or along East and North, as the message says
  (`uvRelativeToGrid`, or bit 5 of `resolutionAndComponentFlags`).
- The streamlines need coordinates where angles are kept: the plane itself, except for rotated lat/lon
  (Mercator on the rotated sphere) and for Lambert azimuthal (oblique stereographic, same centre).
- Refused, with a message: `angleOfRotation` other than 0, a mesh of 0, a grid without its parameters.

**Order of the values.** On all grids but those of template 33, the points are always numbered row by row,
from north to south, each row from west to east. When a message has another scanning mode
(`iScansNegatively`, `jScansPositively`, `jPointsAreConsecutive`, `alternativeRowScanning`), the
class `Scanning` gives the values in this order when the field is loaded, and the geometry
exchanges the first and last latitudes or longitudes: two fields with different scanning modes on
the same grid share one geometry. The flags are not read on Lambert grids (rows from south to north).

## Regular lat/lon

Points are numbered `j × Ni + i`, rows going south from the first latitude. Each cell gives two
triangles, (i, j)–(i, j+1)–(i+1, j) and (i+1, j)–(i, j+1)–(i+1, j+1). The grid is periodic when
Ni × Δλ is within 1 % of a grid step of 360°: an extra column of cells then joins the last column
to the first, so a global field has 2 Ni (Nj − 1) triangles and no seam.

## Lambert conformal

The same cells on an Nx × Ny grid in the plane of a cone tangent at the latitude LaD (spherical
Earth, a = 6 371 229 m):

- cone constant k = ± sin LaD (the sign is the hemisphere, `projectionCentreFlag`);
- radius of the equator on the cone Rₑ = a cos(LaD)^(1−k) (1 + k)^k / k;
- from polar coordinates (r, θ) in the plane: λ = LoV + θ / k and
  φ = ± (π/2 − 2 atan((r / Rₑ)^(1/k))).

Point (i, j) is at x = (i − Nux/2) Dx, y = (j − Nuy/2) Dy from the centre of the projection.
Grid-relative winds are turned by the angle between the x axis and the local east, computed with
the Jacobian of the projection.

## Gaussian grids

**Latitudes.** `computeLatgauss (Nj)` computes the Nj roots of the Legendre polynomial P_Nj, a
port of the IFS routine: Fourier coefficients of the normalised polynomial, a first guess
θ = (4k − 1)π / (4Nj + 2) + cot θ / (8Nj²), Newton iterations until the correction is below
1000 machine epsilons; the northern half is computed and mirrored.

**Points per latitude.** `pl[j]` comes from the GRIB message (reduced grids; octahedral grids have
20 + 4j points on row j from the pole). A synthetic grid with pl = 2Nj cos φ is built when only
Nj is given (the mesh of the landscape). A regular grid has no `pl` in its message: every row has Ni
points. It must cover the globe, with its first point at longitude 0; others are refused with a message.

**Triangles between two rows.** Rows j and j + 1, with n₁ and n₂ points, are stitched by a walk
like a merge:

1. two cursors start at the first point of each row;
2. at each step, the next point of each row is compared by longitude, exactly in integers:
   D = (i₁ − 1) n₂ − (i₂ − 1) n₁;
3. the cursor whose next point is further west advances, and the triangle of the two current
   points and the new one is emitted;
4. wrapping round to the first point closes the ring.

![Two rows of 8 and 5 points stitched into 13 triangles. Shaded triangles point down (two points
on the upper row), white ones up; the dashed line is the wrap-around](../fig/gaussian-rows.svg)

Each band gets exactly n₁ + n₂ triangles, without gaps or overlaps, whatever the two counts.
Rows are independent, so the bands are built in parallel (OpenMP), with offsets computed first.
For each point, the triangles just above and below it are recorded: neighbour queries and the
search of a triangle start from them. Triangles stop at the first and last rows: the small caps
around the poles (above 89.9° on a T1198 grid) are not covered.

`--field[N].geometry.triangle_strip.on` emits the same triangles as strips, with primitive
restarts where a strip must turn: about one index per triangle instead of three.

**Rotation and stretching (Schmidt transform).** ARPEGE grids are stretched by a factor c around
a pole (λₚ, φₚ). The sine of a computational latitude μ′ = sin φ′ becomes the geographic

$$
\mu = \frac{m + \mu' p}{p + \mu' m}, \qquad m = 1 - \frac{1}{c^2}, \qquad p = 1 + \frac{1}{c^2},
$$

then the point is rotated so that the computational north pole lands on (λₚ, φₚ). The view uses
the same formula for its Schmidt zoom (`schmidt.h`). Stretching changes distances: wind speeds are
multiplied by the local factor

$$
N = \sqrt{\frac{(p + \mu' m)^2}{p^2 - m^2}},
$$

and directions are turned by the angle between the computational north (towards the stretching
pole) and the geographic north. The derivation is in `share/doc/glgrib/gauss.pdf`.

![Wireframe of a stretched and rotated ARPEGE grid: the rows are circles around the stretching pole
over France, where the mesh is finest](../../glgrib/samples/gauss_wireframe/TEST_0000.png)

**Positions computed by the GPU.** With `gencoords.on`, the vertex shader only gets the index jglo
of the point, and must find its row j such that `jglooff[j] ≤ jglo < jglooff[j+1]`. Either a
buffer gives j for every point (4 bytes per point), or, with `geometry.gaussian.fit.on`, an
analytic guess: the number of points north of a latitude is modelled as linear in sin φ (classical
reduced grids) or quadratic in colatitude (octahedral grids), corrected by a polynomial of degree 3
fitted on the CPU, then by a few steps of ±1 against `jglooff`. The shader then gets
jlon = jglo − jglooff[j], λ = 2π jlon / pl[j], φ = latgauss[j], and applies the Schmidt transform.

**Locating a point.** `getTriangle (lon, lat)` takes the point to computational coordinates,
guesses its row from its latitude, corrects the guess against the Gaussian latitudes, takes the
triangle below the nearest point to the west, and walks from triangle to triangle towards the point
(`locateTriangle`): it leaves a triangle across an edge when the point and the opposite
vertex lie on different sides of the plane through that edge and the centre of the Earth
(in double precision).

**Sub-grid.** `geometry.subgrid.on` builds a coarser grid (every other row, half of the points) for
quick previews of very large grids.

## Height

Any field can be raised by another field on the same grid
(`--field[N].geometry.height.on`, `height.path`, `height.scale`): the heights are packed like a
scalar field and bound as an extra vertex attribute; the radius becomes
1 + scale × h / a (metres), or follows the value minus its minimum for other units.

## See also

- User manual, [chapter 2](../user/02-fields.md); [`share/doc/glgrib/gauss.pdf`](../../glgrib/gauss.pdf)
- Studies: `share/doc/projection` (`FIXES3.pdf`: the shared grid formulas), `share/doc/scalar`
