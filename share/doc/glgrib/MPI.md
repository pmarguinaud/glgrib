## Display sphere partitionning (t1198) -- myproc
![](samples/myproc/TEST_0000.png)

```
    --field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[0].palette.colors 
    green --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --view.lat 36 --view.lon -15 
```
## Display sphere partitionning (t1192c2.2) -- myproc22
![](samples/myproc22/TEST_0000.png)

```
    --field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/discrete_stretched/MYPROC.grb 
    --field[0].palette.colors green 
    --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].path 
    share/glgrib/testdata/discrete_stretched/SURFTEMPERATURE.grb 
    --field[1]-{ --palette.max 313.15 --palette.min 253.15 --palette.name 
    cold_hot }- 
```
## MPI view -- mpiview
![](samples/mpiview/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb 
    --field[0].mpiview.on --field[0].mpiview.path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[0].mpiview.scale 0.2 
    --view.lon 31 --view.lat 41 
```
## MPI view, plane projection -- mpiviewlatlon
![](samples/mpiviewlatlon/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb 
    --field[0].mpiview.on --field[0].mpiview.path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[0].mpiview.scale 0.2 
    --view.projection LATLON --view.lon 0 --view.fov 34 --render.width 
    1000 --render.height 500 
```
## MPI view, points -- mpiviewpoints
![](samples/mpiviewpoints/TEST_0000.png)

```
    --field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb 
    --field[0].mpiview.on --field[0].mpiview.path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[0].mpiview.scale 0.2 
    --field[0].scalar.points.on --field[0].scalar.points.size.value 0.3 
    --view.lon 31 --view.lat 41 
```
## Sphere partitionning with points -- myprocpoints
![](samples/myprocpoints/TEST_0000.png)

```
    --field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[0].scalar.points.on 
    --field[0].scalar.points.size.value 1.5 
    --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --view.lat 56.2 --view.lon 32.0 --view.fov 0.8 
```
## MPI halo -- mpihalo
![](samples/mpihalo/TEST.gif)

```
    --field[0].scale 1.01 --field[0].scalar.widen.on 
    --field[0].scalar.widen.values 6.0 23.0 34.0 1.0 14.0 79.0 66.0 35.0 
    --field[0].scalar.widen.radius 20 --field[0].scalar.discrete.on 
    --field[0].path share/glgrib/testdata/discrete/MYPROC.grb 
    --field[0].palette.colors green 
    --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --view.lat 36 --view.lon -15 
```

First of 10 commands.
## MPI transpositions -- mpitrans
![](samples/mpitrans/TEST.gif)

```
    --field[0].scale 1.01 --field[0].scalar.discrete.on --field[0].path 
    share/glgrib/testdata/discrete/MYPROC.grb 
    --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --view.lat 36 --view.lon -15 
```

First of 24 commands.
## MPI halo -- mpihalo1
![](samples/mpihalo1/TEST_0000.png)

```
    --field[0].scale 1.01 --field[0].scalar.discrete.on --field[0].path 
    share/glgrib/testdata/discrete/MYPROC.grb 
    --field[0].scalar.discrete.missing_color black 
    --field[0].palette.colors #00000000 --field[1].scalar.widen.on 
    --field[1].scalar.widen.merge.on --field[1].scalar.widen.merge.value 
    -1 --field[1].scalar.widen.values 0 2 3 75 68 29 70 32 28 73 51 30 
    --field[1].scalar.widen.radius 20 --field[1].scalar.discrete.on 
    --field[1].path share/glgrib/testdata/discrete/MYPROC.grb 
    --field[1].scalar.discrete.missing_color #00aa00ff 
    --field[1].palette.colors #00000000 --field[1].scale 1.001 
    --field[2].scale 1.0 --field[2].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[2]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --view.lat 36 --view.lon -15 
```
## MPI halo -- mpihalo2
![](samples/mpihalo2/TEST_0000.png)

```
    --field[0].scale 1.01 --field[0].path 
    share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[0]-{ 
    --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot 
    }- --field[1].scalar.widen.on --field[1].scalar.widen.merge.on 
    --field[1].scalar.widen.values 0 2 3 75 68 29 70 32 28 73 51 30 
    --field[1].scalar.widen.radius 20 --field[1].path 
    share/glgrib/testdata/discrete/MYPROC.grb --field[1].palette.colors 
    #00000000 #00ff0055 --field[1].palette.values 0 1 80 --field[1].scale 
    1.02 --field[2].scalar.discrete.on --field[2].path 
    share/glgrib/testdata/discrete/MYPROC.grb 
    --field[2].scalar.discrete.missing_color black 
    --field[2].palette.colors #00000000 --field[2].scale 1.01 --view.lat 
    36 --view.lon -15 
```
## MPI halo -- mpihalo3
![](samples/mpihalo3/TEST_0000.png)

```
    --field[0].scale 1.0 --field[0].path 
    share/glgrib/testdata/t1798c2.2/SFX.HU2M.grb 
    --field[1].scalar.discrete.on --field[1].scale 1.01 --field[1].path 
    share/glgrib/testdata/discrete/MYPROC.grb 
    --field[1].scalar.discrete.missing_color black 
    --field[1].palette.colors #00000000 --field[1].scale 1.001 
    --field[2].palette.colors #00000000 #ff000055 
    --field[2].palette.values 0 1 80 --field[2].path 
    share/glgrib/testdata/discrete/MYPROC.grb 
    --field[2].scalar.discrete.missing_color black 
    --field[2].scalar.discrete.on --field[2].scalar.widen.merge.on 
    --field[2].scalar.widen.merge.value -1 --field[2].scalar.widen.on 
    --field[2].scalar.widen.radius 20 --field[2].scalar.widen.values 0 2 3 
    75 68 29 70 32 28 73 51 30 --field[2].scale 1.002 --view.lat 36 
    --view.lon -15 --colorbar.on --render.width 1200 
```
