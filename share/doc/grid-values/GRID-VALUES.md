# Values written at grid points

`--field[N].values.on` writes the value of a field at grid points, as `contour_grid_value_plot` of Magics
does. Options: user manual, chapter 2; choice of the points: algorithms, chapter 2; code: class `GridValues`.

![One point in 6 on a lat/lon grid, values in °C](../glgrib/samples/gridvalues/TEST_0000.png)

## Checks

- **Values and positions.** `tools/latlon.cc` writes the grid of a GRIB file with the latitude, or the
  longitude, of each point (from ecCodes) as its value. Drawn with `values.on`, `values.marker.on` and
  `--grid.on --grid.labels.on`, the figures must agree with the meridians and parallels. Looked at on a lat/lon, a
  reduced Gaussian, a Lambert and a stretched and rotated Gaussian grid (there, ecCodes gives the
  coordinates relative to the pole of stretching).
- **Change of view.** Options changed by `set` in the shell (view, projection, step, scale, on and off) give the
  same images as new runs: 0 pixels differ.
- **Other pictures.** The tests which existed before are compared in check mode: 0 pixels differ.
- **Cost.** Zoom of 20 frames on a T1798 field (6 million points): 2.3 s without values, 2.6 s with
  `values.density` 15, 5.7 s with `values.step` 1.

## Limits

- `VERTICAL` fields have no values; vector fields show the speed only.
- With `geometry.height.on`, the figures stay at the height of the sphere.
- All the figures of a field have the same colour.
- Collisions do not know the rotation of the labels on the maps which are not cylindrical: near the edge of a
  Mollweide map, for instance, figures may overlap.
- Near the edge of a map, a figure may be cut.
- On the maps cut along a meridian and drawn in several passes (Mollweide, Robinson...), the letters which go past
  the limit of a pass, 90° from the centre, had dark edges: they were blended with the background, before the next
  pass painted the field there. *Solved in January 2027:* the labels are drawn after all the passes.
