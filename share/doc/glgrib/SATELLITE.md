## SSMI satellite data -- ssmigeopoints
![](samples/ssmigeopoints/TEST_0000.png)

```
    --geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc 
    --geopoints[0].on --geopoints[0].points.scale 1.005 
    --geopoints[0].points.palette.name cold_hot --landscape.on 
    --geopoints[0].points.size.value 0.5 --grid.on --grid.color black 
    --coast.on --coast.lines.color black --colorbar.on 
    --geopoints[0].points.palette.min 200 
    --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 
    --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200 
    --view.lat -32.736 --view.lon 41.909 
```
## SSMI satellite data (polar projection) -- ssmigeopointspolar
![](samples/ssmigeopointspolar/TEST_0000.png)

```
    --geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc 
    --geopoints[0].on --geopoints[0].points.palette.name cold_hot 
    --landscape.on --geopoints[0].points.size.value 0.5 --grid.on 
    --grid.color black --coast.on --coast.lines.color black --colorbar.on 
    --geopoints[0].points.palette.min 200 
    --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 
    --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200 
    --view.lat 62.577 --view.lon 71.4523 --view.projection POLAR_NORTH 
    --view.fov 43.5 
```
## SSMI satellite data (lat/lon) -- ssmigeopointlatlon
![](samples/ssmigeopointlatlon/TEST_0000.png)

```
    --geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc 
    --geopoints[0].on --geopoints[0].points.palette.name cold_hot 
    --landscape.on --geopoints[0].points.size.value 0.5 --grid.on 
    --grid.color black --coast.on --coast.lines.color black --colorbar.on 
    --geopoints[0].points.palette.min 200 
    --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 
    --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200 
    --view.fov 36.5 --view.lat 5.04296 --view.lon -9.39295 
    --view.projection LATLON --view.clip.xmin 0.15 
```
## Observations: report closest to a date, quality control (rejected in grey) -- obsqc
![](samples/obsqc/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].select.time.on 
    --geopoints[0].select.time.date 2023/02/26_06:00:00 
    --geopoints[0].select.time.closest.on --geopoints[0].qc.on 
    --geopoints[0].qc.values 0 --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 
```
## Observations: soundings, one pressure level -- obslevel
![](samples/obslevel/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val 
    airTemperature --geopoints[0].select.level.on 
    --geopoints[0].select.level.value 50000 
    --geopoints[0].select.level.tolerance 0.01 
    --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 1.5 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 
```
## Observations: one channel of a swath, points of 70 km (lat/lon) -- obschannelkm
![](samples/obschannelkm/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val 
    brightnessTemperature --geopoints[0].channel 5 
    --geopoints[0].points.size.km 70 --geopoints[0].points.palette.name 
    cold_hot --coast.on --colorbar.on --scene.title.on --view.lon -5 
    --view.lat 40 --view.fov 10 --view.projection LATLON --render.width 
    1200 
```
