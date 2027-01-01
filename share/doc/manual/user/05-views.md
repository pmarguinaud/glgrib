# 5. Views, projections and animation

![The projections of glgrib, on t850](../fig/projections.png)

## The camera

By default glgrib shows the globe (`--view.projection XYZ`), seen by a camera that looks at the
point `--view.lon`, `--view.lat`, from `--view.distance` (6 Earth radii) with an angle of view
`--view.fov` (20°): a smaller angle zooms in. `view.roll`, `view.pitch` and `view.yaw` turn the
camera; `--view.transformation ORTHOGRAPHIC` replaces the perspective by a parallel projection.

In a window the view moves with the arrows (north, south, west, east), the mouse (a left click
centres the view on the point clicked) and the scroll wheel (zoom); Space resets it. The
[key reference](../reference/keys.md) lists all the keys.

## Plane projections

| `--view.projection` | Map |
|:--|:--|
| `XYZ` | the globe |
| `LATLON` | plate carrée: longitude and latitude as x and y |
| `MERCATOR` | Mercator |
| `POLAR_NORTH`, `POLAR_SOUTH` | polar stereographic, centred on a pole |
| `MOLLWEIDE` | the whole globe in an ellipse, equal area |
| `ROBINSON` | the whole globe, neither equal area nor conformal |
| `COLLIGNON` | the whole globe in a triangle, equal area |
| `BONNE` | the whole globe in a heart, equal area |
| `LAMBERT` | Lambert conformal conic (regional maps) |
| `LAMBERT_AZIMUTHAL` | Lambert azimuthal equal area (regional maps, or a hemisphere) |

![The maps of the whole globe and the Lambert projections](../fig/maps-globe.png)

On plane projections, `view.lon` and `view.lat` are the centre of the map and `view.fov` (or
`view.distance`) its scale. The central meridian follows the view, unless `view.meridian.on` fixes
it at `view.meridian.lon` (in polar projections, the meridian that points down from the pole).
In `BONNE`, `LAMBERT` and `LAMBERT_AZIMUTHAL`, as in polar projections, it is the longitude of the
view when the projection is chosen: the map does not turn when the view moves.

These three projections also have standard parallels (where lengths are kept):

```sh
# The Lambert map of 43N and 62N, central meridian 10E
glgrib --view.projection LAMBERT --view.parallels.on --view.parallels.lat1 43 --view.parallels.lat2 62 \
  --view.meridian.on --view.meridian.lon 10 --view.lon 10 --view.lat 50 --view.fov 15 --landscape.on
# The European grid EPSG:3035 (on a spherical Earth)
glgrib --view.projection LAMBERT_AZIMUTHAL --view.parallels.on --view.parallels.lat1 52 \
  --view.meridian.on --view.meridian.lon 10 --view.lon 10 --view.lat 52 --view.fov 9 --landscape.on
```

`LAMBERT` uses both `lat1` and `lat2` (equal: a tangent cone), on the same side of the equator and at
least 5 degrees from it; `BONNE` uses `lat1`; for `LAMBERT_AZIMUTHAL`, `lat1` is the latitude of the
centre of the map. Without `view.parallels.on`, it is the latitude of the view when the projection is
chosen (at least 5 degrees from the equator for the first two).

Lat/lon and Mercator maps stop `view.clip.dlat` degrees from the poles, polar and Lambert conformal
maps at `view.clip.polar` degrees of latitude in the other hemisphere, `LAMBERT_AZIMUTHAL` at the same
distance from its centre (90 + `view.clip.polar` degrees). Ctrl-P cycles through the
projections in a window, Shift-P switches between perspective and orthographic.

Vertical sections are walls above the globe: they are not drawn on plane projections, where
`--section.on` shows them in a panel (chapter 2). Ticks and labels around the map are in chapter 6 (`--ticks.*`).

## Schmidt zoom

`--view.zoom.on` stretches the globe around a point (`view.zoom.lon`, `view.zoom.lat`), as the
stretched grids of ARPEGE do: `view.zoom.stretch` below 1 enlarges the area around the point and
shrinks the opposite side, while the globe stays whole. Ctrl-Scroll changes the stretch in a
window.

## Several views in a window

`view.clip.xmin` to `view.clip.ymax` restrict the view to a part of the window. Ctrl-C clones the
window; Ctrl-L makes a window the master, whose view moves the others.

## Light

`--scene.light.on` lights the globe as the sun would: from `scene.light.lon`, `scene.light.lat`,
or from the position of the sun at `scene.light.date`, or at the date of the first field
(`scene.light.date_from_grib.on`). `scene.light.night` is the light left on the night side (0.1),
`scene.light.twilight` the width of the day/night boundary in degrees (0: Lambert shading, the
brightness following the angle of the sun). In a window, L toggles the light, Ctrl-click puts the
sun above the cursor, Alt-arrows move it. Fields are darkened by the light unless
`--field[N].light.off`.

## Animation

| Option | Animates |
|:--|:--|
| `--scene.rotate_earth.on` | the globe turns eastward, `rate` degrees per frame (Tab in a window) |
| `--scene.light.rotate.on` | the sun turns westward (Ctrl-Tab) |
| `--scene.lon_at_hour H` | centres the view on the longitude where it is H o'clock solar time, at the date of the fields (follows them through the slots) |
| `--scene.travelling.on` | the view moves along the great circle from `pos1` to `pos2` in `frames` frames, optionally changing the angle of view (`pos1.fov`, `pos2.fov`) and easing in and out (`ease.on`) |
| `--scene.interpolation.on` | the fields move through their slots (times), `frames` frames between two slots |
| `PARTICLE` fields, `stream.motion.on` | particles and waves along stream lines move at each frame |

In a window, `--scene.fps` sets the speed of the animations (frames per second); 0 advances one
step per frame drawn. Off screen, `--render.offscreen.frames N` writes N frames;
`--render.offscreen.frames 0` writes the whole timeline: the frames of the travelling, or all the
slots of the interpolation. A window that shows nothing that moves is redrawn only when something
changes (a key, the shell, a resize), so it uses no CPU or GPU while idle.

```sh
# A travelling from Paris to New York, 72 frames, interpolating 4 forecast times
glgrib --field[0].path t+0.grb t+6.grb t+12.grb t+18.grb --coast.on \
       --scene.travelling-{ --on --frames 72 --pos1.lon 2 --pos1.lat 49 --pos2.lon -74 --pos2.lat 41 }- \
       --scene.interpolation-{ --on --frames 24 }- \
       --render.offscreen.on --render.offscreen.frames 0 --render.offscreen.format frame_%N.png
```

## See also

- [Option reference: view](../reference/options.md#view), [scene](../reference/options.md#scene)
- Algorithms, [chapter 8](../algorithms/08-projections.md): projections and coordinates
- Galleries: [`PROJECTION.md`](../../glgrib/PROJECTION.md), [`MISC.md`](../../glgrib/MISC.md);
  studies: `share/doc/projection`, `share/doc/coordinates`, `share/doc/animation`
