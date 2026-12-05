## Contour with labels -- contourlabels2
![](samples/contourlabels2/TEST_0000.png)

```
    --landscape.on --field[0].path share/glgrib/testdata/z500.grb 
    --field[0].scale 1.01 --field[0].type CONTOUR --view.lat 56 --view.lon 
    20 --field[0].contour.labels.on --grid.on --grid.color black 
    --field[0].palette.colors red --field[0].contour.levels 48000 48500 
    49000 49500 50000 50500 51000 51500 52000 52500 53000 53500 54000 
    54500 55000 55500 56000 56500 57000 57500 --field[0].contour.labels-{ 
    --font.color.foreground white --font.color.background black 
    --font.bitmap.scale 0.04 --format %.0f }- --coast.on 
    --coast.lines.color pink 
```
## Font background color -- background
![](samples/background/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --scene.date.on --scene.date.font.bitmap.scale 0.03 
    --scene.date.font.color.foreground red 
    --scene.date.font.color.background white 
```
## Display text -- text
![](samples/text/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --scene.text.on --scene.text.s coucou --scene.text.x 0.0 
    --scene.text.y 1.0 --scene.text.a NW --scene.text.font.bitmap.scale 
    0.03 --scene.text.font.color.foreground black 
    --scene.text.font.color.background white 
```
## Display title (field name) -- title
![](samples/title/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 
    --scene.title.on 
```
## Overlapping strings (white text and city labels) -- text_overlap
![](samples/text_overlap/TEST_0000.png)

```
    --landscape.on --cities.on --cities.points.scale 1.01 
    --cities.points.size.value 1 --cities.points.size.variable.on 
    --cities.labels.on --cities.labels.font.color.foreground white 
    --cities.labels.font.bitmap.scale 0.025 --view.lat 51.3 --view.lon 6.5 
    --view.fov 1.5 --scene.text.on --scene.text.s OVERLAP XXXXXXX 
    --scene.text.x 0.05 0.12 --scene.text.y 0.88 0.9 --scene.text.a W W 
    --scene.text.side LEFT --scene.text.font.bitmap.scale 0.08 
    --scene.text.font.color.foreground white 
```
## Unicode text (UTF-8), missing characters drawn as boxes -- text_unicode
![](samples/text_unicode/TEST_0000.png)

```
    --render.width 900 --render.height 260 --scene.text.on --scene.text.s 
    ASCII : Meteo-France, 25 C UTF-8 : Météo-France, 25°C, Łódź, Δp 
    --scene.text.x 0.05 0.05 --scene.text.y 0.7 0.3 --scene.text.a W W 
    --scene.text.side LEFT --scene.text.font.bitmap.scale 0.15 
    --scene.text.font.color.foreground black 
    --scene.text.font.color.background white 
```
## Proportional font (DejaVu Sans), alignments, kerning -- text_proportional
![](samples/text_proportional/TEST_0000.png)

```
    --render.width 900 --render.height 300 --scene.text.on --scene.text.s 
    + AVATAR Wy (SW) + Météo 25°C (S) + Δp=−3 hPa (SE) + 
    Москва (NW) + Αθήνα (C) + m s⁻¹ (NE) --scene.text.x 0.1 
    0.1 1.5 1.5 2.9 2.9 0.1 0.1 1.5 1.5 2.9 2.9 --scene.text.y 0.75 0.75 
    0.75 0.75 0.75 0.75 0.3 0.3 0.3 0.3 0.3 0.3 --scene.text.a C SW C S C 
    SE C NW C C C NE --scene.text.side LEFT --scene.text.font.bitmap.path 
    fonts/dejavu-sans.txt --scene.text.font.bitmap.scale 0.12 
    --scene.text.font.color.foreground black 
    --scene.text.font.color.background white 
```
## City labels with a proportional font (DejaVu Sans) -- cities_proportional
![](samples/cities_proportional/TEST_0000.png)

```
    --landscape.on --cities.on --cities.points.scale 1.01 
    --cities.points.size.value 1 --cities.points.size.variable.on 
    --cities.labels.on --cities.labels.font.color.foreground white 
    --cities.labels.font.bitmap.scale 0.025 
    --cities.labels.font.bitmap.path fonts/dejavu-sans.txt --view.lat 51.3 
    --view.lon 6.5 --view.fov 1.5 
```
## SDF font (DejaVu Sans) at several sizes, halo -- text_sdf
![](samples/text_sdf/TEST_0000.png)

```
    --render.width 900 --render.height 400 --landscape.on --view.lat 24 
    --view.lon 10 --view.fov 4 --scene.title.y 0.95 --scene.text.on 
    --scene.text.s Météo-France 25°C, halo 
    Łódź, Москва, Αθήνα --scene.text.x 0.02 0.02 
    --scene.text.y 0.12 0.04 --scene.text.a W W --scene.text.side LEFT 
    --scene.text.font.bitmap.path fonts/dejavu-sans.sdf.txt 
    --scene.text.font.bitmap.scale 0.05 --scene.text.font.color.foreground 
    white --scene.text.font.color.background black 
    --scene.text.font.halo.width 0.1 --scene.title.on --scene.title.text 
    Δp=−3 hPa (box) --scene.title.font.bitmap.path 
    fonts/dejavu-sans.sdf.txt --scene.title.font.bitmap.scale 0.16 
    --scene.title.font.color.foreground black 
    --scene.title.font.color.background white 
```
## City labels with an SDF font and a halo -- cities_sdf
![](samples/cities_sdf/TEST_0000.png)

```
    --landscape.on --cities.on --cities.points.scale 1.01 
    --cities.points.size.value 1 --cities.points.size.variable.on 
    --cities.labels.on --cities.labels.font.color.foreground white 
    --cities.labels.font.color.background black 
    --cities.labels.font.halo.width 0.12 --cities.labels.font.bitmap.scale 
    0.025 --cities.labels.font.bitmap.path fonts/dejavu-sans.sdf.txt 
    --view.lat 51.3 --view.lon 6.5 --view.fov 1.5 
```
## City labels, collision handling (larger cities first) -- cities_collision
![](samples/cities_collision/TEST_0000.png)

```
    --landscape.on --cities.on --cities.points.scale 1.01 
    --cities.points.size.value 1 --cities.points.size.variable.on 
    --cities.labels.on --cities.labels.population_min 300000 
    --cities.labels.collision.on --cities.labels.font.color.foreground 
    white --cities.labels.font.color.background black 
    --cities.labels.font.halo.width 0.12 --cities.labels.font.bitmap.scale 
    0.025 --cities.labels.font.bitmap.path fonts/dejavu-sans.sdf.txt 
    --view.lat 48 --view.lon 8 --view.fov 6 
```
## Contour with labels (dummy field) -- contourlabels
![](samples/contourlabels/TEST_0000.png)

```
    --landscape.on --field[0].path 
    share/glgrib/testdata/contour/latlon18x13.grb --field[0].scale 1.03 
    --field[0].type CONTOUR --view.lat 45.65 --view.lon 6.39 
    --field[0].contour.labels.on --grid.on --view.fov 10 --grid.color 
    white --field[0].palette.colors red --field[0].contour.labels-{ 
    --font.color.foreground white --font.color.background black }- 
    --coast.on --coast.lines.color pink 
```
