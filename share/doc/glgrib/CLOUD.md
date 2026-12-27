## Clouds, 3 layers, t1198c2.2 -- t1198_3l
![](samples/t1198_3l/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[1].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.MOYENN.grb --field[2].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.HAUTE.grb --field[0].scale 
    1.03 --field[1].scale 1.04 --field[2].scale 1.05 
    --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto 
    --field[2].palette.name cloud_auto 
```
## Clouds, 3 layers, t1798c2.2 -- t1798_3l
![](samples/t1798_3l/TEST_0000.png)

```
    --landscape.on --landscape.grid.path share/glgrib/testdata/t1798/Z.grb 
    --field[0].path share/glgrib/testdata/t1798/SURFNEBUL.BASSE.grb 
    --field[1].path share/glgrib/testdata/t1798/SURFNEBUL.MOYENN.grb 
    --field[2].path share/glgrib/testdata/t1798/SURFNEBUL.HAUTE.grb 
    --field[0].scale 1.03 --field[1].scale 1.04 --field[2].scale 1.05 
    --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto 
    --field[2].palette.name cloud_auto 
```
## Temperature field on Europe, over global cloud fields -- eurat01
![](samples/eurat01/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[1].path 
    share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 
    --field[0].scale 1.02 --field[1].scale 1.03 --field[0].palette.name 
    cloud_auto --field[1].palette.name cold_hot 
```
## Clouds, 3 layers, and orography contours: four fields -- t1198_4f
![](samples/t1198_4f/TEST_0000.png)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[1].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.MOYENN.grb --field[2].path 
    share/glgrib/testdata/t1198c2.2/SURFNEBUL.HAUTE.grb --field[0].scale 
    1.03 --field[1].scale 1.04 --field[2].scale 1.05 
    --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto 
    --field[2].palette.name cloud_auto --field[3].path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[3].type CONTOUR 
    --field[3].scale 1.06 --field[3].palette.colors black 
```
