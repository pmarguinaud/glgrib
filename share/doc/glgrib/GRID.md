## Grid labels -- grid_labels
![](samples/grid_labels/TEST_0000.png)

```
    --grid.on --grid.labels.on --landscape.on 
```
## Display low & high -- hilo
![](samples/hilo/TEST_0000.png)

```
    --field[0].path 
    share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb 
    --field[0].hilo.on --field[0].hilo.font.color.foreground green 
```
## Highs and lows with their values in dam, two colours -- hilovalues
![](samples/hilovalues/TEST_0000.png)

```
    --field[0]-{ --path share/glgrib/testdata/z500.grb --type CONTOUR 
    --user_pref.off --units.name dam --contour.levels 500 508 516 524 532 
    540 548 556 564 572 580 588 --palette.colors gray --hilo-{ --on --type 
    both --format %.0f --hi.color blue --lo.color red --font.bitmap.scale 
    0.05 --collision.on }- }- --view.fov 14 --landscape.on 
    --landscape.path  --landscape.color white --landscape.scale 0.99 
    --coast.on --coast.lines.color gray --view.lon 10 --view.lat 50 
    --render.width 1200 --render.height 800 
```
## Highest wind speeds only, above 60 kt, lat/lon -- hilomax
![](samples/hilomax/TEST_0000.png)

```
    --field[0]-{ --type VECTOR --path 
    share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb 
    share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb 
    --user_pref.off --units.name kt --palette.name BuPu --palette.min 0 
    --palette.max 120 --vector-{ --arrow.color gray --density 30 }- 
    --hilo-{ --on --radius 6 --type value --format %.0f --lo.off --hi.min 
    60 --font.color.foreground black --font.color.background white 
    --font.halo.width 0.2 }- }- --view.projection LATLON --view.fov 10 
    --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray --view.lon 
    10 --view.lat 50 --render.width 1200 --render.height 800 
```
## Grid ticks & labels -- tickslabels
![](samples/tickslabels/TEST_0000.png)

```
    --landscape-{ --on --scale 0.999 }- --grid-{ --on --resolution 18 }- 
    --ticks-{ --labels.on --labels.font.bitmap.scale 0.02 --labels.format 
    %.0f --lines.on --lines.color blue --lines.width 0.03 --lines.kind 1 
    }- --view.fov 7 --view.lat 50 --view.lon 0 
```
