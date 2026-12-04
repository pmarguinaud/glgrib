## Wind particles on a lat/lon grid -- particle_latlon
![](samples/particle_latlon/TEST.gif)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    PARTICLE --field[0].palette.name cold_hot --land.on --grid.on 
    --grid.resolution 18 --grid.color black --landscape.on 
    --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon 
    -10.364 --view.lat 46.8244 --view.fov 5.3 --render.width 1200 
    --field[0].scale 1.001 --render.offscreen.on --render.offscreen.frames 
    20 
```
## Wind particles on a stretched rotated Gaussian grid (t1198c2.2) -- particle_t1198c22
![](samples/particle_t1198c22/TEST.gif)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb 
    --field[0].type PARTICLE --field[0].palette-{ --colors grey green 
    --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.001 
    --coast.on --coast.lines.color red --coast.lines.scale 1.002 --grid.on 
    --grid.color black --grid.scale 1.002 --landscape.on --landscape.path 
    landscape/white.bmp --landscape.scale 0.99 --view.lon 2 --view.lat 
    46.7 --view.fov 12 --render.width 1200 --render.offscreen.on 
    --render.offscreen.frames 20 
```
## Wind particles on the globe, even density (glob025) -- particle_glob025
![](samples/particle_glob025/TEST.gif)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb 
    --field[0].type PARTICLE --field[0].palette-{ --colors grey green 
    --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.001 
    --coast.on --coast.lines.color red --landscape.on --landscape.path 
    landscape/white.bmp --landscape.scale 0.99 --view.lon 2 --view.lat 
    46.7 --render.width 1000 --render.height 1000 --render.offscreen.on 
    --render.offscreen.frames 20 
```
## Wind particles on a Lambert grid (AROME 2.5 km) -- particle_lambert
![](samples/particle_lambert/TEST.gif)

```
    --field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb 
    share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].type 
    PARTICLE --field[0].palette-{ --colors grey green --min 0. --max 40. 
    --values 0. 40. }- --field[0].scale 1.01 --landscape.on 
    --landscape.path landscape/white.bmp --coast.on --coast.lines.color 
    pink --view.lon 2 --view.lat 46.7 --view.fov 4 --render.width 1200 
    --render.offscreen.on --render.offscreen.frames 20 
```
## Wind particles over streamlines, fading trails -- particle_stream
![](samples/particle_stream/TEST.gif)

```
    --field[0].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[0].type 
    STREAM --field[0].palette.colors #00000080 --field[0].stream.width 0.0 
    --field[1].path share/glgrib/testdata/advection_850.grib%shortName="u" 
    share/glgrib/testdata/advection_850.grib%shortName="v" --field[1].type 
    PARTICLE --field[1].palette.name cold_hot --field[1].particle.trail 24 
    --field[1].particle.fade 2 --field[1].scale 1.002 --landscape.on 
    --landscape.path landscape/white.bmp --landscape.scale 0.99 --coast.on 
    --coast.lines.color black --view.lon -10.364 --view.lat 46.8244 
    --view.fov 5.3 --render.width 1200 --render.offscreen.on 
    --render.offscreen.frames 20 
```
