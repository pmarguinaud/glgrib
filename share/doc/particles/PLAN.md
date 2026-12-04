---
title: "Wind particles in glgrib"
subtitle: "Choice of algorithm and implementation plan"
date: 2026-12-03
---

# 1. Goal

Animate the wind with particles moving with the flow and leaving fading
trails, as on earth.nullschool.net, Windy or the Mapbox wind demo, for all the
grids and views glgrib supports. This complements the existing streamlines
(`--field[0].type STREAM`, evenly-spaced lines and optional waves moving along
them, PR #17).

# 2. Existing implementations

| Approach | Examples | Notes |
|---|---|---|
| Canvas 2D (CPU) | earth.nullschool.net, leaflet-velocity, hint.fm | ~5,000 particles; ~2 s delay when the data or the view changes |
| A. State in textures, fragment-shader update (ping-pong framebuffers), trails by fading the previous screen | Mapbox webgl-wind (2017), Mapbox GL JS `raster-particle`, sakitam-fdd/wind-layer, Cesium wind demos | WebGL1; 1 million particles at 60 fps; trails live in screen space and are lost when the view moves; regular lat/lon wind (8-bit PNG), `1/cos(lat)` correction, singular at the poles |
| B. Transform feedback (state in vertex buffers, vertex-shader update) | deck.gl particle layer, WeatherLayers GL | WebGL2 |
| C. Compute shader, state in a storage buffer | WebGPU demos, scientific tools | OpenGL 4.3+ / WebGPU |
| D. Streamlines with animated trails | ArcGIS `FlowRenderer`; glgrib `stream.motion` | already in glgrib |
| E. Line integral convolution | ParaView / VTK | dense texture of the flow; another kind of picture |
| Native 3D tools | Met.3D (OpenGL 4, GRIB/NetCDF), VAPOR, ParaView | trajectories, pathlines; same data and OpenGL generation as glgrib |

Points taken from the Mapbox article (V. Agafonkin, *How I built a wind map
with WebGL*, 2017, code `mapbox/webgl-wind`):

- particles randomly reset ("drop rate"), otherwise they collect into a few
  lines and the areas the wind blows away from become empty;
- higher drop rate for fast particles, otherwise fast areas look denser;
- random seed mixing the particle position, its index and a per-frame value;
- manual bilinear interpolation, because hardware interpolation of 8-bit data
  is blocky.

# 3. What glgrib already has

- OpenGL 4.4 core (`version.h`): compute shaders and SSBOs are available
  (glgrib does not use compute shaders yet).
- Shader library: geometries (`geometry/gaussian.h`, `lambert.h`,
  `latlon.h`), the stretched/rotated grid transform (`schmidt.h`), the
  projections (`projection.h`), a hash-based random generator (`random.h`),
  instanced wide lines (`linevertex.h`), palettes (`palette.h`).
- CPU geometry code: conformal coordinates of each geometry, `locateTriangle`,
  `applyUVangle`, `applyNormScale`, the `uvRelativeToGrid` flag (PR #17).
- The interactive window redraws continuously (`glfwPollEvents`); the
  offscreen window renders `render.offscreen.frames` frames (as the
  `streammotion` test does).

# 4. Chosen algorithm

Approach C (compute shader), with the wind lookup of A made exact for each
geometry, and trails as geometry instead of screen persistence.

## 4.1 Wind texture in the coordinates of the geometry

At load time, on the CPU:

1. Convert (u, v) at each grid point into a 3D vector tangent to the unit
   sphere, `w = u e + v n` (`e`, `n`: local east and north unit vectors). The
   existing corrections are applied once here: grid-relative Lambert winds,
   rotated/stretched Gaussian grids (`applyUVangle`), map factor
   (`applyNormScale`). A 3D vector field is smooth across the poles, unlike
   (u, v).
2. Store `w` in a 2D float texture (RGBA16F, A = valid mask), laid out in the
   computational coordinates of the geometry:
   - lat/lon: the grid itself;
   - Lambert: the grid itself (x, y in metres);
   - Gaussian: the reduced grid resampled to a regular lon/lat grid of the
     computational (unstretched, unrotated) sphere, about Nj × 2 Nj. On
     t1798c2.2 this keeps the resolution over France without a 5000 × 2500
     global texture.
3. Points outside a limited-area domain and missing values have A = 0.

On the GPU, `xyz → texture coordinates` is a few lines per geometry: lon/lat,
the Lambert forward formula, or `applySchmidt` then lon/lat. Float textures
make hardware bilinear interpolation good enough. Textures exist in WebGL2,
so the lookup carries over to a browser version (`share/doc/web/WEB.md`).

## 4.2 Particles on the sphere

One SSBO entry per particle: position (unit vector), age, random state.

- Step: midpoint (second order, as the streamlines),
  `p_mid = normalize (p + ½ Δt w(p) / a)`, `p ← normalize (p + Δt w(p_mid) / a)`
  (`a`: Earth radius). No pole singularity, no date-line special case.
- Respawn at a random position when:
  - the age exceeds a random lifetime;
  - a random draw falls below `droprate + speed / speedmax × dropbump`
    (Mapbox);
  - the particle reaches an invalid point (outside the domain, missing value)
    or a zero wind.
- Time: a fixed model-time step per frame (`particle.dt`), not the wall clock,
  so that offscreen frames are reproducible; a fixed random seed.

## 4.3 Trails as geometry

Each particle keeps a ring buffer of its last K positions (K ≈ 16). They are
drawn as instanced segments, read from the SSBO with the instance index (no
vertex attributes), with `linevertex.h`; opacity fades along the tail, colour
from the palette by speed. Trails thus survive rotation, zoom, every
projection and the 3-pass cylindrical maps. On respawn the whole ring is set
to the new position, so that no segment crosses the map.

Cost: 100,000 particles × 16 positions × 8 bytes = 12.8 MB, 1.5 million
segments, probably 5 to 15 ms per frame on an integrated GPU (to be measured
in phase 0). One million particles with trails is too heavy for an integrated
GPU; the default is in the 50,000 to 100,000 range, scaled to the visible area.

Rejected alternative: screen-space trails (approach A). Cheaper (no ring
buffer, millions of particles), but every rotation or zoom erases them, and
glgrib views move all the time. It can be added later as an option for fixed
views (offscreen animations).

## 4.4 View

- Respawn inside the visible area (random screen point projected back onto
  the sphere), so that the density stays constant on zoom and no particle is
  wasted off screen.
- Update once per frame, although the 3-pass cylindrical maps draw the field
  three times.

# 5. Plan

| Phase | Content | Tests |
|---|---|---|
| 0. Prototype, lat/lon | Field type `--field[0].type PARTICLE` (class `FieldParticle`), sharing the U/V loading with `FieldStream`; wind texture; compute-shader update; ring-buffer trails; palette. Options: `particle.number`, `particle.trail` (K), `particle.dt`, `particle.lifetime`, `particle.droprate`, `particle.dropbump`, `particle.width`. Timing: frame time vs number of particles and K. | `particle_latlon` (`advection_850`), 36 offscreen frames and a GIF, as `streammotion` |
| 1. All geometries | Lambert (native texture, forward formula), Gaussian (resampling on the computational sphere, `applySchmidt`), domain mask, missing values; wind corrections of PR #17 | `particle_glob025`, `particle_t1198c22`, `particle_lambert`; solid-body vortex (`share/doc/stream/tools/vortex.pl`): particles must stay on their circles |
| 2. Views | Respawn in the visible area, density follows the zoom, one update per frame with the cylindrical maps, all projections | the tests above in XYZ, LATLON, MERCATOR, POLAR_NORTH |
| 3. Quality, performance | Even density (particles counted per cell each frame with atomic counters, respawn in the emptiest cells: dynamic version of the evenly-spaced seeding); tail and opacity options; overlay on `STREAM`; report with comparisons in `share/doc/particles` | timing table, comparison figures |
| 4. Browser (optional) | Update ported to WebGL2 transform feedback; wind texture and trail drawing unchanged | — |

Phases 0 and 1 hold most of the work; phase 0 validates the GPU cost.

# 6. Decisions to confirm

- A separate field type `PARTICLE` (rather than an option of `STREAM`): the
  state changes every frame and the drawing is different.
- Trails as geometry (4.3) rather than in screen space.
- About 100,000 particles by default.
- A fixed time step per frame.

# 7. Status

## Phase 0 (done, 2026-12-03)

- `--field[0].type PARTICLE`, class `FieldParticle` (`src/glGrib/FieldParticle.cc`).
- Compute shaders: `Program` loads `NAME.cs` when it exists (`LoadComputeShader`);
  `expand.pl` expands `*.cs`.
- Shaders: `PARTICLE_UPDATE.cs` (midpoint step on the sphere, respawn),
  `PARTICLE.vs`/`PARTICLE.fs` (trail segments with `linevertex.h`),
  `include/particle/` (buffer indices, wind lookup).
- Wind texture: simpler than 4.1 for this phase. The 3D wind is resampled on the CPU
  to a regular lon/lat texture (RGBA16F) covering the domain (global grids:
  periodic), with `Geometry::getTriangle` and barycentric weights; this works for
  all geometries at once (lat/lon, Gaussian, Lambert). Resolution:
  `particle.resolution` or the grid resolution, at most 8192 × 4096. Gaussian
  grids: cube map since phase 1.
- Options: `particle.number`, `trail`, `dt`, `speed`, `lifetime`, `droprate`,
  `dropbump`, `width`, `resolution`, `seed`.
- Time step: `particle.dt` in seconds, or by default (`dt` 0) from the view: the
  fastest particles move by `particle.speed` pixels per frame (6), so that the
  trails have the same length on screen at every zoom and on every grid.
- Reproducible: two runs give identical frames.
- Cost (glob025, integrated Intel GPU, 16-point trails): about 5 to 6 ms per
  frame per 100,000 particles.
- Test case `particle_latlon` (20 frames + GIF).

## Phase 2, first part (done, 2026-12-03)

- The density follows the view. Each frame, 16 × 16 screen points are projected
  back onto the sphere (`View::getXYZFromScreenCoords`):
  - the number of active particles is `particle.number` (30,000) times the
    fraction of the screen covered by the domain, so the density on the screen
    does not depend on the zoom or the grid;
  - particles respawn uniformly in a spherical cap containing the visible
    points (with a margin), and are respawned when they leave it.
- Checked on glob025 (globe, and zoomed on France), AROME and the lat/lon test.
- Plane projections checked on glob025: LATLON, MERCATOR, POLAR_NORTH, and
  LATLON centred on the date line (3-pass cylindrical maps: no seam; the
  particles are moved once per frame, at pass 0).

## Phase 1 (done, 2026-12-04)

- Gaussian grids (stretched or not, rotated or not): the wind is a cube map
  (`samplerCube`, RGBA16F, seamless filtering) indexed by the direction on the
  computational sphere, where the grid is uniform. Other geometries keep the
  lon/lat texture (limited areas would need huge cube faces).
- Why a cube map: the computational north pole is the stretching pole (over
  France); a lon/lat texture in computational coordinates would put its pole
  and its seam there.
- Face size: `nf = ceil (2 / res)`, `res` = `pi / Nj` (or `particle.resolution`,
  then read on the computational sphere): the texels at the centre of a face,
  the largest ones, match the grid spacing. t1198c2.2: 764 × 764 × 6 = 3.5 M
  texels (28 MB), against 2398 × 1199 = 2.9 M for the lon/lat texture, which
  was 2.2 times too coarse over France. Same load time (3 s for the whole run).
- Transforms (`FieldParticle::fromComputational`, `toComputational`, and
  `windAt` in `shaders/include/particle/wind.h`): rotation `rot` (transpose for
  the inverse), latitude `sin (lat) = (omc2 + opc2 s) / (opc2 + omc2 s)`, and
  horizontal scale `cos (lat) / cos (coordy) = sqrt (opc2^2 - omc2^2) / (opc2 +
  omc2 s)` (exact near the poles, unlike `sqrt (1 - s^2)`).
  `GeometryGaussian::getStretching` gives `rot`, `omc2`, `opc2`.
- Checked on the CPU (temporary code): round trip over all texels 1.3e-6, over
  grid points 5e-7; the texel lookup inverts the texel directions exactly.
- Results: `particle_latlon` unchanged (pixel-identical); `particle_t1198c22`
  same flow; no seam on the cube edges (antipode view). Visual gain over France
  small on the surface wind (smooth at that scale).

## Phase 2, second part (done, 2026-12-04)

- The interactive window (rotation, zoom) works (tested by hand).

## Phase 3 (done, 2026-12-04)

- Even density (`particle.even.on`, default on; `even.cell`, `even.crowd`):
  particles counted per cell each frame (atomic counters, Lambert azimuthal
  equal-area cells centred on the respawn cap, two buffers swapped each frame),
  respawn in the emptiest of 8 candidates, extra drop in crowded cells.
- Tail options: `particle.fade`, `particle.opacity`.
- Overlay on `STREAM`: test case `particle_stream`.
- Test cases `particle_glob025`, `particle_lambert` (AROME 2.5 km),
  `particle_stream`; references of `particle_latlon` and `particle_t1198c22`
  updated (even density changes the frames).
- Report with comparisons and timings: `PARTICLES.md` / `PARTICLES.pdf`,
  figures by `tools/figures.sh`.

## Still to do

- Phase 4 (optional): WebGL2 port (see `PARTICLES.md`, section 8).


## Gaussian grids (note, 2026-12-03)

- Checked on t1198c2.2 (reduced, rotated, stretched 2.2): works, on the globe and
  zoomed on France; the flow matches the `stream_t1198c22` streamlines. Test case
  `particle_t1198c22`.
- How: grid-relative winds rotated with `applyUVangle`, map factor applied
  (speed scaled like `data_n`), 3D vectors resampled into the lon/lat texture
  with `getTriangle` and barycentric weights; the GPU code does not depend on
  the grid.
- Phase 1 (done, see section 7): texture on the computational sphere. The CPU fills each texel
  through the forward transform (rotation, stretching); the GPU maps a position
  back with the transposed rotation and the inverse latitude map
  `s = (opc2 w - omc2) / (opc2 - omc2 w)` (`s`, `w`: sines of the computational
  and geographic latitudes). Check the inverse on the CPU first
  (`xyz2conformal` and `conformal2xyz` are not symmetric).
- `GeometryGaussian::resolution ()` returns `pi / Nj`, the unstretched spacing:
  the lon/lat texture is 2.2 times too coarse over France and 2.2 times too fine
  at the antipode (barely visible on the surface wind).
- The computational north pole is the stretching pole (over France): a lon/lat
  texture in computational coordinates would put its pole there. Use a cube map
  indexed by the computational direction instead (uniform, no pole, no seam).
