## Streamlines on t1198c2.2 (surface) -- stream_t1198c22
![](samples/stream_t1198c22/TEST_0000.png)

```
    --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb 
    --field[0].type STREAM --field[0].palette-{ --colors grey green --min 
    0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 
    --field[0].stream.density 1.0 --field[1].scale 1.01 --field[1].path 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb 
    --field[1].type VECTOR --field[1].vector.norm.off 
    --field[1].vector.arrow.color red --grid.on --grid.color red 
    --grid.scale 1.02 --coast.lines.scale 1.02 --coast.on 
    --coast.lines.color red --landscape.on --landscape.path 
    landscape/white.png 
```
## Streamlines on GLOB025 (high level) -- stream_glob025
![](samples/stream_glob025/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb 
    --field[0].type STREAM --field[0].palette-{ --colors grey green --min 
    0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 
    --field[1].type VECTOR --field[1].path 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb 
    --field[1].vector.arrow.color red --field[1].vector.scale 5 
    --field[1].scale 1.01 --grid.on --landscape.on --landscape.path 
    landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on 
    --coast.lines.color pink 
```
## Streamlines on EURAT01 (surface) -- stream_eurat01
![](samples/stream_eurat01/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/eurat01/H020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/eurat01/H020WIND.V.PHYS.grb 
    --field[0].type STREAM --field[0].palette-{ --colors grey green --min 
    0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 
    --field[1].type VECTOR --field[1].path 
    share/glgrib/testdata/wind+temp/eurat01/H020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/eurat01/H020WIND.V.PHYS.grb 
    --field[1].vector.arrow.color red --field[1].vector.scale 5 
    --field[1].scale 1.01 --grid.on --landscape.on --landscape.path 
    landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on 
    --coast.lines.color pink --view.lat 45 --view.lon 5 --view.fov 10 
```
## Streamlines on AROME 2.5km (surface) -- stream_lambert
![](samples/stream_lambert/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb 
    share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].type 
    STREAM --field[0].palette-{ --colors grey green --min 0. --max 40. 
    --values 0. 40. }- --field[0].stream.width 0.0 
    --field[0].stream.density 0.5 --field[0].stream.width 0.5 
    --field[1].type VECTOR --field[1].path 
    share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb 
    share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb 
    --field[1].vector.arrow.color red --field[1].vector.scale 1 
    --field[1].scale 1.01 --grid.on --landscape.on --landscape.path 
    landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on 
    --coast.lines.color pink --view.lon 2 --view.lat 46.7 --view.fov 4 
```
## Lat/lon streamlines -- latlonstream
![](samples/latlonstream/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.colors darkblue --land.on 
    --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp 
    --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp 
    --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp 
    --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp 
    --land.layers[0].color grey --grid.on --grid.resolution 18 
    --grid.color black --landscape.on --landscape.path landscape/white.bmp 
    --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 
    --view.projection LATLON --render.width 1200 
```
## Stream motion -- streammotion
![](samples/streammotion/TEST.gif)

```
    --field[0].stream.motion.on --field[0].path 
    share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.name cold_hot --land.on --grid.on 
    --grid.resolution 18 --grid.color black --landscape.on 
    --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon 
    -10.364 --view.lat 46.8244 --view.fov 5.3 --view.projection XYZ 
    --render.width 1200 --field[0].stream.width 0.5 --field[0].scale 1.001 
    --ticks.labels.on --ticks.labels.font.color.foreground black 
    --render.offscreen.on --render.offscreen.frames 36 
```
## Evenly-spaced streamlines on GLOB025 -- stream_even_glob025
![](samples/stream_even_glob025/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb 
    --field[0].type STREAM --field[0].palette-{ --colors grey green --min 
    0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 
    --field[1].type VECTOR --field[1].path 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb 
    --field[1].vector.arrow.color red --field[1].vector.scale 5 
    --field[1].scale 1.01 --grid.on --landscape.on --landscape.path 
    landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on 
    --coast.lines.color pink --field[0].stream.even.on 
```
## Evenly-spaced streamlines on t1198c2.2 -- stream_even_t1198c22
![](samples/stream_even_t1198c22/TEST_0000.png)

```
    --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb 
    --field[0].type STREAM --field[0].palette-{ --colors grey green --min 
    0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 
    --field[0].stream.density 1.0 --field[1].scale 1.01 --field[1].path 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb 
    --field[1].type VECTOR --field[1].vector.norm.off 
    --field[1].vector.arrow.color red --grid.on --grid.color red 
    --grid.scale 1.02 --coast.lines.scale 1.02 --coast.on 
    --coast.lines.color red --landscape.on --landscape.path 
    landscape/white.png --field[0].stream.even.on 
```
## Evenly-spaced lat/lon streamlines (100 km) -- stream_even_latlon
![](samples/stream_even_latlon/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.colors darkblue --land.on 
    --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp 
    --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp 
    --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp 
    --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp 
    --land.layers[0].color grey --grid.on --grid.resolution 18 
    --grid.color black --landscape.on --landscape.path landscape/white.bmp 
    --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 
    --view.projection LATLON --render.width 1200 --field[0].stream.even.on 
    --field[0].stream.even.dsep 100 
```
## Lat/lon streamlines, midpoint integration -- stream_midpoint
![](samples/stream_midpoint/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.colors darkblue --land.on 
    --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp 
    --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp 
    --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp 
    --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp 
    --land.layers[0].color grey --grid.on --grid.resolution 18 
    --grid.color black --landscape.on --landscape.path landscape/white.bmp 
    --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 
    --view.projection LATLON --render.width 1200 
    --field[0].stream.midpoint.on 
```
## Evenly-spaced lat/lon streamlines, midpoint integration -- stream_even_midpoint
![](samples/stream_even_midpoint/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.colors darkblue --land.on 
    --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp 
    --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp 
    --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp 
    --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp 
    --land.layers[0].color grey --grid.on --grid.resolution 18 
    --grid.color black --landscape.on --landscape.path landscape/white.bmp 
    --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 
    --view.projection LATLON --render.width 1200 --field[0].stream.even.on 
    --field[0].stream.even.dsep 100 --field[0].stream.midpoint.on 
```
