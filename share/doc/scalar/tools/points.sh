#!/bin/bash
# Points (mask, MPI view, discrete) and MPI view in plane projections
# usage (from the top of the tree) : points.sh OUTDIR ; images in OUTDIR/NAME.png

O=${1:?usage: points.sh OUTDIR}
R=share/doc/scalar/tools/render.sh
D=share/glgrib/testdata/discrete
T="--field[0].path $D/SURFTEMPERATURE.grb --field[0].user_pref.off --field[0].palette-{ --name cold_hot_temp --min 253.15 --max 313.15 }-"
M="--field[0].mpiview.on --field[0].mpiview.path $D/MYPROC.grb --field[0].mpiview.scale 0.2"
P="--field[0].scalar.points.on --field[0].scalar.points.size.value 0.3"
G="--render.width 800 --render.height 800 --view.lon 31 --view.lat 41"

# 1. MPI view, orthographic : triangles and points
$R $O mpi_xyz "$T $M $G"
$R $O mpi_xyz_points "$T $M $P $G"

# 2. MPI view, plane projections
L="--render.width 1000 --render.height 500 --view.projection LATLON --view.lon 0 --view.fov 34"
$R $O mpi_latlon "$T $M $L"
$R $O mpi_latlon_points "$T $M $P $L"
N="--render.width 800 --render.height 800 --view.projection POLAR_NORTH --view.lon 0 --view.lat 90 --view.fov 20"
$R $O mpi_polar "$T $M $N"
$R $O mpi_mercator "$T $M --render.width 1000 --render.height 700 --view.projection MERCATOR --view.lon 0 --view.fov 34"

# 3. Mask, frame 50 of 100 (default mask : hidden from north to south)
K="--field[0].scalar.mask.on --field[0].scalar.mask.frames 100 $G"
for n in mask mask_points
do
  [ $n = mask ] && X="" || X="$P"
  timeout 120 ./bin/glgrib $T $K $X --render.offscreen.on --render.offscreen.frames 51 \
    --render.offscreen.format "$O/${n}_%N.png" > "$O/$n.log" 2>&1
  echo "$n rc=$?"
  \mv -f "$O/${n}_0050.png" "$O/$n.png"
  rm -f "$O/${n}"_00[0-9][0-9].png
done

# 4. Discrete : boundaries of the MPI tasks (in black) over the temperature, at a corner of three tasks
Z="--field[0].path $D/MYPROC.grb --field[0].user_pref.off --field[0].scale 1.01 --field[0].scalar.discrete.on
  --field[0].scalar.discrete.missing_color black --field[0].palette.colors '#00000000'
  --field[1].path $D/SURFTEMPERATURE.grb --field[1].user_pref.off
  --field[1].palette-{ --name cold_hot_temp --min 253.15 --max 313.15 }-
  --render.width 800 --render.height 800 --view.lat 56.2 --view.lon 32.0 --view.fov 0.8"
$R $O discrete "$Z"
$R $O discrete_points "$Z --field[0].scalar.points.on --field[0].scalar.points.size.value 1.5"
