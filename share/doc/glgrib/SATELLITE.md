## Ensemble of cyclone tracks from a GeoJSON file, wind speed -- tracks_geojson
![](samples/tracks_geojson/TEST_0000.png)

```
    --geopoints[0]-{ --on --path share/glgrib/testdata/text/tracks.json 
    --val wind --track-{ --on --by track --order step }- --points-{ 
    --scale 1.002 --palette.name cold_hot }- }- --colorbar.on 
    --colorbar.font.color.foreground black --landscape.on --landscape.path 
     --landscape.color #f4f4f0 --landscape.scale 0.99 --coast.on 
    --coast.lines.color gray --render.width 1200 --render.height 800 
    --view.lon -50 --view.lat 28 --view.fov 8 
```
## Winds from a file of geopoints, barbs -- geopoints_text
![](samples/geopoints_text/TEST_0000.png)

```
    --geopoints[0]-{ --on --path share/glgrib/testdata/text/wind.geo 
    --points.scale 1.002 --wind-{ --on --length 45 --vector-{ --barb.on 
    --barb.color navy --arrow.color navy }- }- }- --landscape.on 
    --landscape.path  --landscape.color #f4f4f0 --landscape.scale 0.99 
    --coast.on --coast.lines.color gray --render.width 1200 
    --render.height 800 --view.lon 5 --view.lat 50 --view.fov 6 
```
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
## Observations: every report (coordinates from CF attributes) -- obsall
![](samples/obsall/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 
```
## Observations: reports within 10 minutes of a date -- obswindow
![](samples/obswindow/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 --geopoints[0].select.time.on 
    --geopoints[0].select.time.date 2023/02/26_06:00:00 
    --geopoints[0].select.time.window 600 
```
## Observations: quality control (flags 0 and 1 accepted, rejected hidden) -- obsqchide
![](samples/obsqchide/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 --geopoints[0].select.time.on 
    --geopoints[0].select.time.date 2023/02/26_06:00:00 
    --geopoints[0].select.time.closest.on --geopoints[0].qc.on 
    --geopoints[0].qc.values 0 1 --geopoints[0].qc.rejected.off 
```
## Observations: the quality flags -- obsqcflag
![](samples/obsqcflag/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature_flag --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 --geopoints[0].select.time.on 
    --geopoints[0].select.time.date 2023/02/26_06:00:00 
    --geopoints[0].select.time.closest.on 
```
## Observations: swath channel 8, points of 70 km (globe) -- obskmglobe
![](samples/obskmglobe/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val 
    brightnessTemperature --geopoints[0].points.palette.name cold_hot 
    --coast.on --colorbar.on --scene.title.on --render.width 1200 
    --geopoints[0].channel 8 --geopoints[0].points.size.km 70 --view.lon 0 
    --view.lat 45 --view.fov 15 
```
## Observations: swath channel 1, points of 70 km (polar stereographic) -- obskmpolar
![](samples/obskmpolar/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val 
    brightnessTemperature --geopoints[0].points.palette.name cold_hot 
    --coast.on --colorbar.on --scene.title.on --render.width 1200 
    --geopoints[0].channel 1 --geopoints[0].points.size.km 70 --view.lon 0 
    --view.lat 50 --view.fov 25 --view.projection POLAR_NORTH 
```
## Observations: ocean temperature at 200 m (times in hours) -- obsocean
![](samples/obsocean/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-ocean.nc 
    --geopoints[0].select.level.on --geopoints[0].select.level.tolerance 
    0.01 --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.window 43200 
    --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.km 150 --coast.on --colorbar.on 
    --scene.title.on --view.lon -25 --view.lat 45 --view.fov 8 
    --render.width 1200 --geopoints[0].val oceanographicWaterTemperature 
    --geopoints[0].select.level.value 200 
```
## Observations: sea surface salinity (level 0) -- obssalinity
![](samples/obssalinity/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-ocean.nc 
    --geopoints[0].select.level.on --geopoints[0].select.level.tolerance 
    0.01 --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.window 43200 
    --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.km 150 --coast.on --colorbar.on 
    --scene.title.on --view.lon -25 --view.lat 45 --view.fov 8 
    --render.width 1200 --geopoints[0].val salinity 
    --geopoints[0].select.level.value 0 
```
## Observations: wind barbs in knots (surface) -- obswindbarbs
![](samples/obswindbarbs/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].wind.on --geopoints[0].wind.knots.on 
    --geopoints[0].wind.vector.barb.on 
    --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 
    --geopoints[0].wind.vector.barb.circle.level 2.5 
    --geopoints[0].wind.vector.barb.color yellow --coast.on 
    --scene.title.on --view.lon 6 --view.lat 52 --view.fov 6 
    --render.width 1200 
```
## Observations: wind arrows and temperature at 250 hPa -- obswindarrows
![](samples/obswindarrows/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 1.2 --geopoints[0].select.level.on 
    --geopoints[0].select.level.value 25000 
    --geopoints[0].select.level.tolerance 0.01 --geopoints[0].wind.on 
    --geopoints[0].wind.length 40 --geopoints[0].wind.thin 0 --colorbar.on 
    --coast.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 
```
## Observations: temperature and wind barbs, thinned (lat/lon) -- obswindlatlon
![](samples/obswindlatlon/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].val airTemperature --geopoints[0].points.palette.name 
    cold_hot --geopoints[0].points.size.value 0.5 --geopoints[0].wind.on 
    --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.on 
    --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 
    --geopoints[0].wind.vector.barb.circle.level 2.5 
    --geopoints[0].wind.length 25 --geopoints[0].wind.thin 40 --coast.on 
    --scene.title.on --colorbar.on --view.lon 8 --view.lat 52 --view.fov 9 
    --view.projection LATLON --render.width 1200 
```
## Observations: wind arrows coloured by the speed -- obswindspeed
![](samples/obswindspeed/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].wind.on --scene.title.on 
    --scene.title.font.color.foreground black --colorbar.on 
    --colorbar.font.color.foreground black --view.lon 6 --view.lat 52 
    --view.fov 6 --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray 
    --render.width 1200 --render.height 800 --geopoints[0].wind.length 40 
    --geopoints[0].wind.vector.arrow.color #00000000 
    --geopoints[0].wind.vector.color.palette.name rainbow 
```
## Observations: dashed wind barbs coloured by the temperature -- obswindcolor
![](samples/obswindcolor/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].wind.on --scene.title.on 
    --scene.title.font.color.foreground black --colorbar.on 
    --colorbar.font.color.foreground black --view.lon 6 --view.lat 52 
    --view.fov 6 --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray 
    --render.width 1200 --render.height 800 --view.projection LATLON 
    --geopoints[0].wind.color.var airTemperature 
    --geopoints[0].wind.vector-{ --barb.on --barb.dash off_level 
    --origin.marker circle --color.palette.name rainbow }- 
```
## Observations: drifting radiosondes in 3D, temperature -- obstracksonde
![](samples/obstracksonde/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].height.on --geopoints[0].track.on 
    --geopoints[0].track.width 3 --landscape.on --colorbar.on --coast.on 
    --scene.title.on --view.lon 10 --view.lat 46 --view.fov 7 
    --render.width 1200 
```
## Observations: aircraft flights in 3D, temperature -- obstrackaircraft
![](samples/obstrackaircraft/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-aircraft.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].height.on --geopoints[0].track.on 
    --geopoints[0].track.by flight --geopoints[0].track.width 3 
    --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon 10 
    --view.lat 45 --view.fov 7 --render.width 1200 
```
## Observations: drifting buoys, tracks cut at gaps of 12 hours -- obstrackbuoy
![](samples/obstrackbuoy/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-buoy.nc --geopoints[0].val 
    seaSurfaceTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 0.5 --geopoints[0].track.on 
    --geopoints[0].track.gap 43200 --geopoints[0].track.points.on 
    --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon 
    -28 --view.lat 49 --view.fov 4 --render.width 1200 
```
## Observations: radio occultations in 3D, temperature -- obstrackgnssro
![](samples/obstrackgnssro/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-gnssro.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].height.on --geopoints[0].track.on 
    --geopoints[0].track.width 3 --geopoints[0].track.points.on 
    --geopoints[0].points.size.value 0.4 --landscape.on --colorbar.on 
    --coast.on --scene.title.on --view.lon 8 --view.lat 45 --view.fov 7 
    --render.width 1200 
```
## Observations: drift of the radiosondes (lat/lon) -- obstracklatlon
![](samples/obstracklatlon/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].track.on --geopoints[0].track.width 3 --colorbar.on 
    --coast.on --grid.on --scene.title.on --view.projection LATLON 
    --view.lon 10 --view.lat 51 --view.fov 7 --render.width 1200 
```
## Observations: aircraft winds at their height -- obsheightwind
![](samples/obsheightwind/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-aircraft.nc 
    --geopoints[0].height.on --geopoints[0].track.on 
    --geopoints[0].track.by flight --geopoints[0].track.width 1 
    --geopoints[0].wind.on --geopoints[0].wind.knots.on 
    --geopoints[0].wind.vector.barb.on 
    --geopoints[0].wind.vector.barb.color yellow 
    --geopoints[0].wind.length 25 --geopoints[0].wind.thin 30 
    --landscape.on --coast.on --scene.title.on --view.lon 10 --view.lat 40 
    --view.fov 4 --render.width 1200 
```
## Observations: report of a surface station (pick) -- obspick
![](samples/obspick/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.scale 1.002 --geopoints[0].select.time.on 
    --geopoints[0].select.time.date 2023/02/26_06:00:00 
    --geopoints[0].select.time.closest.on --geopoints[0].qc.on 
    --geopoints[0].qc.values 0 1 --geopoints[0].pick.on 
    --geopoints[0].pick.lat 48.8 --geopoints[0].pick.lon 2.3 
    --landscape.on --coast.on --colorbar.on --scene.title.on --view.lon 6 
    --view.lat 50 --view.fov 4 --render.width 1200 
```
## Observations: report of a level of a radiosonde at its height -- obspickheight
![](samples/obspickheight/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].height.on --geopoints[0].track.on 
    --geopoints[0].track.width 3 --geopoints[0].pick.on 
    --geopoints[0].pick.lat 47.3 --geopoints[0].pick.lon 10.4 
    --landscape.on --coast.on --colorbar.on --view.lon 12 --view.lat 44 
    --view.fov 3 --render.width 1200 
```
## Observations: report of a field of view (three channels) -- obspickchannel
![](samples/obspickchannel/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val 
    brightnessTemperature --geopoints[0].channel 5 
    --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.km 48 --geopoints[0].pick.on 
    --geopoints[0].pick.lat 46.9 --geopoints[0].pick.lon 4.7 --coast.on 
    --colorbar.on --scene.title.on --view.lon 5 --view.lat 47 --view.fov 6 
    --render.width 1200 
```
## Observations: surface temperature minus model (O-B) -- obsomb
![](samples/obsomb/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/geopoints/model-t2m.grib2 
    --field[0].type CONTOUR --field[0].contour.number 12 
    --field[0].palette.colors grey --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.scale 1.002 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].points.palette.name cold_hot --geopoints[0].omb.on 
    --geopoints[0].qc.on --geopoints[0].qc.values 0 1 
    --geopoints[0].pick.on --geopoints[0].pick.lat 48.8 
    --geopoints[0].pick.lon 2.3 --scene.select.field_rank -1 
    --landscape.on --coast.on --colorbar.on --scene.title.on --view.lon 10 
    --view.lat 50 --view.fov 6 --render.width 1200 
```
## Observations: temperature minus model at 500 hPa (soundings) -- obsomb500
![](samples/obsomb500/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/geopoints/model-t500.grib2 
    --field[0].type CONTOUR --field[0].palette.colors grey 
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.size.value 1.5 --geopoints[0].points.scale 1.002 
    --geopoints[0].select.level.on --geopoints[0].select.level.value 50000 
    --geopoints[0].select.level.tolerance 0.01 --geopoints[0].omb.on 
    --scene.select.field_rank -1 --landscape.on --coast.on --colorbar.on 
    --scene.title.on --view.lon 10 --view.lat 50 --view.fov 6 
    --render.width 1200 
```
## Observations: model at the observations over the model field -- obsombmodel
![](samples/obsombmodel/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/geopoints/model-t2m.grib2 
    --field[0].palette.name cold_hot --field[0].palette.min 262 
    --field[0].palette.max 294 --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val 
    airTemperature --geopoints[0].points.scale 1.002 
    --geopoints[0].select.time.on --geopoints[0].select.time.date 
    2023/02/26_06:00:00 --geopoints[0].select.time.closest.on 
    --geopoints[0].points.palette.name cold_hot 
    --geopoints[0].points.palette.min 262 
    --geopoints[0].points.palette.max 294 --geopoints[0].omb.on 
    --geopoints[0].omb.model.on --scene.select.field_rank -1 --coast.on 
    --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 
    6 --render.width 1200 
```
## Observations: station plots over the isobars of a model -- obsstation
![](samples/obsstation/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/geopoints/model-mslp.grib2 
    --field[0].scale 1.001 --field[0].type CONTOUR 
    --field[0].contour.levels 98400 98800 99200 99600 100000 100400 100800 
    101200 101600 102000 102400 102800 103200 --field[0].palette.colors 
    #4da6ff --scene.select.field_rank -1 --geopoints[0].on 
    --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc 
    --geopoints[0].station.on --geopoints[0].wind.on 
    --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on 
    --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 --landscape.on 
    --coast.on --scene.title.on --view.lon 5 --view.lat 55 --view.fov 2.2 
    --render.width 1200 
```
## Observations: station plots, thinned on a wide view -- obsstationthin
![](samples/obsstationthin/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/geopoints/model-mslp.grib2 
    --field[0].scale 1.001 --field[0].type CONTOUR 
    --field[0].contour.levels 98400 98800 99200 99600 100000 100400 100800 
    101200 101600 102000 102400 102800 103200 --field[0].palette.colors 
    #4da6ff --scene.select.field_rank -1 --geopoints[0].on 
    --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc 
    --geopoints[0].station.on --geopoints[0].wind.on 
    --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on 
    --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 --landscape.on 
    --coast.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 
    --render.width 1200 
```
## Observations: station plots on a plane projection (fog, haze, calm) -- obsstationlatlon
![](samples/obsstationlatlon/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on 
    --geopoints[0].wind.on --geopoints[0].wind.vector.barb.on 
    --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 
    --geopoints[0].wind.vector.barb.circle.level 2.5 --coast.on --grid.on 
    --scene.title.on --view.projection LATLON --view.lon 22 --view.lat 43 
    --view.fov 4 --render.width 1200 
```
## Observations: station plots, present weather as METAR text -- obsstationtext
![](samples/obsstationtext/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on 
    --geopoints[0].station.weather.symbols.off --geopoints[0].wind.on 
    --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on 
    --geopoints[0].wind.vector.barb.step 10 
    --geopoints[0].wind.vector.barb.pennant.step 50 
    --geopoints[0].wind.vector.barb.circle.level 2.5 --coast.on --grid.on 
    --scene.title.on --view.projection LATLON --view.lon 22 --view.lat 43 
    --view.fov 4 --render.width 1200 
```
## Observations: the present weather symbols, codes 0 to 99 -- obsstationsymbols
![](samples/obsstationsymbols/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-ww.nc --geopoints[0].station.on 
    --geopoints[0].station.thin 1 --geopoints[0].station.temperature.var 
    code --geopoints[0].station.temperature.color #ffd24d 
    --geopoints[0].station.dewpoint.var  
    --geopoints[0].station.pressure.var  
    --geopoints[0].station.visibility.var  --scene.title.on 
    --view.projection LATLON --view.lon 11.6 --view.lat 41 --view.fov 4.2 
    --render.width 1200 --render.height 1000 
```
## Observations: circles with an outline, the temperature beside -- obsshapes
![](samples/obsshapes/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].val 
    airTemperature --geopoints[0].points-{ --scale 1.002 --size.value 1.2 
    --shape.name circle --shape.outline.on --shape.outline.color black 
    --palette.name cold_hot }- --geopoints[0].text-{ --on --format %.0f 
    --offset -273.15 --font-{ --color.foreground black --color.background 
    #00000000 --halo.width 0 }- }- --colorbar.on --landscape.on 
    --landscape.path  --landscape.color #d8d8c8 --coast.on 
    --coast.lines.color #404040 --view.lat 45 --view.lon 12 --view.fov 6 
    --render.width 1000 --render.height 800 
```
## Observations: symbols from a code (weather), station names below -- obssymbols
![](samples/obssymbols/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].symbol-{ 
    --on --name ww --var presentWeather --font-{ --bitmap.scale 0.04 
    --color.foreground darkblue --color.background #00000000 --halo.width 
    0 }- }- --geopoints[0].text-{ --on --var station --position bottom 
    --font-{ --color.foreground black --color.background #00000000 
    --halo.width 0 }- }- --landscape.on --landscape.path  
    --landscape.color #d8d8c8 --coast.on --coast.lines.color #404040 
    --view.projection LATLON --view.lat 45 --view.lon 12 --view.fov 6 
    --render.width 1000 --render.height 800 
```
## Observations: one cloud symbol for every observation (CM_6) -- obssymbolname
![](samples/obssymbolname/TEST_0000.png)

```
    --geopoints[0].on --geopoints[0].path 
    share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].symbol-{ 
    --on --name CM_6 --font-{ --bitmap.scale 0.04 --color.foreground 
    darkgreen --color.background #00000000 --halo.width 0 }- }- 
    --landscape.on --landscape.path  --landscape.color #d8d8c8 --coast.on 
    --coast.lines.color #404040 --view.lat 45 --view.lon 12 --view.fov 6 
    --render.width 1000 --render.height 800 
```
## Cities drawn as stars -- cities_shape
![](samples/cities_shape/TEST_0000.png)

```
    --cities.on --cities.points-{ --scale 1.002 --size.value 1.2 --color 
    red --shape.name star --shape.outline.on --shape.outline.width 1 }- 
    --landscape.on --landscape.path  --landscape.color #d8d8c8 --coast.on 
    --coast.lines.color #404040 --view.lat 46 --view.lon 8 --view.fov 8 
    --render.width 1000 --render.height 800 
```
