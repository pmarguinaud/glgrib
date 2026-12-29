---
title: "More map projections: Mollweide, Robinson, Collignon, Bonne, Lambert"
date: 2026-12-29
---

The projections drawn by Magics in its examples and missing in glgrib were added to `view.projection`:
`MOLLWEIDE`, `ROBINSON`, `COLLIGNON`, `BONNE`, `LAMBERT` (conformal conic, one or two standard parallels) and
`LAMBERT_AZIMUTHAL` (equal area, EPSG:3035 for instance). `PROJECTION.md` did not recommend a native Lambert
display; the passes made for the date line serve it with little code.

![The new projections](../manual/fig/maps-globe.png)

# How it works

- Formulas are in `shaders/include/formulas.h`, used by the shaders and by the C++ code. No library is needed.
- Maps cut along the meridian opposite to the central one are drawn in three passes, as `LATLON` and `MERCATOR`:
  the clip distances now apply to the longitude, before the projection.
- `Projection::getLonRange` gives the longitudes shown by the window, so that useless passes are skipped.
- `view.parallels.on`, `lat1`, `lat2` set the standard parallels (or the centre, for `LAMBERT_AZIMUTHAL`).
  Without them, the latitude of the view when the projection is chosen is used.

The formulas and the options are described in the manual (algorithms, chapter 8; user manual, chapter 5).

# Checks

`python3 share/doc/projection/tools/mapcheck.py` (about 30 s):

| Check | Result |
|---|---|
| Formulas against PROJ, on a sphere | relative error below 1e-5; `LAMBERT_AZIMUTHAL` 2e-5; `ROBINSON` 2e-3 |
| Inverse, then direct projection | below 1e-5; `LAMBERT_AZIMUTHAL` 2e-3 near the antipode of its centre |
| Shaders against C++, 9 projections, 3 views each | every point of the graticule within 2 pixels of its line |
| Picking (screen, geographic, screen) | within 0.002 pixel |
| Pictures with and without skipped passes, 105 views | identical |

The 226 regression tests give the same pictures as before (`CHECK=1`). Eight tests were added
(`mollweide`, `robinson`, `robinson_edge`, `collignon`, `bonne`, `lambertconic`, `lambertconic_pole`, `lambertazimuthal`).

# Limits

- The Earth is a sphere, as everywhere in glgrib; Magics and EPSG:3035 use an ellipsoid.
- `ROBINSON` uses polynomials instead of the table of the projection: up to 0.0015 Earth radius (10 km).
- Arrows, labels and points near the edge of the map are drawn whole, and may go past it.
- On `BONNE`, the area between the last row of a Gaussian grid and the pole may stay empty (less than one mesh).
- There is no option to draw the outline of the map.
- Automatic standard parallels are moved to 5 degrees from the equator when the view is closer.
