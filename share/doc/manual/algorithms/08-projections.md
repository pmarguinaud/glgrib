# 8. Projections and coordinates

Every object of the scene is stored in geographic coordinates (longitude and latitude, or unit
vectors) and projected in its vertex shader, at every frame; changing the projection redraws,
it does not recompute. The formulas are written once, in `shaders/include/projection.h` and
`formulas.h`, files that are both GLSL and C++ (with `glm`), so `View.cc` uses the same text on
the CPU (picking, labels, sizes).

## The chain of coordinates

1. **Geographic:** a unit vector, x towards (0° E, 0° N), z towards the North Pole.
2. **Frame:** the Schmidt stretching of `--view.zoom` (the formula of stretched grids, chapter 1),
   then the rotation of `--view.trans` (a checked orthogonal matrix). Both are optional.
3. **Projection:**
   - `XYZ`: the frame point itself, seen by a 3D camera (perspective or orthographic);
   - plane projections: map coordinates (X, Y) in Earth radii (`compMapPos`). The map lies in
     the plane x = 0 of the 3D world, and x only orders the layers by depth (a layer of radius r
     is moved by r − 1 towards the camera).
4. **Screen:** for plane projections, a 2D affine transform: the centre of the view, the rotation
   `view.roll`, and a half-height k(φc) · H₀, where H₀ is the half-height the globe would show
   with the same `fov` and `distance`: the same `fov` gives the same scale at the centre in every
   projection.

Picking (the position under the cursor, a click that centres the view) runs the chain backwards:
inverse affine transform, inverse projection, inverse frame; on the globe, the ray of the cursor
is intersected with the sphere.

## Formulas

λc is the central meridian: it follows `view.lon` in `LATLON` and `MERCATOR`, is taken from the
view at start-up in polar projections, or is fixed by `view.meridian.lon`.

| Projection | X | Y | Scale factor k |
|:--|:--|:--|:--|
| `LATLON` | λ − λc | φ | 1 along meridians, 1/cos φ along parallels |
| `MERCATOR` | λ − λc | ln tan(π/4 + φ/2) | 1/cos φ (conformal) |
| `POLAR_NORTH` | 2 tan(c/2) sin(λ − λc) | −2 tan(c/2) cos(λ − λc) | 2/(1 + sin φ) (conformal) |
| `POLAR_SOUTH` | the same from the South Pole, X mirrored | | 2/(1 − sin φ) |

(c: the angular distance to the pole.)

![The same `fov` over Europe gives the same scale at the centre in each projection](../../projection/fig/europe.png)

## Clipping and the date line

Each vertex shader writes `gl_ClipDistance` values:

- polar maps stop at `view.clip.polar` degrees of latitude in the other hemisphere;
- `LATLON` and `MERCATOR` stop `view.clip.dlat` degrees from the poles;
- on the globe, lines on the far side of the Earth are clipped (chapter 6).

On `LATLON` and `MERCATOR`, a triangle or segment that crosses the cut at λc ± 180° would be
drawn across the whole map. The scene is drawn in up to three passes, with X computed in
[−π, π[ (pass 0, keeping [−π/2, π/2]) or in [0, 2π[ (passes 1 and 2, keeping [π/2, π] and, shifted
by −2π, [−π, −π/2]); in each pass, primitives near its own cut are dropped, so every primitive is
drawn whole by one pass. When the window covers less than 180° of longitude, pass 0 alone is
enough and the other two are skipped.

## Sizes on the screen

Lengths given in pixels (line widths, arrows, points, labels) are converted with
`View::pixelToDistAtNadir` (radians per pixel at the centre of the view); in the shaders,
`scalingFactor` is the scale of the projection at the point relative to the centre. On `LATLON`,
where the scale differs along the parallels and the meridians, wide lines are built in the map
plane, so that their width does not depend on their direction; arrows are built in the map too.

## Text and labels

Labels on the map (cities, contour values, grid) are anchored at a geographic point, projected
like the rest, and drawn in front of the map in screen units; in polar projections they are turned
towards the pole.

## Data grids and landscape images

The projections of the data grids (lat/lon, Lambert, Gaussian, chapter 1) and of the landscape
image (plate carrée or Web Mercator, chapter 10) are another matter: they give the geographic
position of each grid point or texel, which then goes through the chain above.

## See also

- User manual, [chapter 5](../user/05-views.md)
- Studies: `share/doc/projection` (`PROJECTION.pdf`, `FIXES*.pdf`), `share/doc/coordinates`
