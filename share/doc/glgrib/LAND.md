## Lines from a GeoJSON file: fronts and an area -- lines_geojson
![](samples/lines_geojson/TEST_0000.png)

```
    --lines[0]-{ --on --path share/glgrib/testdata/text/fronts.geojson 
    --selector type = 'cold' --color blue --width 4 }- --lines[1]-{ --on 
    --path share/glgrib/testdata/text/fronts.geojson --selector 
    type = 'warm' --color red --width 4 }- --lines[2]-{ --on --path 
    share/glgrib/testdata/text/fronts.geojson --selector type = 'occluded' 
    --color purple --width 4 }- --lines[3]-{ --on --path 
    share/glgrib/testdata/text/fronts.geojson --selector type = 'area' 
    --color black --width 2 }- --landscape.on --landscape.path  
    --landscape.color #f4f4f0 --landscape.scale 0.99 --coast.on 
    --coast.lines.color gray --render.width 1200 --render.height 800 
    --view.lon 0 --view.lat 47 --view.fov 10 
```
## Borders inside three countries (Natural Earth) -- borders_regions
![](samples/borders_regions/TEST_0000.png)

```
    --lines[0]-{ --on --path 
    share/glgrib/coastlines/naturalearth/ne_10m_admin_1_states_provinces_lines.shp 
    --selector adm0_a3 in ('FRA', 'DEU', 'GBR') --color orange }- 
    --lines[1]-{ --on --path 
    share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp 
    --color red --width 2 }- --view.lon 5 --view.lat 49 --view.fov 6 
    --scene.background white --coast.on --coast.lines.color black 
    --render.width 900 --render.height 700 
```
## Disputed borders in dashes, the others in plain lines -- borders_disputed
![](samples/borders_disputed/TEST_0000.png)

```
    --lines[0]-{ --on --path 
    share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp 
    --selector featurecla like 'International%' --color black }- 
    --lines[1]-{ --on --path 
    share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp 
    --selector featurecla not like 'International%' --color red --width 2 
    --dash.patterns X_ --dash.length 8 }- --view.lon 78 --view.lat 32 
    --view.fov 6 --scene.background white --coast.on --coast.lines.color 
    black --render.width 900 --render.height 700 
```
## Lines from a text file, cut to a box; stations from a table (CSV) -- lines_text
![](samples/lines_text/TEST_0000.png)

```
    --lines[0]-{ --on --path share/glgrib/testdata/text/areas.txt --color 
    red --width 3 --latmin 44 }- --geopoints[0]-{ --on --path 
    share/glgrib/testdata/text/stations.csv --val temperature --points-{ 
    --size.value 4 --scale 1.002 --shape.name circle --palette.name 
    cold_hot }- --text-{ --on --var station }- }- --landscape.on 
    --landscape.path  --landscape.color #f4f4f0 --landscape.scale 0.99 
    --coast.on --coast.lines.color gray --render.width 1200 
    --render.height 800 --view.lon 3 --view.lat 46.5 --view.fov 2.5 
```
## Display land surface -- land
![](samples/land/TEST_0000.png)

```
    --land.on 
```
## Display land surface (high resolution) -- land_high
![](samples/land_high/TEST_0000.png)

```
    --land.on --land.layers[0].path 
    share/glgrib/coastlines/shp/GSHHS_h_L1.shp --land.layers[1].path 
    share/glgrib/coastlines/shp/GSHHS_h_L2.shp --land.layers[2].path 
    share/glgrib/coastlines/shp/GSHHS_h_L3.shp --land.layers[3].path 
    share/glgrib/coastlines/shp/GSHHS_h_L5.shp --view.lon 7 --view.lat 60 
    --view.fov 2 
```
## Display land surface, rivers (high resolution) -- land_rivers
![](samples/land_rivers/TEST_0000.png)

```
    --land.on --land.layers[0].path 
    share/glgrib/coastlines/shp/GSHHS_h_L1.shp --land.layers[1].path 
    share/glgrib/coastlines/shp/GSHHS_h_L2.shp --land.layers[2].path 
    share/glgrib/coastlines/shp/GSHHS_h_L3.shp --land.layers[3].path 
    share/glgrib/coastlines/shp/GSHHS_h_L5.shp --view.lon 129.6 --view.lat 
    62.7 --view.fov 1.2 
```
## Display land surface (Natural Earth 10m) -- land_naturalearth
![](samples/land_naturalearth/TEST_0000.png)

```
    --land.on --land.layers[0].path 
    share/glgrib/coastlines/naturalearth/ne_10m_land.shp 
    --land.layers[1].off --land.layers[2].off --land.layers[3].off 
    --view.lat -90 --view.fov 12 
```
## Coastlines -- coastlines
![](samples/coastlines/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --land.on --landscape.color 
    white --rivers.on --rivers.lines.color blue --border.on 
    --border.lines.color red --coast.on --coast.lines.color black 
    --coast.lines.path share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b 
    --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp 
    --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp 
    --view.fov 5 --view.lat 44.5394 --view.lon 27.5924 --render.width 1200 
```
## Coastlines restricted to a lat/lon domain (France, with lakes) -- coast_domain
![](samples/coast_domain/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --grid.on --grid.color grey --coast.on --coast.lakes.on 
    --coast.lines.color black --coast.lines.lonmin -5 --coast.lines.lonmax 
    10 --coast.lines.latmin 41 --coast.lines.latmax 52 --view.lon 2.5 
    --view.lat 46.5 --view.fov 3.5 
```
## Coastlines of a shapefile in a lat/lon domain across 180 degrees -- coast_domain180
![](samples/coast_domain180/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --grid.on --grid.color grey --coast.on --coast.lines.color black 
    --coast.lines.format shapeline --coast.lines.path 
    share/glgrib/coastlines/shp/GSHHS_h_L1.shp --coast.lines.lonmin 165 
    --coast.lines.lonmax 185 --coast.lines.latmin -48 --coast.lines.latmax 
    -33 --view.lon 178 --view.lat -40 --view.fov 9 
```
## Coastlines and borders fitted to a Lambert field (AROME 2.5 km) -- coast_fit
![](samples/coast_fit/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/aro2.5/SURFTEMPERATURE.grb 
    --field[0].palette.name cold_hot --field[0].scale 1.001 --landscape.on 
    --landscape.scale 0.999 --landscape.color white --coast.on 
    --coast.lines.color black --coast.lines.path 
    share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_h.b --coast.lines.fit.on 
    --border.on --border.lines.color red --border.lines.fit.on --view.lon 
    2 --view.lat 46.7 --view.fov 6.5 --render.width 1200 
```
## Coasts, borders, rivers fitted to a lat/lon field, no margin -- coast_fit_latlon
![](samples/coast_fit_latlon/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 
    --field[0].palette.name cold_hot --field[0].scale 1.001 --landscape.on 
    --landscape.scale 0.999 --landscape.color white --coast.on 
    --coast.lines.color black --coast.lines.fit.on 
    --coast.lines.fit.margin 0 --border.on --border.lines.color red 
    --border.lines.fit.on --border.lines.fit.margin 0 --rivers.on 
    --rivers.lines.color blue --rivers.lines.fit.on 
    --rivers.lines.fit.margin 0 --view.lon 5 --view.lat 47 --view.fov 14 
    --render.width 1200 
```
## Coasts, borders, rivers, resolution auto : globe (l) -- coast_auto_globe
![](samples/coast_auto_globe/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --coast.on --coast.lines.color black --coast.lines.resolution auto 
    --border.on --border.lines.color red --border.lines.resolution auto 
    --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto 
    --view.lon 10 --view.lat 45 --view.fov 20 --render.width 1200 
```
## Coasts, borders, rivers, resolution auto : lat/lon, regional (i) -- coast_auto_latlon
![](samples/coast_auto_latlon/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --coast.on --coast.lines.color black --coast.lines.resolution auto 
    --border.on --border.lines.color red --border.lines.resolution auto 
    --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto 
    --view.projection LATLON --view.lon 12 --view.lat 43 --view.fov 2.5 
    --render.width 1200 
```
## Coasts, borders, rivers, resolution auto : local (f, view box) -- coast_auto_local
![](samples/coast_auto_local/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --coast.on --coast.lines.color black --coast.lines.resolution auto 
    --border.on --border.lines.color red --border.lines.resolution auto 
    --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto 
    --coast.lakes.on --view.lon -2.85 --view.lat 47.58 --view.fov 0.15 
    --render.width 1200 
```
## Departements, resolution auto : simplified copy (i) -- departements_auto
![](samples/departements_auto/TEST_0000.png)

```
    --landscape.on --landscape.scale 0.999 --landscape.color white 
    --departements.on --departements.lines.color blue 
    --departements.lines.resolution auto --coast.on --coast.lines.color 
    black --coast.lines.resolution auto --view.lon -1.5 --view.lat 47.8 
    --view.fov 3 --render.width 1200 
```
