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
