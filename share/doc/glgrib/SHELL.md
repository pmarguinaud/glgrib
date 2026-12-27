## Read commands from a file -- shell_batch
![](samples/shell_batch/TEST_0000.png)

```
    --shell.on --shell.script scripts/tests/shell_batch.in 
```
## Test interactive shell -- shell
![](samples/shell/TEST.gif)

```
    --landscape.on --landscape.grid.path 
    share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path 
    share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --shell.on 
    --shell.script scripts/tests/shell.in 
```
