## Display contour field using Mercator projection -- mercator
![](samples/mercator/TEST_0000.png)

```
    --field[0].diff.on --field[0].user_pref.off --field[0].type CONTOUR 
    --field[0].path 
    share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 
    share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 
    --field[0].scale 1.01 --view.projection MERCATOR --landscape.on 
    --view.fov 67.2 
```
## Display contour field using different origin -- mercator_origin
![](samples/mercator_origin/TEST_0000.png)

```
    --field[0].path 
    ./share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --view.projection MERCATOR 
    --view.transformation PERSPECTIVE --view.lon 0 --view.lat -45 
    --view.roll 0 --view.pitch 0 --view.yaw 0 --view.fov 67.2 
    --view.distance 6 --view.center.on --view.clip --view.clip.on 
    --view.clip.dlat 5 --view.clip.xmin 0 --view.clip.xmax 1 
    --view.clip.ymin 0 --view.clip.ymax 1 --view.zoom --view.zoom.off 
    --view.zoom.lon 2 --view.zoom.lat 46.7 --view.zoom.stretch 0.5 
    --view.trans.on --view.trans.matrix 0.707106781186548 0 
    0.707106781186548 0 1 0 -0.707106781186548 0 0.707106781186548 
```
## Display contour field using different origin -- polar_origin
![](samples/polar_origin/TEST_0000.png)

```
    --field[0].path 
    ./share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --render.height 800 --view.projection POLAR_NORTH 
    --view.transformation PERSPECTIVE --view.lon -73.4742 --view.lat 
    43.9614 --view.roll 0 --view.pitch 0 --view.yaw -2 --view.fov 40 
    --view.distance 6 --view.center.on --view.clip --view.clip.on 
    --view.clip.dlat 5 --view.clip.xmin 0 --view.clip.xmax 1 
    --view.clip.ymin 0 --view.clip.ymax 1 --view.zoom --view.zoom.off 
    --view.zoom.lon 2 --view.zoom.lat 46.7 --view.zoom.stretch 0.5 
    --view.trans.on --view.trans.matrix 0.707106781186548 0 
    0.707106781186548 0 1 0 -0.707106781186548 0 0.707106781186548 
```
## Polar stereographic projection, south pole -- polar_south
![](samples/polar_south/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --view.projection POLAR_SOUTH 
    --view.lat -90 --view.lon 0 --view.fov 20 
```
## Mollweide projection -- mollweide
![](samples/mollweide/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --view.projection MOLLWEIDE --view.fov 45 
```
## Robinson projection, wind, centred on 150E -- robinson
![](samples/robinson/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/uv200.grib%paramId=131 
    share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR 
    --field[0].palette.name cold_hot --field[0].vector.arrow.color black 
    --coast.on --coast.lines.color black --grid.on --render.width 1200 
    --view.projection ROBINSON --view.lon 150 --view.fov 45 
```
## Robinson projection, edge of the map, fixed central meridian, roll -- robinson_edge
![](samples/robinson_edge/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --view.projection ROBINSON --view.meridian.on --view.meridian.lon 0 
    --view.lon 175 --view.lat 65 --view.roll 20 --view.fov 15 
```
## Collignon projection -- collignon
![](samples/collignon/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --view.projection COLLIGNON --view.lat 0 --view.fov 62 
```
## Bonne projection, isofill -- bonne
![](samples/bonne/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --field[0].type ISOFILL --field[0].palette.name cold_hot 
    --view.projection BONNE --view.parallels.on --view.parallels.lat1 60 
    --view.lat 10 --view.fov 60 
```
## Lambert conformal conic projection, two standard parallels -- lambertconic
![](samples/lambertconic/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --field[0].type CONTOUR --field[0].palette.name cold_hot 
    --landscape.on --view.projection LAMBERT --view.parallels.on 
    --view.parallels.lat1 43 --view.parallels.lat2 62 --view.lon 10 
    --view.lat 50 --view.fov 20 
```
## Lambert conformal conic projection, pole and cut -- lambertconic_pole
![](samples/lambertconic_pole/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on 
    --coast.on --coast.lines.color black --render.width 1200 
    --view.projection LAMBERT --view.meridian.on --view.meridian.lon 10 
    --view.parallels.on --view.parallels.lat1 -30 --view.parallels.lat2 
    -60 --view.lon 160 --view.lat -80 --view.fov 30 
```
## Lambert azimuthal equal area projection (EPSG:3035), cities -- lambertazimuthal
![](samples/lambertazimuthal/TEST_0000.png)

```
    --landscape.on --grid.on --coast.on --cities.on 
    --cities.points.size.value 0.2 --cities.labels.on 
    --cities.labels.population_min 2000000 --view.projection 
    LAMBERT_AZIMUTHAL --view.parallels.on --view.parallels.lat1 52 
    --view.lon 10 --view.lat 52 --view.fov 8 --render.width 1200 
```
## Outline of the map, Mollweide projection -- outline_mollweide
![](samples/outline_mollweide/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name 
    cold_hot --coast.on --coast.lines.color black --grid.on --grid.color 
    gray --outline.on --outline.color yellow --outline.width 4 
    --view.projection MOLLWEIDE --view.lat 0 --view.lon 0 --view.fov 45 
    --render.width 1200 --render.height 600 
```
## Outline of the globe -- outline_globe
![](samples/outline_globe/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name 
    cold_hot --coast.on --coast.lines.color black --outline.on 
    --outline.color yellow --outline.width 4 --view.lat 40 --view.lon 0 
    --render.width 800 --render.height 800 
```
## Labels on the limits of the passes, 90 degrees from the centre -- labels_limit
![](samples/labels_limit/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/glob025/pl_500_t.grib2 
    --field[0].palette.name cold_hot --grid.on --grid.dlon 30 --grid.dlat 
    30 --grid.color gray --grid.labels-{ --on --lon 90 --lat 15 
    --font.color.foreground black }- --view.projection ROBINSON --view.lat 
    0 --view.lon 0 --view.fov 45 --render.width 1200 
```
## Values at grid points, Mollweide projection -- gridvalues_mollweide
![](samples/gridvalues_mollweide/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb 
    --field[0].palette.name cold_hot --field[0].values-{ --on --format 
    %.0f --font.color.foreground black }- --coast.on --coast.lines.color 
    gray --render.width 1200 --view.projection MOLLWEIDE --view.fov 45 
```
