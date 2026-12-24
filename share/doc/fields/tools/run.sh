#!/bin/bash
# Reproduce the findings of FIELDS.md with master's glgrib.
# Run from the top of the source tree after the build : share/doc/fields/tools/run.sh
# Output : share/doc/fields/tools/run.out ; images in $SCRATCH (one directory per run)

set -u

G=$(pwd)
T=$G/share/doc/fields/tools
D=$G/share/glgrib/testdata
export SCRATCH=${SCRATCH:-/home/marguina/glgrib/tmp-study/fields}
export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true
export LOGN=3
W=$SCRATCH/bin
mkdir -p $W

exec > $T/run.out 2>&1

# probe.cc uses Batch, which lives in the EGL backend plugin
g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

P=$W/probe
R=$T/g.sh
X="python3 -I $T/pixdiff.py"
T224=$D/wind+temp/t0224
TT=$T224/S105TEMPERATURE.grb
UV="$T224/S105WIND.U.PHYS.grb $T224/S105WIND.V.PHYS.grb"
NP="--field[0].user_pref.off"

section ()
{
  echo
  echo "### $*"
}

same ()
{
  $X $SCRATCH/$1/TEST_0000.png $SCRATCH/$2/TEST_0000.png
}

section "F2 : hilo on every type (images hilo_*)"
H="--field[0].hilo.on --field[0].hilo.font.color.foreground green $NP --field[0].scale 1.01"
for t in SCALAR CONTOUR ISOFILL; do $R hilo_$t --field[0].type $t --field[0].path $TT $H; done
for t in VECTOR STREAM PARTICLE; do $R hilo_$t --field[0].type $t --field[0].path $UV $H; done

section "F1 : --missing ignored by CONTOUR, VECTOR, STREAM"
M="--field[0].missing.on --field[0].missing.value 280 --field[0].missing.epsilon 10"
for t in SCALAR CONTOUR ISOFILL; do $R miss_$t --field[0].type $t --field[0].path $TT $NP $M; $R nomiss_$t --field[0].type $t --field[0].path $TT $NP; same miss_$t nomiss_$t; done
M="--field[0].missing.on --field[0].missing.value 0 --field[0].missing.epsilon 5"
for t in VECTOR STREAM; do $R miss_$t --field[0].type $t --field[0].path $UV $NP $M; $R nomiss_$t --field[0].type $t --field[0].path $UV $NP; same miss_$t nomiss_$t; done

section "F2 : --diff ignored by VECTOR (U V U V should give a zero field)"
$R diff_VECTOR --field[0].type VECTOR --field[0].diff.on --field[0].path $UV $UV $NP
$R nodiff_VECTOR --field[0].type VECTOR --field[0].path $UV $NP
same diff_VECTOR nodiff_VECTOR

section "F2 : geometry.height ignored by ISOFILL, STREAM, PARTICLE"
Z=$D/t1198c2.2/Z.grb
W1=$D/wind+temp/t1198c2.2
HV="--field[0].geometry.height.on --field[0].geometry.height.path $Z --field[0].geometry.height.scale 0.1 $NP --view.lat 30 --view.fov 30 --coast.on --coast.lines.color red"
for t in SCALAR ISOFILL; do $R height_$t --field[0].type $t --field[0].path $D/t1198c2.2/N.grb $HV; $R noheight_$t --field[0].type $t --field[0].path $D/t1198c2.2/N.grb $NP --view.lat 30 --view.fov 30 --coast.on --coast.lines.color red; same height_$t noheight_$t; done
for t in STREAM; do $R height_$t --field[0].type $t --field[0].path $W1/S105WIND.U.PHYS.grb $W1/S105WIND.V.PHYS.grb $HV; $R noheight_$t --field[0].type $t --field[0].path $W1/S105WIND.U.PHYS.grb $W1/S105WIND.V.PHYS.grb $NP --view.lat 30 --view.fov 30 --coast.on --coast.lines.color red; same height_$t noheight_$t; done

section "F2 : mpiview ignored by ISOFILL and CONTOUR"
A="--field[0].path $D/discrete/SURFTEMPERATURE.grb $NP --view.lon 31 --view.lat 41"
M="--field[0].mpiview.on --field[0].mpiview.path $D/discrete/MYPROC.grb --field[0].mpiview.scale 0.2"
for t in ISOFILL CONTOUR; do $R mpi_$t --field[0].type $t $A $M; $R nompi_$t --field[0].type $t $A; same mpi_$t nompi_$t; done

section "F2 : geometry.frame drawn by SCALAR and VECTOR only (images frame_*)"
A="$NP --field[0].geometry.frame.on --field[0].geometry.frame.width 5 --view.lon 2 --view.lat 46.7 --view.fov 6"
for t in SCALAR CONTOUR ISOFILL; do $R frame_$t --field[0].type $t --field[0].path $D/aro2.5/SURFTEMPERATURE.grb $A; done
for t in VECTOR STREAM; do $R frame_$t --field[0].type $t --field[0].path $D/aro2.5/S090WIND.U.PHYS.grb $D/aro2.5/S090WIND.V.PHYS.grb $A; done

section "F3 : slots out of range crash glgrib"
$R slot_1 --field[0].path $D/t49/Z.grb --field[0].slot 1 $NP
$R slot_05 --field[0].path $D/t49/Z.grb --field[0].slot 0.5 $NP
$R slot_neg --field[0].path $D/t49/Z.grb --field[0].slot -1 $NP
$R slot_vec3 --field[0].type VECTOR --field[0].path $UV $T224/S105WIND.U.PHYS.grb --field[0].slot 0.5 $NP
$R vec_1path --field[0].type VECTOR --field[0].path $T224/S105WIND.U.PHYS.grb $NP
$R slot_diff_last --field[0].diff.on --field[0].path $D/t49/Z.grb $D/t49/Z.grb --field[0].slot 1 $NP
$R interp_mixed --field[0].path $D/interp/01.grb $D/interp/36.grb --field[1].path $D/t49/Z.grb --field[1].user_pref.off $NP \
   --scene.interpolation.on --scene.interpolation.frames 2 --render.offscreen.frames 4

section "F4 : missing values of diff and interpolation"
$P load 0 0 $D/interp/01.grb
$P load 0 1 $D/interp/01.grb $D/interp/36.grb
$P load 0.5 0 $D/interp/01.grb $D/interp/36.grb
$P load 0 1 $D/interp/01.grb $D/interp/01.grb
$R diffsame_SCALAR --field[0].diff.on --field[0].path $D/interp/01.grb $D/interp/01.grb $NP --view.lon 2 --view.lat 46.7 --view.fov 5 --field[0].palette.name cold_hot --colorbar.on
$P missing 0 1 $D/t49/Z.grb
$P missing 1e9 1e10 $D/t49/Z.grb

section "F5 : hilo : missing points, plateaus, radius below the mesh, cost"
$P hilo 10 $TT
$P hilo 10 $TT --missing.on --missing.value 9999 --missing.epsilon 9719
$P hilo 10 $D/t49/Z.grb
$P hilo 1 $D/t49/Z.grb
$P hilo 10 $D/discrete/SURFTEMPERATURE.grb
$P hilo 1 $D/t1198c2.2/SURFNEBUL.BASSE.grb
H="--field[0].hilo.on --field[0].hilo.font.color.foreground red $NP --field[0].scale 1.01"
$R hilo_miss --field[0].path $TT $H --field[0].missing.on --field[0].missing.value 9999 --field[0].missing.epsilon 9719
$R hilo_flat --field[0].path $D/t49/Z.grb $H --field[0].palette.name topo
$R hilo_small2 --field[0].path $TT $H --field[0].hilo.radius 0.5 --view.fov 5 --view.lat 45 --view.lon 5

section "F6 : hilo with collision.on is not reproducible"
H="--field[0].hilo.on $NP --field[0].hilo.radius 2.5"
for i in 1 2 3; do $R hilocol_$i --field[0].path $TT $H --field[0].hilo.collision.on; done
same hilocol_1 hilocol_2
same hilocol_1 hilocol_3
for i in 1 2; do $R hilonocol_$i --field[0].path $TT $H; done
same hilonocol_1 hilonocol_2

section "F7 : user preferences change the type and the palette of a diff"
$R pref_prmsl --field[0].path $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2
$R nopref_prmsl --field[0].path $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 $NP
sqlite3 $G/share/glgrib/glGrib.db "select options from GRIB2OPTIONS where parameterCategory=3 and parameterNumber=1" | tr ' ' '\n' | grep -A1 -- '^--type'
sqlite3 $G/share/glgrib/glGrib.db "select CLNOMA, options from CLNOMA2OPTIONS where options like '%max 0.0 %' or options like '%max 0.0'"
A="--field[0].diff.on --field[0].path $D/interp/01.grb $D/interp/36.grb --view.lon 2 --view.lat 46.7 --view.fov 5 --colorbar.on"
$R diff_pref $A
$R diff_nopref $A $NP

section "F8 : no_value_pointer : 'goto max' crashes ; 'goto max' goes to a missing point"
printf 'goto max\nget --view.lat --view.lon\nclose\n' > $W/gotomax.cmd
timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on --field[0].path $D/sst.grib $NP \
  --shell.on --shell.script $W/gotomax.cmd 2>&1 | tail -1
timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on --field[0].path $D/sst.grib $NP \
  --field[0].no_value_pointer.on --shell.on --shell.script $W/gotomax.cmd > /dev/null 2>&1
echo "exit status $?"
$P value SCALAR $D/sst.grib
printf 'cursor format %%8.3g : [%8.3g] [%8.3g] [%8.3g]\n' 285.37 101325 0.00123

section "F9 : VERTICAL ignores visible.off"
A="--view.lon 25 --view.lat 5 --view.fov 25 --field[0].type VERTICAL --field[0].vertical.lon 87. 87. 30. --field[0].vertical.lat 0. 70. 70. --field[0].path $D/t31c2.4/Z.grb $D/t31c2.4/Z.grb --field[0].palette.name topo $NP --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.2"
$R vert_vis $A
$R vert_invis $A --field[0].visible.off
same vert_vis vert_invis

section "F10 : setPaletteOptions gives STREAM and PARTICLE the norm of (speed, direction)"
for t in VECTOR STREAM PARTICLE; do $P normed $t $UV; done

section "Part 1 : packing precision"
for b in 8 16 32; do $P pack $b $D/t1198c2.2/Z.grb; done

section "F11 : fatal.on aborts without a message of glgrib"
$R nofile --field[0].path /nonexistent.grb $NP
$R nofile_fatal --field[0].path /nonexistent.grb --field[0].fatal.on $NP
