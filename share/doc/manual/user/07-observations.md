# 7. Observations (geo-points)

glgrib draws scattered data (observations, satellite footprints, any list of points) from
netCDF or text files: `--geopoints[0]` to `--geopoints[N]`, drawn above the fields. BUFR files are
converted first with `glgrib-bufr2nc`.

![Observations from the test files of `share/glgrib/testdata/geopoints` (reference images of the
`obs*` tests)](../fig/observations.jpg)

## From BUFR to netCDF

```sh
glgrib-bufr2nc -o synop.nc synop.bufr                 # preset from the data category of the first message
glgrib-bufr2nc -p temp -o temp.nc temp*.bufr          # soundings, one observation per level
glgrib-bufr2nc -p point -k airTemperature -k t2=#2#airTemperature -o t.nc obs.bufr
```

`glgrib-bufr2nc` decodes BUFR with ecCodes, in parallel (`-j` processes), and writes one netCDF
variable per key: a CF file with one dimension `obs`, the variables `time`, `lat`, `lon`,
`station` (WMO numbers, ship or buoy identifier, aircraft registration) and the vertical coordinate
`z` when the preset has them, and the values with their units, CF standard names and missing
values (`_FillValue`); radiances have a second dimension, `channel`. Presets choose the keys for each kind of
data (`--list-presets`):

| Preset | Data | Main keys |
|:--|:--|:--|
| `surface` | SYNOP, ships, buoys | temperature, dew point, pressure, wind, visibility, clouds, weather |
| `temp` | soundings | temperature, dew point, wind, geopotential, on pressure levels |
| `aircraft` | AIREP, AMDAR, ACARS | temperature, wind, at flight level |
| `amv` | atmospheric motion vectors | wind, at pressure |
| `scatterometer` | ASCAT ... | 10 m wind, soil moisture |
| `gpsro` | GPS radio occultations | refractivity at each height |
| `radiance` | microwave and infrared sounders | brightness temperature per channel |
| `ocean`, `waves`, `gnss` | ocean profiles, wave reports, ground-based GNSS | |
| `point` | any | only the keys given with `-k` |

`-k NAME=KEY` adds a key (with a rank, `#2#windSpeed`, for repeated ones), `-a ATTR` the
attribute `KEY->ATTR` (quality information, as `X_ATTR`, named in the `ancillary_variables` of `X`: `-a percentConfidence`), `-c N` keeps one data category.
Local BUFR tables (Météo-France) are read with `-D DIR`; `glgrib-bufrdc2eccodes` converts BUFRDC
tables (`B`, `C`, `D` files) into ecCodes definitions for that.

Any netCDF file with latitude and longitude variables can be drawn: glgrib finds them by their
`standard_name` (`latitude`, `longitude`), or takes the variables named in `--geopoints[N].lat`
and `.lon`.

## Text files

Text files are read directly (`--geopoints[N].path`); glgrib recognises them by their content, and
all the options of this chapter apply to them.

| File | Variables |
|:--|:--|
| Geopoints of Metview and Magics (`#GEO`) | `latitude`, `longitude`, `level`, `time` (from the date and the time) and `value`, drawn when `val` is not given; for the wind formats (`XY_VECTOR`, `POLAR_VECTOR`), `windSpeed` and `windDirection`, which `wind.on` takes by default; for `NCOLS`, the names of `#COLUMNS` (`stnid` becomes `station`) |
| Table (CSV) | one for each column, separated by commas, semicolons, tabs or blanks; the first line gives the names, otherwise they are `c1`, `c2` ... |
| GeoJSON | the points; one variable for each property, and `track`, the rank of the collection of the point when collections are nested (the members of an ensemble) |
| JSON | a list of objects, alone or in an object (`{"obs": [...]}`), with one variable for each member; those of a nested object are named `a.b` |

Longitudes and latitudes are found by name (`longitude`, `lon`, `lng`, `x`; `latitude`, `lat`,
`y`), or given by `--geopoints[N].lon` and `.lat`. Columns of dates such as
`2026-12-30T06:00:00Z` become times (UTC without a time zone). Empty values, `NA`, `null` and `NaN` are missing.
Numbers of five digits or more starting with 0 (`07149`) remain strings. Geopoints with `#PROJECTION`
are refused.

```sh
glgrib --geopoints[0]-{ --on --path stations.csv --val temperature --text.on --text.var station }- --coast.on
glgrib --geopoints[0]-{ --on --path table.csv --lat c1 --lon c2 --val c3 }- --coast.on
glgrib --geopoints[0]-{ --on --path tracks.json --val wind --track.on --track.by track \
       --track.order step --points.scale 1.002 }- --coast.on --colorbar.on
```

![Tracks of an ensemble, read from a GeoJSON file](../../glgrib/samples/tracks_geojson/TEST_0000.png)

## Values

```sh
glgrib --geopoints[0]-{ --on --path obs-surface.nc --val airTemperature \
       --points.palette.name cold_hot }- --coast.on --colorbar.on
```

`val` is the variable drawn; each point takes its colour from the palette (`points.palette.*`,
chapter 3), or `points.color` without `val`. Points have a size in pixels
(`points.size.value`) or a diameter in km (`points.size.km`: satellite footprints keep their size
when zooming). A variable with a second dimension (channels of a radiance) needs
`--geopoints[N].channel C`, a value of its coordinate variable. Missing values are not drawn.

## Selecting observations

| Options | Keeps |
|:--|:--|
| `select.time.on`, `select.time.date`, `select.time.window` | the observations within `window` seconds of `date` (1800) |
| `select.time.closest.on` | for each station, only those closest to the date |
| `select.level.on`, `select.level.value`, `select.level.tolerance` | one level of the vertical coordinate (a relative tolerance: 0.05 by default) |
| `qc.on`, `qc.values` | the observations whose quality variable (`qc.var`, by default the first ancillary variable of `val`) has an accepted value; the others are drawn in grey (`qc.rejected.color`), or hidden with `qc.rejected.off` |

## Winds, heights and tracks

- `wind.on` draws the wind at each observation, from `wind.direction` and `wind.speed`, as arrows
  or barbs (`wind.vector.barb.on`; `wind.knots.on` converts m/s to knots), `wind.length` pixels
  long; `wind.thin` keeps winds at least that many pixels apart.
- The colour `#00000000` for `wind.vector.arrow.color` or `wind.vector.barb.color` gives each
  wind the colour of its speed in the palette `wind.vector.color.palette`; `wind.color.var` takes
  the colours from another variable of the file. The colour bar shows this palette when the
  observations have no coloured points (`val`).
- `wind.vector.barb.dash` and `wind.vector.origin.marker` give dashed barbs and a circle or a dot
  at the observation, as for the wind fields (chapter 2). To compare two times or two levels,
  draw two sets of observations, the second one dashed.
- The widths, the filled pennants, the centred arrows and the circles of calm of the wind fields
  (chapter 2) are also options of `wind.vector`.
- `height.on` draws the observations at their height: the vertical coordinate (a pressure
  becomes a height of the standard atmosphere), or `height.var`, exaggerated `height.scale` times.
- `track.on` joins the observations of each `track.by` (a station, a flight) in the order of
  `track.order` (time): radiosondes drifting up, aircraft, buoys; `track.gap` breaks a track
  where the order jumps by more than that.
- `time.on` makes the observations appear with time, `time.rate` more at each frame.

## Shapes, symbols and texts

The points are squares; `points.shape.name` chooses another shape: `circle`, `triangle`,
`triangle_down`, `diamond`, `star`, `hexagram`, `plus`, `cross` or `asterisk`.
`points.shape.outline.on` adds an outline (`outline.width` in pixels, `outline.color`);
`points.shape.fill.off` leaves only the outline. The points of cities take the same options
(`--cities.points.shape.name`). On the globe, give `points.scale` a value just above 1 (1.002): at 1,
the ground hides parts of the points.

`symbol.on` draws a meteorological symbol instead of each point. Its name is a table and a code, as
in Magics:

| Table | Codes | Symbols |
|:--|:--|:--|
| `ww` | 4 to 99, 104 to 199 | present weather (WMO code tables 4677 and 4680); a few codes have no symbol |
| `CL`, `CM`, `CH` | 1 to 9 | low, medium and high clouds |
| `N` | 0 to 9 | cloud cover in octas (9: sky obscured) |
| `a` | 0 to 8 | characteristic of the pressure tendency |

`symbol.name CM_6` draws the same symbol everywhere; `symbol.name ww` with
`symbol.var presentWeather` takes the code of each observation from a variable. `symbol.font.*` sets the size
and the colour.

`text.on` writes a text beside each point or symbol (`text.position`: `right`, `left`, `top`,
`bottom` or `centre`): the variable `text.var` (strings or numbers), else the texts of `text.list` (one for all, or one for each
observation of the file), else `val`. Numbers follow `text.format`, `text.scale` and `text.offset`.
Texts which overlap a text already written are hidden, unless `text.collision.off`.

```sh
glgrib --geopoints[0]-{ --on --path obs-synop.nc --val airTemperature --points.shape.name circle \
       --text.on --text.format %.0f --text.offset -273.15 }- --coast.on
glgrib --geopoints[0]-{ --on --path obs-synop.nc --symbol.on --symbol.name ww \
       --symbol.var presentWeather --text.on --text.var station --text.position bottom }- --coast.on
```

## Station plots

`station.on` draws the classic plot at each station: a circle filled by the cloud cover, the wind
barb from it, the temperature (upper left), dew point (lower left), present weather (left, as WMO
symbols, or as in METAR reports with `station.weather.symbols.off`), pressure (upper right, last
three digits of tenths of hPa), tendency with its symbol (right) and visibility (lower right).
Each element has its variable (`station.temperature.var` ...; empty to leave it out) and colour;
`station.thin` keeps stations that many pixels apart. The weather symbols are a font made from
the MetPy symbols (CC BY 4.0).

## Observation minus model

`omb.on` draws, at each observation, `val` minus the field `--field[omb.field]`, interpolated at
the observation (in the triangle of the grid); `omb.scale` and `omb.offset` convert the field to
the units of the observation; `omb.window` drops observations too far in time from the validity
of the field. `omb.model.on` draws the model value instead of the difference.

## Inspecting an observation

`pick.on` writes the report of the observation nearest `pick.lat`, `pick.lon` (all its variables,
with the model value and O − B when `omb.on` is set) and marks it. In a window, select the
observations instead of a field (`--scene.select.field_rank -1`) and press T: the observation
under the cursor is reported.

## See also

- [Option reference: observations](../reference/options.md#geopoints)
- `glgrib-bufr2nc --pod` (its manual); gallery: [`SATELLITE.md`](../../glgrib/SATELLITE.md);
  studies: `share/doc/bufr`, `share/doc/geopoints`
