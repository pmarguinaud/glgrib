---
title: "glgrib wind particles"
subtitle: "Implementation, even density, Gaussian grids and performance of FieldParticle"
date: 2026-12-04
---

# 1. Summary

`--field[0].type PARTICLE` animates a wind field (two GRIB files U and V) with
particles that move with the wind and leave fading trails, in the manner of
the Mapbox / earth.nullschool displays, on every glgrib geometry and
projection. The design is in `PLAN.md`; this report describes what was built
(phases 0 to 3), the results and the cost.

- **Algorithm.** Particles live on the unit sphere, in GPU buffers. A compute
  shader moves them once per frame with a midpoint step (second order, as
  the streamlines of PR #17), and respawns them at random. Each particle keeps
  its last positions in a ring buffer; the trails are drawn as instanced
  segments. No pole or date-line special case; trails survive rotation and
  zoom.
- **Wind texture.** The wind is resampled once, on the CPU, into a texture of
  3D vectors tangent to the sphere: a regular lon/lat texture for lat/lon and
  Lambert grids, a **cube map on the computational sphere** for Gaussian
  grids (stretched or not). On t1198c2.2 the cube map follows the grid
  resolution everywhere; the lon/lat texture was 2.2 times too coarse over
  France (section 3).
- **Even density.** Particles are counted each frame in cells of equal area;
  they respawn in the emptiest of 8 candidate cells and are dropped faster
  from crowded cells. Without it, long-lived particles collect in convergence
  zones (102 particles in one cell after 600 frames, 13 % of the cells
  empty); with it the maximum stays at 18 and no cell empties (section 4).
- **Cost.** On an integrated Intel GPU, 30,000 particles with 16-point
  trails (the default) cost about 3 ms of drawing and 1 ms of update per
  frame; the drawing grows with particles × trail length. Even density costs
  nothing measurable (section 6).
- **Tests.** Five test cases (`particle_latlon`, `particle_glob025`,
  `particle_t1198c22`, `particle_lambert`, `particle_stream`), 20 frames and
  a GIF each.

# 2. Algorithm

## 2.1 State and update

Two shader storage buffers hold, for `particle.number` particles, the position
(unit vector) and age, and a ring of `particle.trail` positions with the speed
(0: hidden). Each frame, `PARTICLE_UPDATE.cs` (one thread per particle):

1. moves the particle: `p_mid = normalize (p + ½ Δt w(p) / a)`,
   `p ← normalize (p + Δt w(p_mid) / a)` (`a`: Earth radius);
2. drops it with probability `1 / lifetime + droprate + dropbump × speed /
   speedmax` (Mapbox), or when it leaves the domain, meets a missing value or
   a zero wind, or leaves the respawn cap;
3. respawns dropped particles at random, uniformly in area, in a spherical
   cap that contains the visible part of the domain; the whole ring is set to
   the new position, so that no segment crosses the map.

The time step comes from the view by default: the fastest particles move by
`particle.speed` pixels per frame, so trails have the same length on screen
at every zoom. The number of active particles is `particle.number` times the
fraction of the screen covered by the domain: the density on screen does not
depend on the zoom. Frames are reproducible (fixed seed, model time step).

## 2.2 Drawing

`PARTICLE.vs` draws one instance per trail segment, reading both ends from the
ring buffer, through `linevertex.h` (so all projections work, including the
3-pass cylindrical maps; the update runs once per frame, at pass 0). Colour
comes from the palette by speed; opacity along the trail is
`particle.opacity × (1 − s)^particle.fade`, `s` from 0 at the head to 1 at the
tail (figure 1).

![Trail fading: `particle.fade` 0, 1 and 3 (24-point trails, 6,000 particles).](fig/fade.png)

# 3. Gaussian grids: cube map on the computational sphere

A stretched rotated Gaussian grid is uniform on its *computational* sphere;
the geographic point is obtained by stretching the latitude
(`sin lat = (omc2 + opc2 s) / (opc2 + omc2 s)`, `s` the sine of the
computational latitude) and rotating (`rot`). The finest resolution is at the
stretching pole, which is the north pole of the computational sphere (over
France for ARPEGE).

The first version resampled the wind into a geographic lon/lat texture with
the spacing `pi / Nj` of `GeometryGaussian::resolution ()`, which is the
*unstretched* spacing: on t1198c2.2 the texture was 2.2 times too coarse over
France and 2.2 times too fine at the antipode. A lon/lat texture in
computational coordinates would fix the resolution but put its pole and its
seam exactly over France.

The wind is now a **cube map** (`samplerCube`, RGBA16F, seamless filtering)
indexed by the computational direction. The shader maps a position back with
the transposed rotation, the inverse latitude map, and the horizontal scale
`cos (coordy) / cos (lat) = sqrt (opc2² − omc2²) / (opc2 − omc2 sin lat)`,
which is exact near the poles (the naive `sqrt (1 − s²)` lost 1.2e-4 rad, 5 %
of a texel). Faces have `ceil (2 / res)` texels, so that the largest texels
(at the centre of a face) match the grid spacing: 764 × 764 × 6 = 3.5 M
texels (28 MB) on t1198c2.2, against 2.9 M for the lon/lat texture; same load
time. Checks: round trip over all texels 1.3e-6 rad, over grid points 5e-7;
`particle_latlon` unchanged; no seam on the cube edges.

# 4. Even density

## 4.1 Method

With random respawn, particles follow the flow and gather where it
converges (fronts, jets) and leave the divergent areas (anticyclones): the
longer they live, the stronger the effect. The evenly-spaced seeding of the
streamlines is a static answer; particles need a dynamic one:

- each frame, the update counts the particles in G × G cells of a Lambert
  azimuthal **equal-area** projection centred on the respawn cap (atomic
  counters, two buffers swapped every frame; element 0 counts the occupied
  cells, so the mean per occupied cell is known on the GPU without any read
  back); G is chosen for about `even.cell` (8) particles per cell;
- a respawning particle draws 8 candidate positions and takes the one whose
  cell held the fewest particles in the previous frame (stopping at an empty
  cell);
- a particle in a cell holding more than `even.crowd` (2) times the mean is
  dropped with an extra probability `0.05 × (n / (crowd × mean) − 1)`.

The cells follow the view (the cap); after a rotation the counts of the
previous frame are slightly misplaced for one frame, which is harmless.

## 4.2 Results

glob025 (P020 wind), globe centred on France, 30,000 particles (22,031
active), 3,848 cells in the cap; particles per occupied cell read back from
the GPU.

| | frame | occupied cells | max | 10 % / 50 % / 90 % |
|---|---|---|---|---|
| Lifetime 2000, no random drop, even **off** | 100 | 3,672 | 26 | 2 / 5 / 11 |
| | 300 | 3,410 | 53 | 1 / 5 / 12 |
| | 600 | 3,346 | 102 | 1 / 5 / 13 |
| Lifetime 2000, no random drop, even **on** | 100 | 3,836 | 18 | 2 / 5 / 10 |
| | 600 | 3,857 | 18 | 2 / 5 / 10 |
| Lifetime 200, no random drop, even **off** | 600 | 3,750 | 43 | 2 / 5 / 11 |
| Lifetime 200, no random drop, even **on** | 600 | 3,912 | 15 | 3 / 5 / 8 |

Without even density the distribution keeps widening (the fronts fill up,
500 cells empty out); with it, it is stationary and narrower than random. At
the default settings (lifetime 200, random drop) the effect is smaller but
visible: 10–90 % range 3–8 instead of 2–10.

![Lifetime 2000, frame 600: even density off (left) and on (right). Off: particles collect along the Atlantic front and the jet, the centre of the Azores high and Russia empty out.](fig/even-glob025.png)

To measure the effect on images, the ink per screen block is misleading: the
trail length grows with the wind speed, so ink measures the speed more than
the number of particles. The counts above come from the cell buffers.

# 5. Test cases

| Test | Grid | View | What it checks |
|---|---|---|---|
| `particle_latlon` | lat/lon (advection_850) | globe, zoom | basic case, land mask |
| `particle_glob025` | lat/lon 0.25°, global | globe | even density, global domain |
| `particle_t1198c22` | Gaussian t1198c2.2 | Europe | cube map, rotated stretched grid |
| `particle_lambert` | Lambert, AROME 2.5 km | France | limited area, lon/lat texture |
| `particle_stream` | lat/lon | Europe | overlay on `STREAM`, `fade` 2, 24-point trails |

![`particle_glob025`, frame 20.](fig/test-particle_glob025.png){width=60%}

![`particle_t1198c22`, frame 20.](fig/test-particle_t1198c22.png){width=60%}

![`particle_lambert`, frame 20.](fig/test-particle_lambert.png){width=60%}

![`particle_stream`: particles over thin grey streamlines.](fig/test-particle_stream.png){width=60%}

The interactive window (rotation, zoom) was tested by hand.

# 6. Performance

Intel Meteor Lake-P integrated GPU, 1200 × 900, glob025 on the globe (domain
fills the screen, all particles active), mean over frames 10 to 200. Drawing:
GPU timer query; update: CPU clock around the dispatch with `glFinish` on both
sides (includes the synchronisation, an upper bound).

| Particles | trail | even | update (ms) | draw (ms) |
|---|---|---|---|---|
| 30,000 | 16 | off | 0.9 | 3.0 |
| 30,000 | 16 | on | 1.1 | 3.1 |
| 100,000 | 16 | off | 1.4 | 9.0 |
| 100,000 | 16 | on | 1.2 | 9.8 |
| 300,000 | 16 | off | 1.6 | 22.2 |
| 300,000 | 16 | on | 1.8 | 22.9 |
| 30,000 | 8 | on | 0.8 | 1.6 |
| 30,000 | 32 | on | 0.8 | 5.2 |
| 30,000 | 16, `width` 1 | on | 0.9 | 5.8 |

- The drawing dominates and grows with the number of segments (particles ×
  (trail − 1)): about 0.1 ms per 15,000 segments. Wide trails (triangles
  instead of lines) cost twice as much.
- The update is almost free (texture look-ups, two per particle, plus up to 8
  candidates on respawn); even density adds nothing measurable.
- Loading: resampling the wind into the texture is part of the 2–3 s start-up
  of the Gaussian and global cases (OpenMP), the same for the cube map and the
  lon/lat texture.

# 7. Options

| Option (`--field[0].particle.`) | Default | Meaning |
|---|---|---|
| `number` | 30000 | particles when the domain fills the screen |
| `trail` | 16 | positions kept per particle |
| `dt` | 0 | time step in seconds (0: from the view) |
| `speed` | 6 | pixels per frame of the fastest particles (`dt` 0) |
| `lifetime` | 200 | mean lifetime in frames |
| `droprate`, `dropbump` | 0.003, 0.01 | random respawn, more for fast particles |
| `width` | 0 | trail width (0: 1 pixel) |
| `fade` | 1 | opacity along the trail `(1 − s)^fade` |
| `opacity` | 1 | opacity of the trails |
| `even.on` | on | even density |
| `even.cell` | 8 | particles per cell |
| `even.crowd` | 2 | crowding threshold (times the mean) |
| `resolution` | 0 | wind texture spacing in degrees (0: from the grid) |
| `seed` | 0 | random seed |

# 8. Remaining work

- Phase 4 (optional): port the update to WebGL2 (transform feedback instead
  of a compute shader; atomic counters are not available there, so even
  density would need another scheme, e.g. a counting pass with additive
  blending into a texture). The wind textures (including the cube map) and
  the trail drawing carry over.
- Lambert grids still use a lon/lat texture over the domain; a texture in the
  projection plane would follow the grid more closely on large domains.
- Screen-space trails (rejected in `PLAN.md` because they vanish on every
  rotation) would allow millions of particles for fixed offscreen views.

Figures: `share/doc/particles/tools/figures.sh`.
