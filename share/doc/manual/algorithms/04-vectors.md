# 4. Vectors, stream lines and particles

The three vector types read u and v (`Loader::uv2nd`) and turn them into speed and direction,
with the corrections of the grid: grid-relative components (`uvRelativeToGrid`) are turned to the
north, and on stretched Gaussian grids the speed is multiplied by the map factor (chapter 1). A
point is missing when u or v is missing.

## Arrows and barbs (`FieldVector`)

**Choosing the arrows.** Drawing one arrow per grid point would be unreadable; the geometry
chooses a subset evenly spaced on the sphere (`Geometry::sample`), `vector.density` arrows across
the view, and gives the real distance between them:

- it keeps one row in `lat_stride`, and in each kept row one point in
  `lon_stride = lat_stride × (distance between rows) / (distance between points of the row)`;
- on lat/lon grids the distances come from the steps of the grid; on Lambert grids from Dx and Dy;
  on Gaussian grids from the number of points of each row, `pl`;
- on stretched grids the distances are real distances: the stretching is conformal, so the ratio
  of the real distance to the computational one is the same along and across the rows,
  √(p² − m²)/(p + m sin φ′) (1/c at the pole of stretching, c at its antipode); rows are kept when
  the sum of the real distances since the last kept row reaches the requested distance.

`sample` returns the indices of the chosen points, and only those are drawn: one instance per
arrow. The choice is made again when the view zooms.

**Shapes.** The `VECTOR` shaders build each arrow from its speed and direction, in the plane of
the map (so that arrows are not stretched east-west on LATLON maps). The arrow of speed
`vector.arrow.ref` (the largest speed by default) is as long as the distance between arrows;
heads are `head_size` of the length, at least `head_min` pixels. Barbs follow the WMO rules for
any speed: pennants per `barb.pennant.step`, full barbs per `barb.step`, a half barb for the rest
rounded to half a step, a circle below `barb.circle.level`; the shaft is shorter than the distance
between barbs, so that barbs do not touch. Dashes (`barb.dash`) are cut in the fragment shader from
the position along the shaft. The markers of the origin are drawn by a second instanced call with
the same buffers, like the circles of calm of the arrows. Lines with a width (`arrow.width`,
`barb.width`) are drawn as triangles: the vertex shader computes the two ends of each segment and
widens it on the screen, and the fragment shader rounds its ends, which joins the segments
(`thickline.h`, `thicklinefrag.h`). The values of the colours (`vector.color.path`) are one more
attribute of each arrow; arrows without a value are left out. `VectorStyle` holds what the wind fields and the
observed winds (`GeoWinds`) share.

## Stream lines (`FieldStream`)

Stream lines are evenly spaced (after Jobard and Lefer, 1997) and traced on the CPU when the field
is loaded.

**Coordinates.** The walk works in the conformal coordinates of the grid: Mercator coordinates of
the computational sphere for lat/lon and Gaussian grids (unwrapped across the date line), the
plane of the projection for Lambert, Mercator and polar stereographic grids; rotated lat/lon grids use
Mercator coordinates of the rotated sphere, and Lambert azimuthal grids an oblique stereographic projection,
whose axes are not those of the grid: the wind is turned first. The maps are conformal, so (u, v) is the direction of
the flow in these coordinates without any rotation.

**The walk.** From a point M in a triangle with the wind V interpolated at M, the line M + λV is
intersected with the edges of the triangle to predict the exit point E; the wind at the middle of
the chord (M + E)/2, interpolated linearly in the triangle, gives the direction actually used from
M (a midpoint step, second order). The walk then moves into the neighbour across the exit edge. It
stops at the boundary of the domain, in a triangle this line has already crossed, below
`stream.minspeed`, or past `stream.maxlen` km.

![The walk in the triangles: the direction is evaluated at each edge crossing (first-order
version; the midpoint step evaluates it at the middle of each chord)](../fig/stream-walk.png)

**Even spacing.** The lines must be `dsep` apart (`stream.dsep` km, or by default
`density × √(area of the domain) / 80`, about 280 km for a global grid):

1. every accepted line is sampled on the unit sphere, and the samples are stored in a hash of 3D
   cells of size `dsep`, so that "is there a sample closer than r" looks at 27 cells only;
2. a line grows forwards and backwards from its seed, and stops when it comes closer than
   `0.5 dsep` to another line, or to a part of itself more than `2 dsep` away along the line
   (spirals); lines shorter than `dsep` are dropped;
3. every `dsep/2` along an accepted line, two candidate seeds are taken at `dsep` on both sides;
   a candidate far enough from every line starts a new line (breadth first);
4. a regular grid of seeds covers what the families of lines cannot reach (edges, calm areas).

The computation is sequential and deterministic. Each point stores (lon, lat), the speed, and the
travel time along the line, used by `stream.motion.on` to move waves along the lines.

![Former regular seeding (left) and evenly-spaced lines (right) on the same field](../fig/stream-even.png)

## Particles (`FieldParticle`)

Particles move with the wind on the GPU, with trails, on every grid and projection.

**The wind texture.** The wind is resampled once, on the CPU, into a texture of 3D vectors tangent
to the sphere: a regular lon/lat texture for lat/lon and Lambert grids, and for Gaussian grids a
**cube map on the computational sphere**, which follows the resolution of a stretched grid
everywhere (a geographic texture would be 2.2 times too coarse over France on ARPEGE). Faces have
`ceil (2 / resolution)` texels, so the largest texels match the grid spacing.

**The update.** A compute shader (`PARTICLE_UPDATE.cs`, one thread per particle) moves each
particle, a unit vector p, with a midpoint step:
p_mid = normalize (p + ½ Δt w(p)/a), p ← normalize (p + Δt w(p_mid)/a) (a: Earth radius). A
particle is dropped with probability 1/lifetime plus a term growing with its speed, or when it
leaves the domain or meets a missing value; dropped particles respawn at random, uniformly in area,
in a spherical cap holding the visible part of the domain. Each particle keeps its last
`particle.trail` positions in a ring buffer, drawn as instanced segments that fade towards the
tail. There is no special case at the poles or the date line.

**Screen-relative settings.** The time step makes the fastest particles move `particle.speed`
pixels per frame, and the number of active particles is `particle.number` times the fraction of the
screen covered by the domain: trails and density look the same at every zoom.

**Even density.** Particles gather where the flow converges. Each frame, they are counted in
cells of equal area (a Lambert azimuthal equal-area grid centred on the cap, atomic counters); a
respawning particle takes the emptiest of 8 random candidates, and particles in cells holding more
than twice the mean are dropped a little faster. After 600 frames with long-lived particles, the
fullest cell holds 18 particles instead of 102, and no cell empties.

![Long-lived particles after 600 frames: even density off (left), on (right)](../fig/particles-even.png)

With 30 000 particles and 16-point trails, a frame costs about 3 ms of drawing and 1 ms of update
on an integrated GPU.

## See also

- User manual, [chapter 2](../user/02-fields.md#vectors)
- Studies: `share/doc/vector` (`FIXES.pdf`), `share/doc/stream` (`STREAM.pdf`),
  `share/doc/particles` (`PARTICLES.pdf`)
