#!/bin/bash
# Images of share/doc/scalar/SCALAR.md (master) and FIXES.md. usage (from the top of the tree) : run.sh OUTDIR
# then : python3 share/doc/scalar/tools/figures.py OUTDIR share/doc/scalar/fig

O=${1:?usage: run.sh OUTDIR}
R=share/doc/scalar/tools/render.sh
D=share/glgrib/testdata
T=$D/wind+temp/t0224/S105TEMPERATURE.grb

# 1. Triangles
V="--view.lat 46 --view.lon 8 --view.fov 6 --coast.on --coast.lines.color black --render.width 800 --render.height 800 --field[0].user_pref.off"
$R $O t_rough "--field[0].path $T --field[0].palette.name cold_hot $V"
$R $O t_wire "--field[0].path $T --field[0].palette.name cold_hot $V --field[1].path $T --field[1].scalar.wireframe.on
  --field[1].palette.colors black --field[1].scale 1.001 --field[1].user_pref.off"

# 2. Packing
B="--field[0].path $D/glob025/pl_850_t.grib2 --field[0].user_pref.off --field[0].palette-{ --name cold_hot --min 270 --max 275 }-
  --coast.on --coast.lines.color black --render.width 1000 --render.height 800"
for b in 8 16
do
  $R $O zbits$b "$B --view.lat 62 --view.lon 15 --view.fov 4 --field[0].scalar.pack.bits $b"
done
for b in 8 32
do
  $R $O bits$b "$B --view.lat 50 --view.lon 0 --view.fov 12 --colorbar.on --field[0].scalar.pack.bits $b"
done

# 3. Categorical field : precipitation type
PT="--field[0].path $D/ptype.grib --field[0].user_pref.off --colorbar.on --render.width 1000 --render.height 800
  --coast.on --coast.lines.color black --view.lat 52 --view.lon 2 --view.fov 4"
C='--colors "#00000000" green blue red cyan white magenta orange yellow'
P="$PT --field[0].palette-{ $C --values 0 1 2 3 4 5 6 7 8 9 --fixed.on }-"
$R $O pt_rough "$P"
P="$PT --field[0].palette-{ $C --values -0.5 0.5 1.5 2.5 3.5 4.5 5.5 6.5 7.5 8.5 --fixed.on }-"
$R $O pt_half "$P"
$R $O pt_half_smooth "$P --field[0].scalar.smooth.on"
$R $O pt_half_discrete "$P --field[0].scalar.discrete.on --field[0].scalar.discrete.missing_color grey"
$R $O pt_half_points "$P --field[0].scalar.points.on --field[0].scalar.points.size.value 1"
$R $O pt_half_nearest "$P --field[0].scalar.nearest.on"   # branch scalar-fixes only
P="$PT --field[0].palette-{ $C --values -0.5 0.5 1.5 2.5 3.5 4.5 5.5 6.5 7.5 8.5 }-"
$R $O pt_values "$P"
$R $O pt_values_points "$P --field[0].scalar.points.on --field[0].scalar.points.size.value 1"

# 4. Fixed palette on a continuous field
V="--view.lat 44 --view.lon 0 --view.fov 3 --coast.on --coast.lines.color black --render.width 800 --render.height 800 --field[0].user_pref.off"
PAL="--colors blue pink orange yellow cyan --values 260 270 280 290 300 320"
$R $O fx_fixed "--field[0].path $T --field[0].palette-{ $PAL --fixed.on }- $V"
$R $O fx_values "--field[0].path $T --field[0].palette-{ $PAL }- $V"
ISO="--field[0].path $T --field[0].palette-{ $PAL --fixed.on }- --field[0].type ISOFILL --field[0].isofill.levels 260 270 280 290 300 320 $V"
$R $O fx_isofill "$ISO"
$R $O fx_wire "$ISO --field[1].path $T --field[1].scalar.wireframe.on --field[1].palette.colors black --field[1].scale 1.001 --field[1].user_pref.off"

# 5. Missing values
S="--field[0].path $D/sst.grib --field[0].user_pref.off --field[0].palette.name cold_hot --view.lat 48.3 --view.lon -4.5 --view.fov 0.6
  --coast.on --coast.lines.color black --render.width 800 --render.height 800"
$R $O sst "$S"
$R $O sst_wire "$S --field[1].path $D/sst.grib --field[1].user_pref.off --field[1].scalar.wireframe.on --field[1].palette.colors black --field[1].scale 1.0001"
$R $O sst_nearest "$S --field[0].scalar.nearest.on"   # branch scalar-fixes only

# 6. Discrete field : MPI tasks
M="--field[0].path $D/discrete/MYPROC.grb --field[0].user_pref.off --field[0].palette.name rainbow --view.lat 36 --view.lon -15
  --render.width 800 --render.height 800 --colorbar.on"
$R $O my_plain "$M"
$R $O my_discrete "$M --field[0].scalar.discrete.on --field[0].scalar.discrete.missing_color black"
$R $O my_integer "$M --field[0].scalar.discrete.on --field[0].scalar.discrete.integer.on"

# 7. Constant field
grib_set -d 280 $D/t850.grb $O/const.grb
$R $O const "--field[0].path $O/const.grb --field[0].user_pref.off --field[0].palette.name cold_hot --colorbar.on --render.width 800 --render.height 800"
$R $O const_pal "--field[0].path $O/const.grb --field[0].user_pref.off --field[0].palette-{ --name cold_hot --min 270 --max 290 }-
  --colorbar.on --render.width 800 --render.height 800"

# 8. Points
V="--view.lat 46 --view.lon 8 --view.fov 2 --coast.on --coast.lines.color black --render.width 800 --render.height 800
  --field[0].user_pref.off --field[0].palette.name cold_hot"
$R $O pts_xyz "--field[0].path $T --field[0].scalar.points.on $V"
$R $O pts_latlon "--field[0].path $T --field[0].scalar.points.on $V --view.projection LATLON"

# 9. Light on the relief
Z="--field[0].path $D/t1798/Z.grb --field[0].user_pref.off --field[0].palette.name topo --field[0].geometry.height.on
  --field[0].geometry.height.scale 0.03 --view.lat 30 --view.lon 8 --view.fov 9 --render.width 800 --render.height 800"
$R $O relief_nolight "$Z"
$R $O relief_light "$Z --scene.light.on --scene.light.lon -60 --scene.light.lat 20"

# 10. Region widening (cost)
M="--field[0].path $D/discrete/MYPROC.grb --field[0].scalar.discrete.on --field[0].scalar.discrete.missing_color black
  --field[0].palette.colors \"#00000000\" --view.lat 36 --view.lon -15"
$R $O myproc "$M"
for r in 5 20 40
do
  $R $O widen$r "$M --field[0].scalar.widen.on --field[0].scalar.widen.values 2 3 75 68 29 70 32 28 73 51 30 --field[0].scalar.widen.radius $r"
done
