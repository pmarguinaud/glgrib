# 4. Maps: coasts, borders, land, landscape, grid

![Line layers, filled land, and the two kinds of landscape images](../fig/maps.png)

## Line layers

Four layers of lines, and the lines of your own files (below), share the same options (`--LAYER.lines.*`):

| Layer | Default file | Format |
|:--|:--|:--|
| `--coast.on` | `coastlines/gshhg/GSHHS_bin/gshhs_h.b` (GSHHG coastlines, high resolution) | `gshhg` |
| `--border.on` | `coastlines/gshhg/WDBII_bin/wdb_borders_h.b` (WDBII borders) | `gshhg` |
| `--rivers.on` | `coastlines/gshhg/WDBII_bin/wdb_rivers_h.b` (WDBII rivers) | `gshhg` |
| `--departements.on` | `coastlines/departements/departements-20180101.shp` (French départements, OpenStreetMap) | `shapeline` |

`lines.path` takes another file, `lines.format` says whether it is a GSHHG binary file, a
shapefile (`shapeline`), a GeoJSON file or a text file. `lines.color`, `lines.width` (pixels; 0 is a thin line) and
`lines.dash.patterns` with `lines.dash.length` (as the dashes of contours, chapter 2) set the
drawing; `lines.scale` the radius (1.005: just above the fields).

What each layer keeps:

- **Coasts**: the outlines of land (GSHHG level 1); `--coast.lakes.on` adds the lakes and the
  islands in lakes (levels 2 to 4); `--coast.antarctica` takes the edge of the ice shelves
  (`ice_front`, the default), the grounding line, or nothing.
- **Borders**: `border.countries.on` (default), `border.regions.on` (states and provinces of a
  few countries), `border.sea.on` (maritime boundaries).
- **Rivers**: all the river classes of WDBII.
- **Shapefiles**: `lines.selector` is an SQL condition on the attributes of the `.dbf`, for
  instance `--departements.lines.selector "code_insee = 23 or code_insee = 19"`.

### Lines from your own files

`--lines[0]` to `--lines[9]` draw the lines of any file: fronts, tracks, the limits of a domain.
Their options are those of the layers above, without `lines.`:

```sh
glgrib --lines[0]-{ --on --path fronts.geojson --selector "type = 'cold'" --color blue --width 4 }- \
       --lines[1]-{ --on --path fronts.geojson --selector "type = 'warm'" --color red --width 4 }- \
       --lines[2]-{ --on --path domain.txt --color black --dash.patterns X_ }- --coast.on
```

`format` is `auto`: the extension of the file tells what it is.

| File | Extension | What is drawn |
|:--|:--|:--|
| `shapeline` | `.shp` | the shapes; `selector` uses the attributes of the `.dbf` |
| `geojson` | `.geojson`, `.json` | lines and outlines of polygons, in features, in collections (nested or not) or alone; `selector` is an SQL condition on the properties (those of a nested object are named `"a.b"`) |
| `gshhg` | `.b` | all the lines |
| `text` | any other | a longitude and a latitude on each line; an empty line, or a line starting with `>`, starts a new line; `#` starts a comment |

The columns of a text file are separated by blanks, commas, semicolons or tabs. If its first line
gives their names, longitudes and latitudes are found by name (`lon`, `latitude`, `x` ...), in any
order. Longitudes and latitudes are in degrees. Long segments of GeoJSON and text files are straight in longitude and latitude, as on a
lat/lon map.

![Lines of a GeoJSON file, with a selector for each colour](../../glgrib/samples/lines_geojson/TEST_0000.png)

### Borders inside countries, disputed borders

Two files of Natural Earth (scale 1:10 million) come with glgrib, in `coastlines/naturalearth`. They are
drawn with `--lines[N]`, and `selector` chooses the countries or the kind of border:

```sh
glgrib --lines[0]-{ --on --path coastlines/naturalearth/ne_10m_admin_1_states_provinces_lines.shp \
                    --selector "adm0_a3 in ('FRA', 'DEU', 'GBR')" --color orange }- \
       --lines[1]-{ --on --path coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp \
                    --color red --width 2 }- --coast.on
```

![Internal borders of three countries](../../glgrib/samples/borders_regions/TEST_0000.png)

| File | Attributes for `selector` |
|:--|:--|
| `ne_10m_admin_1_states_provinces_lines.shp`: borders inside countries | `adm0_a3` (country, three letters: `FRA`), `adm0_name` (`France`), `name_l` and `name_r` (region on each side), `featurecla` (kind) |
| `ne_10m_admin_0_boundary_lines_land.shp`: borders between countries | `adm0_a3_l` and `adm0_a3_r` (country on each side), `name`, `featurecla` (kind) |

- **Large regions**: the size of the units depends on the country (départements in France, Länder in
  Germany). For some countries, `featurecla = 'Admin-1 region boundary'` keeps the largest ones only:
  the regions of France, Spain and Italy. A country code which is not in the file draws nothing,
  without a message.
- **Disputed borders**: `featurecla` is `International boundary (verify)` for ordinary borders, and
  `Disputed (please verify)`, `Line of control (please verify)`, `Indefinite (please verify)` ... for the
  others. Two layers with opposite selectors give each its own style:

```sh
B=coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp
glgrib --lines[0]-{ --on --path $B --selector "featurecla like 'International%'" --color black }- \
       --lines[1]-{ --on --path $B --selector "featurecla not like 'International%'" --color red \
                    --width 2 --dash.patterns X_ --dash.length 8 }- --coast.on
```

Do not add `--border.on` there: it would draw the borders of WDBII, without this distinction, under the
dashes. The classes are those of Natural Earth, which shows the situation on the ground.

### Resolution

GSHHG and WDBII come in five resolutions, named by a letter in the file name: `c` (crude), `l`
(low), `i` (intermediate), `h` (high, the default) and `f` (full). `lines.resolution` chooses one
without writing the path: a letter takes that file; `auto` takes the coarsest file that keeps the
lines within a pixel of the full resolution, from the size of a pixel at the centre of the view:

| Size of a pixel | File |
|:--|:--|
| 25 km and more | `c` |
| 5 to 25 km | `l` |
| 1 to 5 km | `i` |
| 0.2 to 1 km | `h` |
| below 0.2 km | `f` |

The thresholds are multiplied by the width of wide lines (a line 3 pixels wide shows no more
detail than 3 pixels), and the resolution changes only when the size of a pixel goes 25 % past a
threshold, so that a small zoom does not read files back and forth. At `h` and `f`, only a box
around the view is read; it is kept while the view stays inside. The départements come in three
resolutions too (the original file is `f`, simplified copies are `i` and `h`).

`path` (the default) reads the file of `lines.path` as it is.

### Restricting the lines to a domain

`lines.latmin`, `latmax`, `lonmin`, `lonmax` keep the lines inside a box; `lonmin > lonmax`
crosses the 180° meridian. Lines are cut at the edge of the box. `lines.fit.on` takes the box of
the fields shown (the lat/lon box of their grids), widened by `lines.fit.margin` degrees (2 by
default): coastlines around a limited-area model, without the rest of the world. With `auto` at
`h` and `f`, only the part of that box inside the view is read.

## Land

`--land.on` fills the continents, from the GSHHG shapefiles: four layers,
`land.layers[0..3]`, by default the land (`GSHHS_c_L1.shp`, beige), lakes (`L2`, blue), islands in
lakes (`L3`) and Antarctica (`L5`), at crude resolution. Each layer has its `path`, `color`,
`scale` and `selector`; higher resolutions (`GSHHS_h_L1.shp`) give finer outlines and take longer
to triangulate. The polygons are triangulated once (constrained Delaunay triangulation,
algorithms, chapter 6) and subdivided so that long edges follow the sphere
(`subdivision.angle`, 1° by default).

## Landscape

`--landscape.on` drapes an image over the globe: by default a world image of 8000 × 4000 pixels
(`landscape/Whole_world_-_land_and_oceans_08000.jpg`); larger ones (12000 to 24000 pixels wide)
are in the same directory. `landscape.path` takes another image (JPEG, PNG or BMP):

- `landscape.projection LONLAT` (default): an image in plate carrée, covering
  `landscape.lonlat.position.*` (the whole world by default);
- `landscape.projection WEBMERCATOR`: an image made of the tiles of a Web Mercator map
  (OpenStreetMap, IGN Géoportail), named `WebMercator_LEVEL_ROW1_COL1_ROW2_COL2.*`: the zoom level
  and the first and last rows and columns of the tiles, from which glgrib places the image.

`landscape.color` with `landscape.uniform.on` (implied by `landscape.color`) draws a plain colour
instead, for instance a white or grey background under lines and fields. The landscape is drawn on
a mesh of `landscape.grid.number_of_latitudes` latitudes (500), or on the grid of a field
(`landscape.grid.path`); `landscape.geometry.height.*` raises it with an orography field, and
`landscape.flat.on` (P in a window) flattens it again. `landscape.scale` below 1 puts it under the
fields.

## Grid

`--grid.on` draws meridians and parallels: at multiples of `grid.dlon` and `grid.dlat` degrees,
or `grid.resolution` latitude bands (9 by default); one line in `grid.interval` is solid, the
others dashed. `grid.labels.on` writes the latitudes along the meridian `grid.labels.lon` and the
longitudes along the parallel `grid.labels.lat`, with `grid.labels.format` (`%+4.0f`) or N, S, W, E
(`grid.labels.nswe.on`). On plane projections, `--ticks.*` adds ticks and labels around the frame
(chapter 6).

## Outline of the map

`--outline.on` draws a line around the map, `outline.width` pixels wide (2), in the colour
`outline.color` (black: choose another one on a black window): the edge of the plane projections
(an ellipse for Mollweide, a fan for Lambert; the limits of `view.clip.dlat` and `view.clip.polar`
for the maps that have no end), or the horizon on the globe. It does not need the grid. The frame
of `--ticks.frame.on` follows the window, not the edge of the projection.

```sh
glgrib --field[0].path t850.grib --coast.on --view.projection MOLLWEIDE --view.lat 0 --view.fov 45 \
       --outline.on --outline.color white --outline.width 4
```

## See also

- [Option reference](../reference/options.md): [coast](../reference/options.md#coast),
  [border](../reference/options.md#border), [rivers](../reference/options.md#rivers),
  [départements](../reference/options.md#departements), [land](../reference/options.md#land),
  [landscape](../reference/options.md#landscape), [grid](../reference/options.md#grid),
  [outline](../reference/options.md#outline)
- Algorithms, [chapter 6](../algorithms/06-lines.md) (lines and land) and
  [chapter 10](../algorithms/10-landscape.md) (landscape)
- Galleries: [`LAND.md`](../../glgrib/LAND.md), [`LANDSCAPE.md`](../../glgrib/LANDSCAPE.md),
  [`GRID.md`](../../glgrib/GRID.md); studies: `share/doc/lines`, `share/doc/lines-resolution`,
  `share/doc/coast-domain`, `share/doc/lines-index`, `share/doc/landscape`, `share/doc/earcut`
- Data: [`share/glgrib/coastlines`](../../../glgrib/coastlines) (GSHHG 2.3.7, LGPL; Natural
  Earth, public domain; départements, ODbL)
