# glgrib coordinate systems on plane projections

Report, 2026-12-01. It covers the four plane projections (`LATLON`, `MERCATOR`, `POLAR_NORTH`, `POLAR_SOUTH`).
`XYZ` (the 3D globe) is mentioned only for comparison.

All figures in `fig/` were rendered with the current `single-build` branch (`bin/glgrib-egl`, offscreen,
800x500, coastlines and grid). Statements tagged *(rendered)* were checked on an image. Statements tagged
*(code)* come from reading the source but were not rendered.

## 1. How it works today

### 1.1 The chain of coordinates

A point goes through six coordinate systems before it reaches the screen:

| # | System | Where | Notes |
|---|--------|-------|-------|
| 1 | (lon, lat) in radians | vertex buffers | data, coastlines, grid |
| 2 | unit sphere (x, y, z) | `posFromLonLat`, `projection.h` | x towards (0°E, 0°N), z towards the North Pole |
| 3 | stretched sphere | `applySchmidt`, `schmidt.h` | only when `--view.zoom.on` |
| 4 | rotated sphere | `COORDM * p` | only when `--view.trans.on`, plane projections only |
| 5 | "projected" 3D position (0, X, Y) | `compProjedPos` | the map lies in the plane x = 0 of the 3D world |
| 6 | clip space / pixels | `MVP` (`View::calcMVP`) | a 3D camera looks at that plane |

The map is not drawn in 2D. It is placed in the **plane x = 0 of a 3D scene** and photographed by the same
camera used for the globe. That camera has a position, a distance, a field of view and a perspective or
orthographic projection.

### 1.2 Map coordinates (step 5)

The formulas are in `src/glGrib/shaders/include/projection.h` (GPU) and are duplicated in
`src/glGrib/Projection.cc` (CPU, used for picking and for the camera):

| Projection | X (horizontal) | Y (vertical) | 1 map unit = |
|---|---|---|---|
| `LATLON` | `(mod(λ − λseam, 2π) − π) / π` | `φ / π` | 180° |
| `MERCATOR` | same | `ln tan(π/4 + φ/2) / π` | 180° at the equator |
| `POLAR_NORTH` | `x / (1 + z)` | `y / (1 + z)` | stereographic, equator on the circle r = 1 |
| `POLAR_SOUTH` | `x / (1 − z)` | `y / (1 − z)` | same, seen from the other side (camera at −x) |

The seam longitude is `λseam = view.lon + 180°`, stored in the uniform `lon0`. The header comment
calls `lon0` the "longitude of right handside". `GeometryLatLon` also has a member named `lon0`, which
means the first grid longitude.

As a result, the four projections use different units:

- `LATLON` and `MERCATOR` divide by π, so the whole world is 2 units wide.
- The polar projections are unscaled stereographic maps: near the pole, 1 radian is 0.5 unit.
- The globe has radius 1, so 1 radian is 1 unit at the point under the camera.

### 1.3 The camera (step 6)

`View::calcMVP` builds the camera in the same way for every projection. The parameters are:

- `--view.distance`, default 6;
- `--view.fov`, default 20°;
- `--view.transformation`, default `PERSPECTIVE`;
- `--view.lon` / `--view.lat`;
- `--view.roll` / `--view.pitch` / `--view.yaw`;
- `--view.center.on`.

For plane projections, `Projection*::getView` replaces the view matrix as follows:

- **Position:** the point (lon, lat) is projected to the map, giving (X, Y). The camera sits at
  `(+distance, X, Y)` and looks at `(0, X, Y)`. For `POLAR_SOUTH` it sits at `(−distance, X, Y)`.
- **Up vector, `LATLON` and `MERCATOR`:** `(0, sin roll, cos roll)`, so north is up, rotated by the roll.
- **Up vector, polar projections:** `−(X, Y)` rotated by the roll, so the pole is always up.

Consequences, all checked on images (`fig/camera-params.png`):

![The four plane projections with default view options](fig/defaults.png){width=100%}

1. **The zoom depends on three parameters, `fov`, `distance` and `transformation`** *(rendered)*. In
   perspective mode the visible half-height is `distance · tan(fov/2)` map units (1.058 with the
   defaults). In orthographic mode it is `1.05 · fov/20`, and `distance` has no effect.
   - `--view.distance 12` halves the map size.
   - The default orthographic view is almost the same as the default perspective view, by coincidence.
2. **`pitch` and `yaw` are ignored** *(rendered)*. The image with `--view.pitch 30 --view.yaw 20` is
   pixel-identical to the default. `getView` receives `center` and `up`, which carry pitch and yaw, but
   does not use them. `roll` is used.
3. **`view.lon` has a different meaning per projection** *(rendered)*:
   - **`LATLON` / `MERCATOR`:** it moves the seam. X of the centre is always 0, so the map is always
     centred horizontally, and only `view.lat` moves the camera.
   - **Polar projections:** it moves the camera on the plane and turns the map around the pole. Pressing
     the right arrow (`lon += 5°`) rotates the map instead of panning it (`fig/polar-orientation.png`).
4. **At the pole the polar view is degenerate** *(rendered)*. At `lat = 90` the up vector `−(X, Y)`
   comes from rounding errors (cos 90° ≠ 0 in float), so the orientation is arbitrary.
   - Compare `lat 89.9` (Greenwich down, as expected) with `lat 90`: the map turns by more than 90°.
   - `fig/defaults.png` shows that `POLAR_NORTH` with default options looks at the equator, which puts
     the pole at the top edge of the window.

![POLAR_NORTH: panning in longitude rotates the map; lat 89.9 vs lat 90](fig/polar-orientation.png){width=100%}

![LATLON: effect of the camera parameters](fig/camera-params.png){width=100%}

### 1.4 The same view parameters give different scales

With `--view.lat 46.7 --view.lon 2 --view.fov 5` (`fig/same-view.png`) *(rendered)*, the scale at the
centre of the image varies with the projection:

| Projection | approx. pixels per degree at the centre |
|---|---|
| `XYZ` | 4.9 |
| `POLAR_NORTH` | 2.1 |
| `LATLON`, `MERCATOR` (equator) | 1.3 |

Ctrl-P (next projection) therefore jumps in scale each time.

![Same view options (lat 46.7, lon 2, fov 5) in four projections](fig/same-view.png){width=100%}

The same mismatch breaks automatic framing. `GeometryLambert::getView` and `GeometryLatLon::getView` set
`fov = angle / distance`, which is correct only for the globe. A limited-area domain (AROME 2.5 km,
`fig/domain-fit.png`, `--scene.center.on`) fills the window height in `XYZ`, but in the other
projections it is smaller:

| Projection | domain height |
|---|---|
| `XYZ` | 435 px (fills the window) |
| `POLAR_NORTH` | 215 px |
| `MERCATOR` | 177 px |
| `LATLON` | 119 px |

![AROME 2.5 km domain framed by --scene.center.on](fig/domain-fit.png){width=100%}

### 1.5 Layers are separated by moving them towards the camera

On the globe, layers are ordered by their radius: `--field[i].scale`, 1.001, 1.03…. On plane
projections, `scalePosition` turns that radius into a shift along x, towards the camera:
`x += scale − 1`, or `−=` for `POLAR_SOUTH`. Lines (coast, grid, contour) are shifted by a fixed `±0.005`
in `linevertex.h`, `GRID.vs` and `FRAME.vs`.

In perspective mode (the default), a layer closer to the camera looks bigger. A field with
`scale 1.1` is magnified by 6 / 5.9 = 1.7 %, which is about 7 px at the edge of an 800-px window.
`fig/perspective-layers.png` shows the field rendered at scale 1.0 and 1.1 *(rendered)*:

| Transformation | pixels that differ |
|---|---|
| `PERSPECTIVE` | 7235, mostly away from the centre |
| `ORTHOGRAPHIC` | 0 |

![Perspective mode: field scale 1.0 vs 1.1 and their difference](fig/perspective-layers.png){width=100%}

So in the default mode, layers drawn with different `scale` values do not line up exactly. With the
usual 1.001 to 1.03, the error is below a pixel to a few pixels.

### 1.6 The date line (seam) in `LATLON` / `MERCATOR`

Triangles and lines that cross the seam would stretch across the whole map. Several unrelated patches
deal with this:

- **Line shaders** (`linevertex.h`, `GRID.vs`, `FRAME.vs`) and **`LAND.vs`:** a vertex with
  `|X| > posmax = 0.97` (within 5.4° of the seam) is pushed behind the map (`x = −0.1`).
- **`LAND.fs`:** discards fragments within a hard-coded 10° of `lon0`.
- **`LATLON` lines:** hidden above |lat| = 88.2° (`|Y| > 0.49`).
- **`--view.clip` (on by default):** a `glScissor` rectangle covering lon0 ± `dlon` (10°) and
  ±(90 − `dlat`) (85°) hides the edges where the above hacks show.

Side effects *(rendered unless noted)*:

- **Clipping off** (`fig/seam.png`): the fields reach ±180°, but coastlines and the grid stop at ±174.6°.
- **Roll** (`fig/camera-params.png`): the scissor rectangle stays aligned with the screen, so a rolled
  map is cut into a parallelogram.
- **`view.clip.xmin` etc.** are fractions of the window and are combined with the map rectangle, which
  mixes screen and map coordinates in one option block *(code)*.

![LATLON with and without --view.clip](fig/seam.png){width=100%}

### 1.7 The rotation matrix (`--view.trans`)

`COORDM` rotates the sphere before a plane projection. It has no effect in `XYZ` *(code)*. Several pieces
of code ignore it or apply it only partly *(code, not rendered)*:

- **Seam and camera use different frames:** `lon0 = view.lon + 180` is applied to *rotated* longitudes,
  while the camera centre `(view.lon, view.lat)` is a *geographic* point that is rotated afterwards.
  - For a general rotation, the seam is then not opposite the centre of the window.
  - Example: with the `mercator_origin` test matrix and `lon = 90, lat = −45`, the centre is 145° away
    from the seam instead of 180°.
- **`LAND.fs` seam:** uses unrotated longitudes.
- **`scalingFactor`:** sets the line width per projection and uses unrotated `z`.
- **Clip rectangle:** projected with the identity matrix.

### 1.8 From screen to lon/lat (picking)

`View::getXYZFromScreenCoords` unprojects two depths (`0.985601` and `0.9`, magic numbers) to get a ray,
intersects it with the plane x = 0, and inverts the map formulas.

This depends on the 3D camera. With perspective, a layer drawn at x = 0.03 is picked with a small error.

Other users of picking:

- **`Ticks`:** samples the window border through picking.
- **`Mapscale`:** uses `pixelToDistAtNadir`, which measures along the vertical axis of the screen. On
  `LATLON` / `MERCATOR` that matches the horizontal scale only at the equator.

### 1.9 Interaction

| Action | Effect |
|---|---|
| Arrow keys | `lat ± 5°`, `lon ± 5°` whatever the zoom. Near the pole in a polar projection, the map turns. |
| Mouse wheel | `fov ± 1°` (± 0.1° below 1°): 5 % per step at fov 20, 33 % per step at fov 3 |
| Left click | sets `(view.lon, view.lat)` to the point under the cursor, then moves the cursor there |
| Ctrl-P | cycles XYZ → POLAR_NORTH → POLAR_SOUTH → MERCATOR → LATLON, keeping lon/lat/fov (hence the scale jumps above) |

### 1.10 Smaller defects found on the way *(code)*

- The projection formulas exist twice, in GLSL and in C++, and nothing checks that they agree.
- `ProjectionSet::next` uses `% 5`, and the `ProjectionSet` copy operator rebuilds pointers by hand.
- `View::toggleTransformType` can never select `ORTHOGRAPHIC`: from `PERSPECTIVE` it sets
  `ORTHOGRAPHIC` and then immediately sets it back. Shift-P only works in the other direction.
- In `compProjedPos`, `XYZ` with `isflat` applies `applySchmidt` twice. The result is overwritten by
  `scalePosition`, so it has no visible effect today.
- `OptionsView::center.on` (shift the map when the window is wider than high) is not related to
  `OptionsScene::center.on` (frame the first field), although both are called "center".

## 2. What is inconsistent, in short

1. A flat map is rendered as a 3D object, so 3D camera parameters (`distance`, `pitch`, `yaw`,
   perspective) leak into a 2D view. Some of them are silently ignored and others distort the image.
2. There is no common unit: the world is 2 units wide in `LATLON`, the equator has radius 1 in polar
   stereographic, and the globe has radius 1. The same `fov` means a different scale in each projection.
3. `view.lon` means "seam − 180°" in cylindrical projections and "camera position + map orientation" in
   polar ones. Map orientation is not a parameter of its own.
4. Layer order is encoded as geometry (a shift towards the camera), which is visible in perspective.
5. The seam is handled by four unrelated tolerances: 0.97, 10°, 0.49 and `clip.dlon`. Clipping mixes
   screen and map coordinates.
6. The optional rotation `COORDM` is not applied everywhere.

## 3. Proposal: an explicit 2D map frame

### 3.1 Principle

For plane projections, drop the 3D camera and use two well-defined steps:

```
(lon, lat) --[Schmidt, rotation]--> (lon', lat') --[map projection P]--> (x, y) map units
(x, y) --[2D view: centre, scale, rotation]--> pixels
```

- **Map units = Earth radii** (radians on the sphere). Each projection uses its textbook formula with
  scale 1 at its reference point:
  - `LATLON`: `x = λ' − λc`, `y = φ'`.
  - `MERCATOR`: `x = λ' − λc`, `y = ln tan(π/4 + φ'/2)`.
  - Polar stereographic: `r = 2 tan(c/2)`, with c the colatitude. The scale is 1 at the pole, instead of
    0.5 today.

  Every projection then agrees with the globe at its reference point, and a scale has one meaning.
- **The view is a 2D affine transform:** a centre `(xc, yc) = P(view.lon, view.lat)`, a rotation
  `view.roll`, and a scale. The projection matrix is a plain `glm::ortho` in pixels or NDC, with no
  perspective and no depth geometry.
- **One zoom parameter shared with the globe:** define the zoom as the angular half-height of the window
  at its centre, for example `view.extent` in degrees of great circle.
  - Globe: derive `fov` from `extent` and `distance`, which keeps the current behaviour.
  - Plane projections: `half-height = k(φc) · extent`, where k is the local scale factor of P at the
    centre.
  - Ctrl-P then keeps the scale at the centre, and `Geometry::getView` sets `extent` directly from the
    domain, correct in every projection.
  - `fov` can stay as an alias, converted on read.

### 3.2 Centre, seam and orientation

- **`LATLON` / `MERCATOR`:** the central meridian is `λc = view.lon`, so the seam is always opposite the
  centre. `view.lat` moves the centre vertically.
  - Horizontal panning (arrow keys, mouse drag) changes `λc`, so the map wraps around.
  - Limits: clamp `y` so that the visible window stays inside ±90° (`LATLON`) or ±85° (`MERCATOR`),
    instead of showing black.
- **Polar:** add an explicit `view.polar.lon0` (the meridian that points down in `POLAR_NORTH`, up in
  `POLAR_SOUTH`). Its default is the value of `view.lon` at start-up.
  - `(view.lon, view.lat)` then only moves the centre, and panning no longer rotates the map.
  - The pole is a normal point, so there is no degenerate up vector at 90°.
- **Rotated frame (`trans`):** state that `view.lon` / `view.lat` are geographic. Convert them to the
  rotated frame *once* (`λc = lon'(centre)`), and use the rotated coordinates everywhere: seam,
  `LAND.fs`, `scalingFactor`, clipping.

### 3.3 Layers

On plane projections, order layers by **drawing order and depth value only**, for example
`gl_Position.z` set from the layer rank, or depth test off with layers drawn in order. Do not move them in
space. `field.scale` keeps its meaning on the globe and becomes a pure ordering key on maps. The fixed
`± 0.005` line offsets disappear.

### 3.4 Seam and clipping

- **Map boundary:** compute it in map coordinates, from the rectangle `x ∈ [−π, π]` and
  `y ∈ [y(−φmax), y(φmax)]` for cylindrical projections.
  - Clip with `gl_ClipDistance` (4 planes in map space), so it rotates with `roll`.
  - This replaces `glScissor`, `clip.dlon` and `clip.dlat`, and also the `posmax`, 10° and 0.49 limits.
  - Screen-space margins (`clip.xmin` …) become a separate viewport option.
- **Primitives crossing the seam:** a geometry shader, or a CPU pre-pass for static layers, duplicates
  each primitive whose X span exceeds π. One copy is shifted by +2π and the other by −2π, and the clip
  planes cut both. Lines and fields then end exactly at the map edge, with no 5° gap.

### 3.5 One implementation of the formulas

Keep a single description of each projection: forward, inverse and local scale factor `k`. Use it in C++
for the camera, picking, ticks and mapscale, and generate or share the GLSL from the same source. At a
minimum, add a unit test that compares the CPU and GPU (transform feedback) results on a grid of points.

### 3.6 Picking and interaction

- **Picking:** screen → map is the inverse of a 2D affine transform, followed by `P⁻¹` and the inverse
  rotation and Schmidt. No ray and no magic depth values.
- **Mouse wheel:** multiplies `extent` by 1.1 or 1/1.1, a constant ratio per step.
- **Arrow keys:** pan by a fraction of the window, for example 10 % of `extent`, rather than a fixed 5°.
- **Drag:** pans in map coordinates.
- **Mapscale:** uses `k(φc)` at the centre, in both directions.

### 3.7 Options, before and after

| Today | Proposed for plane projections |
|---|---|
| `view.fov`, `view.distance`, `view.transformation` | `view.extent` (degrees); `fov` accepted as an alias |
| `view.pitch`, `view.yaw` | warning: ignored on maps |
| `view.lon` (seam in cylindrical, orientation in polar) | centre longitude in every projection; `view.polar.lon0` for orientation |
| `view.clip.on/dlon/dlat` | map boundary always exact; `view.clip.on` only enables the frame |
| `view.clip.xmin…ymax` | `view.viewport.*` (screen fractions) |
| `lon0` (uniform, "right hand side") | `lonc` (central meridian) |

## 4. Migration plan

Each step can be a separate PR, with reference images regenerated where noted.

1. **Fix the bugs that do not change the design:**
   - polar up vector at the pole;
   - `toggleTransformType`;
   - `COORDM` in `LAND.fs` and `scalingFactor`;
   - CPU/GPU formula test.

   Images change only for tests at the pole or with `trans`.
2. **Orthographic 2D camera for plane projections**, layers ordered by depth instead of shifts. Images
   change slightly: up to a few pixels at the edges, wherever layers had different `scale`.
3. **Common units and `view.extent`:**
   - `Geometry::getView` per projection;
   - multiplicative wheel zoom.

   All plane-projection test cases need new `fov`/`extent` values, or a conversion that keeps today's
   framing for old command lines.
4. **Exact seam and clip planes**, with `posmax`, `LAND.fs dlon` and `clip.dlon` removed.
5. **Polar orientation option**, and panning in map units.

Step 3 is the only one that changes the meaning of existing command lines. It can be made
backward-compatible by converting `fov`, `distance` and `transformation` into `extent`, so that the old
framing is kept.

## 5. Implementation (branch `map2d`)

This section describes what was implemented from the proposal, and where the implementation differs from it.

### 5.1 Map frame

- **Formulas:** map coordinates are in Earth radii, as in 3.1. Each formula is implemented twice, once in
  `src/glGrib/Projection.cc` (C++) and once in `shaders/include/projection.h` (GLSL):
  - `LATLON`: `X = λ − λc`, `Y = φ`.
  - `MERCATOR`: `X = λ − λc`, `Y = ln tan(π/4 + φ/2)`.
  - Polar: `r = 2 tan(c/2)`, scale 1 at the pole. The central meridian points downwards from the pole in
    both hemispheres, which is the same orientation as before at start-up.
- **Rotation and stretching:** `View::toFrame` / `View::fromFrame` apply the Schmidt stretching and the
  `view.trans` rotation on the CPU. The camera, picking, ticks and mapscale therefore use the same frame as
  the shaders.
- **Camera:** plane projections use a 2D affine view: centre `P(view.lon, view.lat)`, rotation
  `view.roll`, half-height `k(φc) · H0`. The map stays in the plane x = 0, and x is used for depth only, so
  layers are ordered by `scale` without changing their size.
- **Zoom:** no new option. `H0` is the half-height that the globe would show at the same settings:
  - `(distance − 1) · tan(fov/2)` in perspective;
  - `1.05 · fov/20` in orthographic.

  `fov` therefore keeps its meaning across projections. Ctrl-P keeps the scale at the centre, and
  `Geometry::getView` frames a domain the same way in every projection.
- **Orientation:**
  - `LATLON` / `MERCATOR`: the central meridian follows `view.lon`.
  - Polar: it is taken from the centre of the view at start-up, after `--scene.center.on`, and when the
    projection changes. Panning does not rotate the map.
  - `--view.meridian.on --view.meridian.lon L` fixes the central meridian, for every plane projection.

### 5.2 Date line and clipping

Cylindrical projections draw every map object in three passes (`Scene::render`, `View::setPass`).
Each vertex shader writes four `gl_ClipDistance` values (`compMapPos`):

1. **Distance to the cut:** primitives within 81° of the cut of the current pass are dropped.
2. and 3. **Range of X drawn by the pass:**
   - `[−π/2, π/2]` with the cut at the date line;
   - `[π/2, π]` with the cut at the centre;
   - `[π, 3π/2]` shifted by −2π, also with the cut at the centre.
4. **Latitude limit:** `|Y|` stays below the latitude limit, 90° minus `--view.clip.dlat`.

For polar projections the first clip distance removes points within 30° of the opposite pole.

As a result:

- The map ends exactly at ±180°.
- `posmax`, the 10° band in `LAND.fs`, the 0.49 limit and `--view.clip.dlon` are gone. `dlon` is still
  accepted but ignored.
- The scissor rectangle (`--view.clip.xmin` …) only applies window fractions now.

### 5.3 Sizes and interaction

- **Sizes:** line widths, arrows, points and labels given in pixels have the same size on maps as on the
  globe:
  - `pixelToDistAtNadir` returns radians at the centre;
  - `scalingFactor` is the projection scale relative to the centre;
  - labels and points use `length10`.
- **Picking:** inverse of the affine view, then `P⁻¹` and `fromFrame`.
- **Keys and mouse:**
  - Arrow keys pan by 10 % of the window height on maps.
  - The mouse wheel changes `fov` by a constant 5 % per step.
  - Shift-P toggles perspective/orthographic again.

### 5.4 Not done

- The formulas still exist in C++ and in GLSL, with no automatic check that they agree.
- There is no warning when `pitch` or `yaw` is given on a map; both are still ignored there.
- There is no mouse-drag panning, and `view.clip.xmin…` were not renamed.

### 5.5 Test suite

The 21 plane-projection tests of `scripts/runtest.pl` were converted so that they keep their framing.

- **`fov`:** the old half-height, converted to Earth radii (× π for cylindrical, × 2 for polar),
  divided by `k(φc) · (distance − 1)`.
- **Vector density:** scaled by `fov_new / fov_old`, because it is computed from `distance · fov`.

Differences that remain in the new reference images:

- Maps reach ±180° (cylindrical) and ±85° (`LATLON`).
- Polar contour lines are thinner. Before, they were (1 + sin φc) times wider than requested, about 1.7 times over Europe.
- Map labels and points have their globe size in pixels.
- `--scene.center.on` frames domains like on the globe.

## Figures

| File | Content |
|---|---|
| `fig/defaults.png` | the four plane projections with default view options |
| `fig/same-view.png` | `--view.lat 46.7 --view.lon 2 --view.fov 5` in XYZ, LATLON, MERCATOR, POLAR_NORTH |
| `fig/domain-fit.png` | AROME 2.5 km domain framed by `--scene.center.on` in the four projections |
| `fig/polar-orientation.png` | POLAR_NORTH: panning in lon rotates the map; lat 89.9 vs 90 |
| `fig/camera-params.png` | LATLON: pitch/yaw ignored, roll vs scissor, distance, lat, orthographic |
| `fig/perspective-layers.png` | field scale 1.0 vs 1.1 in perspective, and the difference |
| `fig/seam.png` | LATLON with and without `--view.clip` |

The figures were made with
`bin/glgrib-egl --render.offscreen.on --render.width 800 --render.height 500 --coast.on --grid.on …` and
then combined with PIL.
