# 2. Fields

A scene shows up to ten fields, `--field[0]` to `--field[9]` (F1 to F10 select them in a window).
Each field has a type, a list of files (`path`), a palette (chapter 3) and options for its type.

![The field types on the same data: t850 for the scalar types, wind at 20 hPa for the vector
types, temperature on four pressure levels for the vertical section](../fig/field-types.png)

## Data files and field references

An entry of `--field[N].path` is a *field reference*: a file, optionally followed by `%` and a
selector.

| Reference | Field read |
|:--|:--|
| `t850.grb` | the first GRIB message of the file |
| `data_uv.grib%shortName="u"` | the first message whose keys all have the given values |
| `ghtuv.grib%discipline=0,parameterCategory=2,parameterNumber=2,level=850` | the same, with several keys |
| `joachim_surf.grib%rank=3` | the third message of the file (counted from 1) |
| `era5.nc%t,level=500,time=2` | a slice of the variable `t` of a netCDF file (see [netCDF files](#netcdf-files)) |
| `ICMSHFCST+0001%SURFTEMPERATURE` | the article `SURFTEMPERATURE` of an FA (LFI) file, which holds a GRIB message |

Keys are ecCodes keys, compared by their native type, and the whole value must match; a value in
double quotes is a string (in a shell command line, quote the quotes: `'%shortName="u"'`). The
first message that matches is read; `rank=N` (alone or with other keys) picks the N-th. GRIB
editions 1 and 2 are read, on these grids (algorithms, chapter 1): regular lat/lon
(grid template 0), rotated latitude/longitude (1), Mercator (10, 13), polar stereographic (20), Lambert
conformal (30, 33), Lambert azimuthal equal area (140), and Gaussian grids, regular (global) or reduced,
stretched and rotated or not, octahedral included (40 to 43). The values may have any
scanning mode, except on the Lambert grids of AROME (33). Reduced lat/lon grids, Gaussian grids cut to an
area and spherical harmonics are not read. Field references are relative to the current directory.

A field that cannot be read (missing file, no message, grids that differ) is skipped with
"Cannot load field : ..."; `--field[N].fatal.on` stops glgrib instead.

### netCDF files

Fields of netCDF files (classic or netCDF-4) on a **regular lat/lon grid** are read as well:

```sh
glgrib --field[0].path 'era5.nc%t2m'
glgrib --field[0].path 'levels.nc%t,level=500,time=2' --field[0].units.name degC
glgrib --field[0].type VECTOR --field[0].path 'levels.nc%u,level=500' 'levels.nc%v,level=500'
```

The selector holds the name of the variable (`%t`, or `%shortName="t"`), then the slice:

| Key | Value |
|:--|:--|
| `level` | value of the level, in the units of the file |
| `time` | position from 1, or date `YYYY/MM/DD_hh:mm:ss` |
| name of another dimension | position from 1 |

What is not needed can be left out: a file with a single field needs no selector, and a dimension
of size 1 no key. When several fields match, glgrib draws none, and the message lists the
variables, levels and times of the file.

- The latitudes and longitudes are found by the CF attributes `units`, `standard_name` and `axis`,
  then by the usual names. Rows may go south or north, longitudes may cross 180° or 360°.
- Rotated and projected grids (`grid_mapping`), latitudes and longitudes of two dimensions, and
  irregular values are refused, with a message. One exception: when only the rows next to the poles
  are out of step (half cells), they are drawn at the poles, with a warning.
- `scale_factor`, `add_offset`, `_FillValue`, `missing_value` are applied; `valid_min`, `valid_max`
  and `valid_range` too, if they have the type of the variable.
- The usual variables (`t2m`, `msl`, `z`, or `standard_name` such as `air_temperature`) take the
  GRIB parameter, hence the palettes of the preferences, if their units are the same. The others
  keep the name and the units of the file.
- A field has no date if the calendar is not the usual one (`noleap`, `360_day`) or if the times
  are in months or years.
- Only the variables of the root group are read. Observations in netCDF are read by
  `--geopoints[N].path` (chapter 7).

## Types

`--field[N].type` chooses how the values are drawn:

| Type | `path` | Drawing | Main options |
|:--|:--|:--|:--|
| `SCALAR` (default) | one file per slot | colours of the palette on the grid; or points, or a wireframe | `scalar.*` |
| `CONTOUR` | one file per slot | lines at levels, dashes, labels | `contour.*` |
| `ISOFILL` | one file per slot | bands of colour between levels | `isofill.*` |
| `VECTOR` | u and v files per slot | norm in colours, arrows or barbs | `vector.*` |
| `STREAM` | u and v files per slot | stream lines, evenly spaced, optionally moving | `stream.*` |
| `PARTICLE` | u and v files per slot | particles carried by the wind, with trails | `particle.*` |
| `VERTICAL` | one file per level | a section between points, on the globe | `vertical.*` |

### Scalar fields

The default drawing interpolates the colours linearly inside the triangles of the grid.
`scalar.smooth.on` smooths the colours further, `scalar.points.on` draws one point per grid point
(size and scale in `scalar.points.*`), `scalar.wireframe.on` draws the triangles.
`scalar.nearest.on` gives each pixel the value of the nearest grid point, for categorical fields
(precipitation type, land use) where an interpolated value means nothing;
`scalar.discrete.on` draws a field of a few integer values with one colour per value.
`scalar.pack.bits` (8, 16 or 32; 16 by default) is the precision kept on the GPU.

### Contours

Levels come from `contour.levels`, or from an interval, or `contour.number` levels between
`contour.min` and `contour.max` (the range of the field by default):

```sh
glgrib --field[0].path z500.grb --field[0].type CONTOUR --field[0].units.name dam \
       --field[0].contour-{ --interval 8 --reference 552 --highlight.on }-
```

- `contour.interval`: one level every interval, counted from `contour.reference` (0 by default), in the
  units of the field. `contour.min` and `contour.max` limit the levels. The levels do not depend on the
  range of the field, so that two dates can be compared.
- `contour.highlight.on`: one line in `contour.highlight.frequency` (4) is drawn with the width
  `contour.highlight.width` (3), counted from the reference level, or from the lowest level if the
  reference is not a level. It works also with `contour.levels` and `contour.number`.

Each level can have its own width
(`contour.widths`), dash pattern (`contour.patterns`, one string per level: the characters equal
to the first one are drawn, the others are gaps, for instance `XX-` or `X--X`) and dash length
(`contour.lengths`, in pixels). With `contour.interval`, these three lists are repeated from the reference
level: one pattern and one length are enough for all the lines, and widths `2 0` draw one wide line in two. `contour.labels.on` writes the value along the lines longer than
`contour.labels.distmin` degrees, with `contour.labels.format` (`%12.2f` by default), in the units of the field (see [Units](#units)), and the font
options of chapter 6. The colour of a line is that of its level in the palette; a single colour
(`--field[0].palette.colors black`) draws all lines in black.

### Isofill

Bands between `isofill.levels`, or every `isofill.interval` from `isofill.reference` (as for
contours), or `isofill.number` levels between `isofill.min` and `isofill.max`; each band has the
colour of the palette at its middle. The values below the first level and those from the last level take
the first and the last colour; with `isofill.outside.off`, nothing is drawn there (no pattern or symbol
either); `isofill.smooth.on`
blends the edges over one pixel. Unlike a scalar field drawn with a palette of classes, the
edges of the bands are computed exactly on the triangles (algorithms, chapter 3).

`isofill.pattern.on` fills the bands with hatches or dots, in the colour of the band, instead
of plain colours: to show a second field above a coloured one, or for black and white prints.

```sh
glgrib --field[0].path t.grb --field[0].palette.name cold_hot \
       --field[1].path rh.grb --field[1].type ISOFILL --field[1].scale 1.002 \
       --field[1].isofill.levels 80 95 --field[1].palette.colors black \
       --field[1].isofill.pattern-{ --on --names none diagonal_up dots --spacing 10 10 6 }-
```

- `isofill.pattern.names`: one pattern per band, from the lowest values (*n* levels make
  *n* + 1 bands), among `none`, `solid`, `horizontal`, `vertical`, `grid`, `diagonal_up`,
  `diagonal_down`, `cross` and `dots`. Without names, the bands take the six hatches in turn.
- `isofill.pattern.spacing` (between lines or dots), `.width` (of the lines) and `.size`
  (diameter of the dots) are in pixels, one per band. For all these lists, a list shorter than
  the number of bands is repeated.
- `isofill.pattern.background`: colour between the lines or dots, transparent by default.

The patterns are fixed to the window: their spacing does not depend on the projection or on the
zoom, and they stay in place when the globe turns. Sizes in pixels do not follow
`--render.width`: a larger picture needs larger values. The colour bar shows one box per band,
with its pattern, over `colorbar.background` (white); each level is written at the limit of two
boxes.

`isofill.symbol.on` draws a symbol at grid points instead of filling the bands: precipitation
types with their weather symbols, or a risk with one shape per class. With `isofill.pattern.on`
as well, the bands have both (`solid` for plain colours under the symbols).

```sh
glgrib --field[0].path ptype.grib --field[0].type ISOFILL --colorbar.on --coast.on \
       --field[0].isofill.levels 0.5 1.5 3.5 5.5 \
       --field[0].isofill.symbol-{ --on --names none ww_61 ww_67 ww_71 none \
                                   --colors black green red blue }-
```

- `isofill.symbol.names`: one symbol per band, from the lowest values: `none`, a shape (`square`,
  `circle`, `triangle`, `triangle_down`, `diamond`, `star`, `hexagram`, `plus`, `cross`,
  `asterisk`; `square_open`, `circle_open`, `triangle_open`, `triangle_down_open`,
  `diamond_open`, `star_open`; `circle_plus`, `circle_cross`, `circle_dot`, `square_plus`,
  `square_cross`), or a weather symbol by its name (`ww_61`, `CL_1`, `CM_1`, `CH_1`, `N_4`,
  `a_2`: chapter 7).
- `isofill.symbol.size`: font size (fraction of the window height); `.colors`: the colours of the
  bands by default. For all these lists, a list shorter than the number of bands is repeated.
- `isofill.symbol.density`: number of symbols over the height of the window, whatever the zoom;
  or `.step`: one row and one point in *n*, 1 for every grid point. The symbol is that of the
  value of the grid point.

### Vectors

`path` holds the u and v components, in pairs (`u0 v0 u1 v1 ...` for several slots). The norm is
drawn like a scalar field (`vector.norm.on`); arrows (`vector.arrow.*`) or barbs
(`vector.barb.*`) show the direction, `vector.density` of them across the view. The arrows are
scaled so that `vector.arrow.ref` (the largest speed by default) is as long as the distance
between two arrows; `--arrowkey.on` draws a reference arrow (chapter 6). Barbs follow the WMO
rules: `vector.barb.step` per full barb (5 by default, half barbs for half of it), a pennant per
`vector.barb.pennant.step`, a circle under `vector.barb.circle.level`. Components relative to the
grid (`uvRelativeToGrid`) are turned to north and east.

- Colours: the colour `#00000000` for `vector.arrow.color` or `vector.barb.color` gives the arrows
  the colour of the speed. `vector.color.path` takes the colours from another field on the same
  grid (temperature, height), one file for each time step or one for all, with the palette
  `vector.color.palette`; the colour bar shows this palette when `vector.norm.off`.
- `vector.barb.dash` draws dashed barbs, to tell a second wind from the first one: `off_level`
  dashes the whole shaft (another level), `off_time` the shaft up to the barbs (another time).
- `vector.arrow.width` and `vector.barb.width` give the width of the lines in pixels (0, the
  default: thin lines); the reference arrow has the same width. `vector.barb.pennant.fill.on`
  fills the pennants.
- `vector.arrow.position center` puts the middle of the arrows at the grid points, instead of
  their tail.
- `vector.arrow.calm.on` draws a circle of `vector.arrow.calm.size` pixels instead of the arrow
  when the speed is under `vector.arrow.calm.level` (0.5; in the units of the field).
- `vector.origin.marker` puts a `circle` or a `dot` at the grid point, `vector.origin.size` pixels
  in radius.

```sh
glgrib --field[0].type VECTOR --field[0].path u.grib v.grib --colorbar.on --coast.on \
       --field[0].vector-{ --norm.off --arrow.off --barb.on --barb.dash off_time --origin.marker circle \
                           --color.path t.grib --color.palette.name cold_hot }-
```

### Stream lines

Evenly spaced stream lines (algorithms, chapter 4): `stream.dsep` is the distance between lines in
km (0: from `stream.density` and the size of the domain); lines stop under `stream.minspeed` or
after `stream.maxlen` km; `stream.width` sets the width (0: thin lines, coloured by speed).
`stream.motion.on` animates waves along the lines.

### Particles

Particles carried by the wind, computed on the GPU, each with a trail of `particle.trail`
positions. `particle.number` particles fill the screen whatever the zoom; their speed is
`particle.speed` pixels per frame for the fastest ones (or `particle.dt` seconds per frame);
`particle.even.on` keeps their density even by moving them out of crowded cells. A particle field
moves at every frame: in a window it keeps the display busy; off screen, write several frames
(`--render.offscreen.frames 100`).

### Vertical sections

`path` lists one file per level; `vertical.lon` and `vertical.lat` list the
points of the section (several legs are joined). The height of each level is chosen with
`vertical.height.*`: uniform steps (default), constant values, the GRIB level (pressure through the
standard atmosphere), geopotential or height files, or model levels from the surface pressure.
`vertical.height.ground.path` hides the points under the ground. A vertical section is a wall on
the globe: it is not drawn in plane projections.

`--section.on` draws the same section in a panel over the map, with the distance along the section
on the horizontal axis and the pressure or the height on the vertical one, and its path on the map;
this works in all projections.

```
glgrib --field[0].type VERTICAL --field[0].path t_1000.grib2 t_850.grib2 t_500.grib2 t_200.grib2 \
       --field[0].vertical.lon 0 30 --field[0].vertical.lat 50 10 \
       --field[0].vertical.height.surface.path surface_pressure.grib2 \
       --view.projection MERCATOR --coast.on --colorbar.on --section.on
```

![Two vertical sections of the zonal wind: paths on the map, and panel with the
ground](../../glgrib/samples/sectionmap/TEST_0000.png)

| Option | Role |
|:--|:--|
| `section.field_rank` | the field drawn; by default the selected one, or the first of type `VERTICAL` |
| `section.position.*` | the panel, in heights of the window; `xmax` = 0 is the right edge. `xmin 0`, `ymin 0`, `ymax 1` fill the window |
| `section.y.axis` | `pressure` (logarithmic scale), `height`, or `auto`: pressure for pressure and model levels, height otherwise |
| `section.y.bottom`, `section.y.top`, `section.y.levels` | range and labels of the vertical axis, in hPa or km |
| `section.x.axis`, `section.x.interval` | labels of the horizontal axis: `distance` or `lonlat`; distance between them (km) |
| `section.path.*` | the path on the map: `on`, `color`, `width` |
| `section.title.*`, `section.grid.*`, `section.font.*`, `section.background`, `section.frame.color`, `section.ground.color` | title, lines at the labels, texts and colours |

The colours are those of the palette of the field: `--colorbar.on` shows them. The ground is drawn when
it is known: from `vertical.height.ground.path`, `vertical.height.surface.path` or the relief. A
dashed line marks each turning point of the path; sections separated by 9999 are drawn side by side.
Contours and wind arrows are not drawn in the panel.

## Scale and order

Each field is drawn on a sphere of radius `--field[N].scale` (1.001 by default; the coastlines
are at 1.005, the landscape at 1). A larger scale puts a field above another: clouds at 1.03, 1.04,
1.05 above a surface field. G and Ctrl-G change the scale of the selected field in a window.
`--field[N].visible.on` (or H) hides a field; `light.on` lets the scene light darken it.

## Relief

`geometry.height.on` raises each grid point by the value of the field itself, or of the field of
`geometry.height.path` (the orography, for instance), multiplied by `geometry.height.scale`.

## Slots: several times

With several references in `path` (or pairs for the vector types), `--field[N].slot` chooses the
one shown, from 0. A fraction interpolates linearly between two slots, the date too.
`--scene.interpolation.on` animates the slot over all the files, `--scene.interpolation.frames`
frames per slot; Page Up and Page Down move the slot of the selected field in a window.

## Differences

`--field[N].diff.on` shows `path[slot] − path[slot+1]`: the first file minus the second, for
every type (the components of vector types are subtracted). The colour range is made symmetric
around 0 and the title says "NAME (difference)". `glgrib --diff FILE1 FILE2` (or
`--diff.path FILE1 FILE2`) walks two files message by message and shows the differences, with
the `cold_hot` palette. The fields which the second file does not have are skipped:

- GRIB: the message with the same keys, else the first one which differs only by its date and step;
- netCDF: the same variable and level, whatever their order (hPa and Pa are converted). If the files have
  dates in common, the fields of the same date are compared; otherwise, those of the same position in
  time, so that two forecasts can be compared. A netCDF file cannot be paired with a GRIB file in this
  mode; give the two fields to `--field[N].path` with `--field[N].diff.on`.

## Missing values

Points equal to the missing value of the GRIB message are missing; `--field[N].missing.on` with
`missing.value` and `missing.epsilon` adds another value. Missing points are not drawn (the
background shows through), do not count in the range of the palette, and are skipped by
contours, isofill, arrows and stream lines. A point missing in either input of a difference or
an interpolation is missing in the result.

## Units

By default, values are in the units of the file (`m**2 s**-2` for the geopotential, `K` for the
temperature). `--field[N].units.name` converts them when the field is read: everything then uses the
new units, both what glgrib writes (contour labels, colour bar, highs and lows, grid values, value
under the cursor) and what is given (`contour.levels`, `isofill.levels`, `palette.min`,
`palette.max`, `palette.values`, steps of the wind barbs).

```bash
glgrib --field[0].path z500.grb --field[0].type CONTOUR --field[0].units.name dam \
  --field[0].contour.levels 540 548 556 564 --field[0].contour.labels.on \
  --field[0].contour.labels.format %.0f
```

| Option | Meaning |
|---|---|
| `units.name` | `K` `degC` `degF`; `Pa` `hPa` `kPa`; `m` `dam` `km` `cm` `mm` `ft` `m2/s2`; `m/s` `km/h` `kt` `mph`; `mm/s` `mm/h` `mm/day`; `kg/kg` `g/kg`; `1` `%`; `1/s` `1e-5/s`; `K m2/kg/s` `PVU`; `auto`; `file` |
| `units.scale`, `units.offset` | other conversions: value = scale × value of the file + offset; `units.name` is then only a name |

- `auto` takes the usual units of the parameter: °C for temperatures, hPa for pressures, dam for the
  geopotential and its height, mm for precipitation and snow, g/kg, 10⁻⁵ s⁻¹ and PVU. Other fields
  are left in the units of the file (winds too).
- A geopotential (`m**2 s**-2`) is divided by 9.80665 to give a height. Other quantities in
  `m**2 s**-2` (CAPE) are converted in the same way if a length is asked: do not ask for it.
- A conversion which has no meaning (a geopotential in °C) is an error.
- `style.on` chooses the usual units of the parameter, with its palette and its levels (chapter 9).
- The palettes of the preferences and of the styles are converted, and the palette saved by Ctrl-S is
  written in the units of the file.
- A difference of two fields has no offset: 1 K is 1 °C.
- `missing.value` stays in the units of the file, and the relief does not depend on the units.
- For wind types the components are converted, without offset; `vector.color.units` gives the units of
  the field which colours the arrows. Particles ignore the option.
- `palette.scale`, `palette.offset`, `values.scale` and `values.offset` still apply, to the figures of
  the colour bar and to the grid values only, after this conversion.

## High and low labels

`--field[N].hilo.on` writes H and L at the highs and lows: grid points that are the largest (or
smallest) within `hilo.radius` degrees.

| Option | Meaning |
|:--|:--|
| `hilo.type` | `letter` (default), `value` or `both`: the value under the letter |
| `hilo.format` | format of the value (`%.1f`), in the units of the field (see [Units](#units)) |
| `hilo.value.size` | size of the value under a letter, as a fraction of the size of the letter (0.7) |
| `hilo.hi.off`, `hilo.lo.off` | lows only, highs only |
| `hilo.hi.min`, `hilo.hi.max`, `hilo.lo.min`, `hilo.lo.max` | highs and lows are written only when their value is in this range |
| `hilo.hi.color`, `hilo.lo.color` | colours of the highs and of the lows (by default, that of the font) |
| `hilo.hi.text`, `hilo.lo.text` | letters (`H` and `L`) |
| `hilo.font.*` | size, colours and halo (chapter 6) |
| `hilo.collision.on` | hide a label that would overlap one written before; a letter and its value are hidden together |

```sh
glgrib --field[0].path msl.grb --field[0].type CONTOUR --field[0].units.name hPa \
       --field[0].hilo-{ --on --type both --format %.0f --hi.color blue --lo.color red --lo.max 1005 }-
```

## Values at grid points

`--field[N].values.on` writes the value of the field at grid points, for every type except
`VERTICAL` (for vector types, the speed). The number is that of the grid point, not interpolated.

| Option | Meaning |
|:--|:--|
| `values.density` | about this number of values over the height of the window (15): more points appear when the view zooms in, down to every grid point |
| `values.step` | instead of the density, one row in `step` and one point in `step` along the rows (0: density). `--field[N].values.step 1` writes every point; above 20 000 points in the window the step is doubled until they fit, with a warning |
| `values.format` | format of the number (`%.1f`) |
| `values.scale`, `values.offset` | value written = scale × value + offset (`--field[N].values.offset -273.15` for °C); independent of `palette.scale` and `palette.offset` |
| `values.min`, `values.max` | only the values of this range are written, after scale and offset |
| `values.font.*` | size, colours and halo of the figures (chapter 6) |
| `values.collision.on` | hide a value that would overlap one written before (on by default) |
| `values.marker.on` | a marker at each point, the value above it; `marker.symbol` (a character of the font), `marker.size`, `marker.color` |
| `values.text.off` | markers only |

```sh
glgrib --field[0].path t850.grb --field[0].type CONTOUR \
       --field[0].values-{ --on --step 6 --offset -273.15 --marker.on --marker.color red }-
```

Missing points have neither value nor marker. A value hidden by a collision keeps its marker.
With `geometry.height.on`, the figures stay at the height of the sphere, drawn in front of the relief.

## Review mode

`glgrib FILE.fa`, `glgrib FILE.nc` (or `--review.path FILE`, for GRIB files too) shows the fields of a
file one at a time, with the preferences of `glGrib.db` (chapter 9): Page Up and Page Down move to the
next and previous field. For netCDF, the fields are all the levels and times of all the variables on a
regular lat/lon grid.

## Value under the cursor

In a window, T shows the latitude, longitude, grid index and value of the selected field under the
cursor (norm and direction for vector types, "missing" for a missing point). The shell command
`goto min` (or `max`) centres the view on the smallest (largest) value.

## See also

- [Option reference: fields](../reference/options.md#field)
- Galleries with command lines: [`SCALAR.md`](../../glgrib/SCALAR.md),
  [`CONTOUR.md`](../../glgrib/CONTOUR.md), [`ISOFILL.md`](../../glgrib/ISOFILL.md),
  [`VECTOR.md`](../../glgrib/VECTOR.md), [`STREAM.md`](../../glgrib/STREAM.md),
  [`PARTICLE.md`](../../glgrib/PARTICLE.md), [`VERTICAL.md`](../../glgrib/VERTICAL.md),
  [`DIFF.md`](../../glgrib/DIFF.md), [`HEIGHT.md`](../../glgrib/HEIGHT.md)
- Studies: `share/doc/fields`, `share/doc/loading`, `share/doc/scalar`, `share/doc/vector`,
  `share/doc/stream`, `share/doc/particles`, `share/doc/vertical`, `share/doc/isofill`,
  `share/doc/contour`
