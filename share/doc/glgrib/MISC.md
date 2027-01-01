## Cities -- cities
![](samples/cities/TEST_0000.png)

```
    --landscape.on --cities.on --cities.points.scale 1.01 
    --cities.points.size.value 1 --cities.points.size.variable.on 
    --view.lat 46.7 --view.lon 2 --view.fov 2 --cities.points.size.value 2 
    --cities.labels.on --cities.labels.font.color.foreground red 
    --cities.labels.font.bitmap.scale 0.025 
```
## Enable debug mode -- debug
![](samples/debug/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --render.debug.on 
```
## Colorbar -- colorbar
![](samples/colorbar/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --colorbar.on --colorbar.font.color.foreground green --render.width 
    1000 
```
## Display French departements -- departements
![](samples/departements/TEST_0000.png)

```
    --departements.on --departements.lines.color blue 
    --departements.lines.selector 
    code_insee = 23 or code_insee = 19 or code_insee = 87 --view.lon 2 
    --view.lat 46.7 --view.fov 5 --coast.on 
```
## Test FA format, display sea fraction -- fa
![](samples/fa/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/fa/PGD.t479.fa%SFX.FRAC_SEA 
    --field[0].scale 1.03 
```
## Image on top of cloud fields -- image
![](samples/image/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --scene.image.on --scene.image.path share/glgrib/testdata/image/B.bmp 
    --scene.image.x0 0. --scene.image.y0 0. --scene.image.x1 0.1 
    --scene.image.y1 0.1 
```
## Interpolate field over time -- interpolation
![](samples/interpolation/TEST.png)

```
    --field[0].path share/glgrib/testdata/interp/01.grb 
    share/glgrib/testdata/interp/36.grb --field[0].scale 1.03 
    --field[0].palette.name cold_hot --view.lon 2 --view.lat 46.7 
    --view.fov 5 --scene.interpolation.on --scene.interpolation.frames 71 
    --render.width 1000 --render.height 1000 
    --scene.date.font.bitmap.scale 0.03 --scene.date.font.color.foreground 
    red --scene.date.on --coast.on --grid.on --render.offscreen.on 
    --render.offscreen.frames 72 
```
## Display mapscale -- mapscale
![](samples/mapscale/TEST_0000.png)

```
    --landscape.on --mapscale.on 
```
## Display field with missing values -- missingvalue
![](samples/missingvalue/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --coast.on 
    --grid.on --field[0].user_pref.off 
```
## Display field with keeping field values in RAM -- novalue
![](samples/novalue/TEST_0000.png)

```
    --landscape.on --landscape.grid.path share/glgrib/testdata/t1798/Z.grb 
    --field[0].path share/glgrib/testdata/t1798/SURFNEBUL.BASSE.grb 
    --field[0].scale 1.03 --field[0].palette.name cloud_auto 
    --field[0].no_value_pointer.on 
```
## Display field in offscreen mode -- offscreen
![](samples/offscreen/TEST.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --render.offscreen.on 
    --render.offscreen.frames 36 --scene.light.rotate.on --scene.light.on 
    --field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb 
    --field[0].scale 1.03 --field[0].palette.name cloud_auto 
    --scene.light.rotate.rate 10 
```
## Display field with options in file -- optionsfile
![](samples/optionsfile/TEST_0000.png)

```
    --{share/glgrib/testdata/options.list} 
```
## Select field from GRIB file -- select_grib
![](samples/select_grib/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb%parameterCategory=6,year=2019 
    --field[0].scale 1.03 
```
## Low-res ARPEGE resolution -- small
![](samples/small/TEST_0000.png)

```
    --landscape.on --landscape.grid.path share/glgrib/testdata/t49/Z.grb 
    --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/t49/SFX.CLAY.grb --coast.on --grid.on 
    --field[0].user_pref.off 
```
## Test travelling option -- travelling
![](samples/travelling/TEST.png)

```
    --scene.travelling.on --scene.travelling.frames 71 
    --scene.travelling.pos1.lon 0 --scene.travelling.pos1.lat 0 
    --scene.travelling.pos1.fov 30 --scene.travelling.pos2.lon 90 
    --scene.travelling.pos2.lat 45 --scene.travelling.pos2.fov 10 
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --render.offscreen.on --render.offscreen.frames 72 
```
## Light at the position of the sun on a date -- lightdate
![](samples/lightdate/TEST_0000.png)

```
    --landscape.on --scene.light.on --scene.light.date 2024/11/03_12:00:00 
    --coast.on --grid.on --view.lat 20 
```
## Light at the position of the sun on the date of the field -- lightgrib
![](samples/lightgrib/TEST.png)

```
    --landscape.on --field[0].path share/glgrib/testdata/interp/01.grb 
    share/glgrib/testdata/interp/36.grb --field[0].scale 1.01 
    --field[0].palette.name cold_hot --scene.light.on 
    --scene.light.date_from_grib.on --scene.date.on 
    --scene.interpolation.on --scene.interpolation.frames 4 
    --render.offscreen.on --render.offscreen.frames 5 --view.lon 2 
    --view.lat 46.7 --view.fov 12 --coast.on 
```
## View centred where the local solar time is 9 h -- lonathour
![](samples/lonathour/TEST_0000.png)

```
    --landscape.on --field[0].path share/glgrib/testdata/interp/36.grb 
    --field[0].scale 1.01 --field[0].palette.name cold_hot 
    --scene.light.on --scene.light.date_from_grib.on --scene.lon_at_hour 9 
    --scene.date.on --coast.on 
```
## Zoom with Schmidt transform -- zoomschmidt1
![](samples/zoomschmidt1/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb 
    --view.zoom.on --coast.on --coast.lines.color black --view.lon 2 
    --view.lat 46.7 --view.zoom.stretch 0.2 --grid.off 
```
## Check of the triangles, reduced Gaussian grid with triangle strips -- geometry_check
![](samples/geometry_check/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t49/Z.grb 
    --field[0].geometry.check.on --field[0].palette.name topo 
```
## Earth rotation, 2 frames -- rotate_earth
![](samples/rotate_earth/TEST.png)

```
    --landscape.on --grid.on --coast.on --scene.rotate_earth.on 
    --scene.rotate_earth.rate 45 --render.offscreen.on 
    --render.offscreen.frames 2 
```
## Offscreen file names with the field name and the date -- offscreen_format
![](samples/offscreen_format/TEST_0000_SURFNEBUL.TOTALE_20190103_120000.png)

```
    --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 
    1.03 --landscape.on --render.offscreen.on --render.offscreen.format 
    TEST_%N_%F_%D.png 
```
## Review: one frame per field of a file -- review
![](samples/review/TEST.png)

```
    --review.on --review.path share/glgrib/testdata/uv200.grib 
    --field[0].scale 1.01 --landscape.on 
```
## Review of a netCDF file: one frame per variable and level -- netcdfreview
![](samples/netcdfreview/TEST_0000.png)

```
    --review.on --review.path share/glgrib/testdata/netcdf/europe.nc 
    --view.lon 5 --view.lat 50 --view.fov 9 --coast.on --render.width 600 
    --render.height 400 
```
## Style of the parameter: palette of the 2 m temperature -- style_palette
![](samples/style_palette/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/2m_temperature.grib 
    --landscape.on --coast.on --colorbar.on --colorbar.format %g 
    --view.lon 5 --view.lat 45 --render.width 800 --render.height 800 
```
## Whole styles: z500 every 4 dam above rain in 24 h, in mm -- style_whole
![](samples/style_whole/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/total_precipitation.grib 
    --field[0].style.on --field[1].path share/glgrib/testdata/z500.grb 
    --field[1].style.on --field[1].scale 1.003 --scene.select.field_rank 0 
    --landscape.on --coast.on --colorbar.on --colorbar.format %g 
    --view.lon 5 --view.lat 45 --render.width 800 --render.height 800 
```
## Style of the wind, chosen by its name -- style_name
![](samples/style_name/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/uv200.grib 
    share/glgrib/testdata/uv200.grib%shortName=v --field[0].type STREAM 
    --field[0].style.name wind_middle --landscape.on --coast.on 
    --colorbar.on --colorbar.format %g --view.lon 5 --view.lat 45 
    --render.width 800 --render.height 800 
```
## Whole style of the cloud cover, whose file does not give the units -- style_nounits
![](samples/style_nounits/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.TOTALE.grb 
    --field[0].style.on --landscape.on --coast.on --colorbar.on 
    --colorbar.format %g --render.width 800 --render.height 800 
```
