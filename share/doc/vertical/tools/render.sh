#!/bin/bash
# Scenes of share/doc/vertical/VERTICAL.md
# usage (from the top of the tree) : render.sh OUTDIR

OUT=${1:?usage: render.sh OUTDIR}
mkdir -p "$OUT"

R ()
{
  local n=$1
  shift
  local cmd="$*"
  cmd=${cmd//$'\n'/ }
  eval ./bin/glgrib $cmd --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$OUT/${n}_%N.png" > "$OUT/$n.log" 2>&1
  \mv -f "$OUT/${n}_0000.png" "$OUT/$n.png"
}

D=share/glgrib/testdata/glob025
LEVELS="1000 925 850 700 600 500 400 300 250 200 150 100"
# Heights of the levels in the standard atmosphere (km)
HEIGHTS_KM="0.11 0.76 1.46 3.01 4.21 5.57 7.19 9.16 10.36 11.78 13.61 16.18"
T=""
for l in $LEVELS; do T="$T $D/pl_${l}_t.grib2"; done
# Heights in Earth radii, exaggerated 50 times
H=$(for h in $HEIGHTS_KM; do echo "$h" | awk '{printf ("%.5f ", 50 * $1 / 6371)}'; done)

# A meridian section from 60S to 70N along 10E, seen face-on (from 100E, the plane of the section is the limb)
SEC='--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70
  --field[0].palette.name cold_hot --grid.on --coast.on --colorbar.on --render.width 1200 --render.height 900
  --view.lat 0 --view.lon 100 --view.fov 28'

# Height modes
R mode_default  "$SEC --field[0].path $T"
R mode_uniform  "$SEC --field[0].path $T --field[0].vertical.height.uniform.on --field[0].vertical.height.uniform.dz 0.01"
R mode_constant "$SEC --field[0].path $T --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"

# Plane projections
for p in LATLON POLAR_NORTH MERCATOR
do
  R proj_$p "$SEC --field[0].path $T --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H
    --view.projection $p --view.lat 20 --view.lon 10"
done

# Decimation of the points : default (fracdx 0.4) against all points (fracdx 0)
K="$SEC --field[0].path $T --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
R decim_default "$K"
R decim_all     "$K --field[0].vertical.contour.fracdx 0"

# Rough mode against default, coarse stretched grid, wireframe
W='--view.lon 60 --view.lat 30 --view.fov 12 --field[0].path share/glgrib/testdata/t31c2.4/Z.grb --field[0].scalar.wireframe.on
  --field[0].palette.name topo --field[1].palette.name cold_hot --field[1].type VERTICAL --field[1].vertical.lon 87. 87. 30.
  --field[1].vertical.lat 0. 70. 70. --field[1].vertical.height.uniform.on --field[1].vertical.height.uniform.dz 0.1
  --field[1].path share/glgrib/testdata/t31c2.4/Z.grb share/glgrib/testdata/t31c2.4/Z.grb'
R rough_off "$W"
R rough_on  "$W --field[1].vertical.rough.on"

# Section near the pole of a stretched grid (far side) : the cap around the pole is not covered
C='--view.lon -165 --view.lat -30 --view.fov 18 --field[0].path share/glgrib/testdata/t31c2.4/Z.grb --field[0].scalar.wireframe.on
  --field[0].palette.name topo --field[1].palette.name cold_hot --field[1].type VERTICAL
  --field[1].vertical.lon 144.51 -168.99 -170.84 --field[1].vertical.lat -9.87 -40.84 5.6
  --field[1].vertical.height.uniform.on --field[1].vertical.height.uniform.dz 0.1
  --field[1].path share/glgrib/testdata/t31c2.4/Z.grb share/glgrib/testdata/t31c2.4/Z.grb'
R polecap "$C"

# Missing values
M='--grid.on --coast.on --view.lon -90 --view.lat 2 --view.fov 28 --field[0].type VERTICAL --field[0].vertical.lon 0. 10.
  --field[0].vertical.lat 10. 80. --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20
  --field[0].palette.name cold_hot --render.width 1600 --render.height 1600 --field[0].path share/glgrib/testdata/atourx01miss/pl_1000_t.grib2
  share/glgrib/testdata/atourx01miss/pl_850_t.grib2 share/glgrib/testdata/atourx01miss/pl_500_t.grib2
  share/glgrib/testdata/atourx01miss/pl_200_t.grib2'
R missing "$M"
R missing_wire "$M --field[0].vertical.wireframe.on"

# A single level : nothing is drawn
R single "$SEC --field[0].path $D/pl_500_t.grib2 --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0.05"

# Points of a section on a coarse grid (debug output), for the figure of the algorithm
./bin/glgrib --field[0].type VERTICAL --field[0].vertical.lon 87. 87. 30. --field[0].vertical.lat 0. 70. 70. \
  --field[0].vertical.debug.on --field[0].path share/glgrib/testdata/t31c2.4/Z.grb share/glgrib/testdata/t31c2.4/Z.grb \
  --render.offscreen.on --render.offscreen.frames 1 --render.offscreen.format "$OUT/debug_%N.png" > "$OUT/debug_t31.txt" 2>&1
\rm -f "$OUT/debug_0000.png"
