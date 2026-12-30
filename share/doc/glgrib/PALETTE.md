## Display field with palette gradient color -- palette_values_grad
![](samples/palette_values_grad/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --field[0].palette-{ --colors #00000000 #008bff #01f8e9 #05cf66 
    #34c00c #b6e904 #ffe600 #ffb500 #ff6900 #ff0f00 #b3003e #570088 
    --values 0 2 6 10 14 18 22 26 30 34 38 42 --min 0 --max 46 }- 
    --colorbar.on --render.width 1200 
```
## Select palette automatically -- bw
![](samples/bw/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
```
## Stored palette of classes (blue_red_12), transparent middle -- palette_classes
![](samples/palette_classes/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name 
    blue_red_12 --colorbar.on --coast.on --view.lon 10 --view.lat 45 
    --view.fov 30 
```
## Display field with discrete palette -- palette_values
![](samples/palette_values/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --field[0].palette-{ --colors #00000000 #008bff #01f8e9 #05cf66 
    #34c00c #b6e904 #ffe600 #ffb500 #ff6900 #ff0f00 #b3003e #570088 
    --values 0 2 6 10 14 18 22 26 30 34 38 42 46 --min 0 --max 46 }- 
    --colorbar.on --render.width 1200 
```
## Horizontal colour bar with a title and a histogram -- legend_histogram
![](samples/legend_histogram/TEST_0000.png)

```
    --field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off 
    --units.name degC --palette.name cold_hot }- --colorbar-{ --on 
    --direction horizontal --histogram.on --title.on --title.text 
    Temperature at 850 hPa (degC) --format %.0f --panel.on --panel.color 
    #ffffffd0 --font.color.foreground black }- --landscape.on 
    --landscape.path  --landscape.color white --landscape.scale 0.99 
    --coast.on --coast.lines.color gray --render.width 1200 
    --render.height 800 --view.lon 10 --view.lat 50 --view.fov 14 
```
## Legend: a box and a text for each class -- legend_boxes
![](samples/legend_boxes/TEST_0000.png)

```
    --field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off 
    --units.name degC --palette.colors purple blue cyan green yellow 
    --palette.values -48 -10 0 10 20 48 }- --colorbar-{ --on --type boxes 
    --title.on --title.text 850 hPa --labels.list extremely cold very cold 
    cold temperate hot --panel.on --panel.color #ffffffd0 
    --font.color.foreground black }- --landscape.on --landscape.path  
    --landscape.color white --landscape.scale 0.99 --coast.on 
    --coast.lines.color gray --render.width 1200 --render.height 800 
    --view.lon 10 --view.lat 50 --view.fov 14 
```
## Colour bars of two fields -- legend_two
![](samples/legend_two/TEST_0000.png)

```
    --field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off 
    --units.name degC --palette.name cold_hot }- --field[1]-{ --path 
    share/glgrib/testdata/z500.grb --type CONTOUR --user_pref.off 
    --units.name dam --palette.name rainbow --contour.widths 3 }- 
    --colorbar-{ --on --title.on --panel.on --panel.color #ffffffd0 
    --font.color.foreground black }- --legend[0]-{ --on --title.on 
    --panel.on --panel.color #ffffffd0 --font.color.foreground black }- 
    --landscape.on --landscape.path  --landscape.color white 
    --landscape.scale 0.99 --coast.on --coast.lines.color gray 
    --render.width 1200 --render.height 800 --view.lon 10 --view.lat 50 
    --view.fov 14 
```
