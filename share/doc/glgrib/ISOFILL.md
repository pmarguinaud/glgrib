## Isofill test -- isofill
![](samples/isofill/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb 
    --field[0].type ISOFILL --field[0]-{ --palette.min 294 --palette.max 
    296 --user_pref.off --isofill.min 294 --isofill.max 296 --palette.name 
    cold_hot }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 
    --render.width 1200 
```
## Isofill test wireframe -- isofillwire
![](samples/isofillwire/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb 
    --field[0].type ISOFILL --field[0]-{ --scalar.wireframe.on 
    --palette.min 294 --palette.max 296 --user_pref.off --isofill.min 294 
    --isofill.max 296 --palette.name cold_hot }- --view.lat 2.32 
    --view.lon 14.12 --view.fov 0.5 --render.width 1200 
```
## Isofill temperature -- isofilltemp
![](samples/isofilltemp/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb 
    --field[0].type ISOFILL --field[0]-{ --palette.name cold_hot }- 
    --colorbar.on --render.width 1200 --coast.on --coast.lines.color black 
```
## Isofill Lambert -- isofilllambert
![](samples/isofilllambert/TEST_0000.png)

```
    --landscape.on --field[0].type ISOFILL --field[0].user_pref.off 
    --field[0].path share/glgrib/testdata/aro_guyane/SURFTEMPERATURE.grb 
    --field[0].palette.name cold_hot --field[0].scale 1.01 --view.lat 5 
    --view.lon -52 --view.fov 2 --coast.on --grid.on --colorbar.on 
    --render.width 1200 --coast.lines.scale 1.02 --coast.lines.color black 
```
## Isofill latlon -- isofilllatlon
![](samples/isofilllatlon/TEST_0000.png)

```
    --landscape.on --field[0].type ISOFILL --field[0].path 
    share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 
    --field[0].scale 1.01 --view.lat 46.7 --view.lon 2 --view.fov 10 
    --coast.on --grid.on --colorbar.on --render.width 1200 
    --coast.lines.scale 1.02 --coast.lines.color black 
```
## Isofill, level equal to data values (cloud cover, level 100) -- isofill_level
![](samples/isofill_level/TEST_0000.png)

```
    --landscape.on --field[0].path share/glgrib/testdata/t1198c2.2/N.grb 
    --field[0].type ISOFILL --field[0].scale 1.01 --field[0].palette.name 
    cold_hot --field[0].palette.min 0 --field[0].palette.max 100 
    --field[0].isofill.levels 10 30 50 70 90 100 --view.lat 50 --view.lon 
    0 --view.fov 25 --colorbar.on --render.width 1200 
```
## Isofill, missing values -- isofill_missing
![](samples/isofill_missing/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --field[0].type 
    ISOFILL --coast.on --grid.on --field[0].user_pref.off --view.lat 20 
    --view.lon 10 --colorbar.on --render.width 1200 
```
## Isofill, negative levels, levels not sorted -- isofill_negative
![](samples/isofill_negative/TEST_0000.png)

```
    --field[0].diff.on --field[0].type ISOFILL --field[0].path 
    share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 
    share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 
    --field[0].user_pref.off --field[0].palette.name cold_hot 
    --field[0].palette.min -2500 --field[0].palette.max 2500 
    --field[0].isofill.levels 0 -1500 1500 -1000 -500 500 1000 --view.lat 
    45 --view.lon -10 --view.fov 25 --coast.on --coast.lines.color black 
    --colorbar.on --render.width 1200 
```
## Isofill with light -- isofill_light
![](samples/isofill_light/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb 
    --field[0].type ISOFILL --field[0]-{ --palette.name cold_hot }- 
    --colorbar.on --render.width 1200 --coast.on --coast.lines.color black 
    --scene.light.on --scene.light.lon 20 --scene.light.lat 20 
```
## Isofill, classes filled with hatches, colours of the palette -- isofill_hatch
![](samples/isofill_hatch/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL 
    --field[0].palette.name rainbow --field[0].isofill.levels 250 255 260 
    265 270 275 280 285 290 --field[0].isofill.pattern.on 
    --field[0].user_pref.off --landscape.on --landscape.path  
    --landscape.color white --landscape.scale 0.99 --coast.on 
    --coast.lines.color gray --colorbar.on --view.lon 10 --view.lat 47 
    --view.fov 15 --render.width 1200 --render.height 800 
```
## Isofill, every pattern, in black -- isofill_patterns
![](samples/isofill_patterns/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL 
    --field[0].palette.colors black --field[0].isofill.levels 250 255 260 
    265 270 275 280 285 290 --field[0].isofill.pattern-{ --on --names none 
    solid horizontal vertical grid diagonal_up diagonal_down cross dots 
    dots --spacing 8 8 8 8 8 8 8 8 12 6 --width 1 1 1 2 1 1.5 1 }- 
    --field[0].user_pref.off --landscape.on --landscape.path  
    --landscape.color white --landscape.scale 0.99 --coast.on 
    --coast.lines.color gray --colorbar.on --view.lon 10 --view.lat 47 
    --view.fov 15 --render.width 1200 --render.height 800 
```
## Hatches and dots above a coloured field, Mollweide -- isofill_overlay
![](samples/isofill_overlay/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name 
    cold_hot --field[1].path share/glgrib/testdata/t850.grb 
    --field[1].type ISOFILL --field[1].user_pref.off --field[1].scale 
    1.002 --field[1].palette.colors black --field[1].isofill.levels 265 
    290 --field[1].isofill.pattern-{ --on --names diagonal_up none dots 
    --spacing 10 10 8 }- --colorbar.on --scene.select.field_rank 1 
    --coast.on --coast.lines.color black --view.projection MOLLWEIDE 
    --view.lat 0 --view.lon 0 --view.fov 45 --render.width 1200 
    --render.height 600 
```
## Isofill, a shape for each class, drawn at grid points -- isofill_shapes
![](samples/isofill_shapes/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL 
    --field[0].user_pref.off --field[0].palette.name rainbow 
    --field[0].isofill.levels 250 255 260 265 270 275 280 285 290 
    --field[0].isofill.symbol-{ --on --names square circle triangle 
    diamond star circle_open triangle_open circle_cross plus cross }- 
    --view.lon 10 --view.lat 47 --view.fov 15 --landscape.on 
    --landscape.path  --landscape.color white --landscape.scale 0.99 
    --coast.on --coast.lines.color gray --colorbar.on --render.width 1200 
    --render.height 800 
```
## Weather symbols by class above a coloured field, lat/lon -- isofill_weather
![](samples/isofill_weather/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name 
    cold_hot --field[1].path share/glgrib/testdata/t850.grb 
    --field[1].type ISOFILL --field[1].user_pref.off --field[1].scale 
    1.002 --field[1].isofill.levels 265 270 275 
    --field[1].isofill.symbol-{ --on --names ww_75 ww_71 none ww_61 
    --colors navy blue black darkgreen --size 0.04 }- 
    --scene.select.field_rank 1 --view.projection LATLON --view.lon 10 
    --view.lat 48 --view.fov 8 --coast.on --coast.lines.color black 
    --colorbar.on --colorbar.font.color.foreground black --render.width 
    1200 --render.height 800 
```
## Isofill, symbols and hatches, Mollweide, one point in 40 -- isofill_symbolhatch
![](samples/isofill_symbolhatch/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL 
    --field[0].user_pref.off --field[0].palette.colors gray 
    --field[0].isofill.levels 265 290 --field[0].isofill.pattern-{ --on 
    --names diagonal_up none none }- --field[0].isofill.symbol-{ --on 
    --names ww_75 none circle --colors blue black red --step 40 }- 
    --view.projection MOLLWEIDE --view.lat 0 --view.lon 0 --view.fov 45 
    --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray 
    --colorbar.on --render.width 1200 --render.height 800 
```
## Isofill every 4 degrees C from 0 to 20, nothing outside -- isofill_outside
![](samples/isofill_outside/TEST_0000.png)

```
    --field[0]-{ --path share/glgrib/testdata/t850.grb --type ISOFILL 
    --user_pref.off --units.name degC --palette.name cold_hot --isofill-{ 
    --interval 4 --min 0 --max 20 --outside.off }- }- --scene.background 
    #e8f0ff --coast.on --coast.lines.color black --view.lon 0 --view.lat 
    40 --view.fov 12 --render.width 1000 --render.height 500 
```
## Polar stereographic grid, over the pole: isofill and barbs -- grid_polar
![](samples/grid_polar/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/grids/polar_stereographic.t.grib 
    --field[0].type ISOFILL --field[0].user_pref.off 
    --field[0].palette.name cold_hot --field[1].path 
    share/glgrib/testdata/grids/polar_stereographic.u.grib 
    share/glgrib/testdata/grids/polar_stereographic.v.grib --field[1].type 
    VECTOR --field[1].user_pref.off --field[1].vector-{ --norm.off 
    --arrow.off --barb.on --barb.color black --density 25 }- 
    --field[1].scale 1.005 --view.lon -105 --view.lat 80 --view.fov 20 
    --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on 
    --grid.color gray --colorbar.on --colorbar.font.color.foreground white 
    --render.width 1200 
```
