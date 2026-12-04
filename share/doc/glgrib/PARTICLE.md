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
