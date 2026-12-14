#!/bin/bash
# bench.sh OUTFILE [case...] (from the top of the tree) : time per frame (ms) of each case, offscreen 100x100 :
# (time of 61 frames - time of 1 frame) / 60, minimum of 3 runs; also the time of 1 frame (setup)
# GLGRIB=path/to/glgrib selects another binary (default ./bin/glgrib)
OUT=${1:?usage: bench.sh OUTFILE [case...]}
shift
T=$(mktemp -d)
D=share/glgrib/testdata
C=share/glgrib/coastlines/shp
FIELD="--field[0].path $D/t1798/SURFNEBUL.BASSE.grb --field[0].palette.name cloud_auto"
LAND="--land.on --land.layers[0].path $C/GSHHS_h_L1.shp --land.layers[1].path $C/GSHHS_h_L2.shp --land.layers[2].path $C/GSHHS_h_L3.shp --land.layers[3].path $C/GSHHS_h_L5.shp"
W="--render.width 100 --render.height 100"
EU="--view.lat 50 --view.lon 10 --view.fov 10 $W"
declare -A CASE
CASE[empty_xyz]="--landscape.on --landscape.color white $EU"
CASE[empty_latlon]="--landscape.on --landscape.color white $EU --view.projection LATLON"
for p in XYZ POLAR_NORTH LATLON MERCATOR
do
  CASE[field_eu_$p]="$FIELD $EU --view.projection $p"
  CASE[land_eu_$p]="$LAND $EU --view.projection $p"
done
CASE[field_world_XYZ]="$FIELD $W --view.lon 10 --view.lat 30"
CASE[field_world_LATLON]="$FIELD $W --view.lon 10 --view.fov 35.5 --view.projection LATLON"
CASE[field_off_LATLON]="$FIELD $W --view.projection LATLON --view.meridian.on --view.meridian.lon 0 --view.lon 150 --view.lat 40 --view.fov 10"
CASE[land_world_LATLON]="$LAND $W --view.lon 10 --view.fov 35.5 --view.projection LATLON"
# Wide contour lines on the T1798 grid (F2 : lines widened in the map plane)
CONT="--field[0].path $D/t1798/SURFNEBUL.BASSE.grb --field[0].type CONTOUR --field[0].palette.colors black
      --field[0].contour.levels 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 --field[0].contour.widths 3 3 3 3 3 3 3 3 3"
for p in XYZ LATLON
do
  CASE[contour_eu_$p]="$CONT $EU --view.projection $p"
done
CASE[field_world_POLAR_NORTH]="$FIELD $W --view.lon 10 --view.lat 90 --view.fov 46 --view.projection POLAR_NORTH"
LIST="empty_xyz empty_latlon
      field_eu_XYZ field_eu_POLAR_NORTH field_eu_LATLON field_eu_MERCATOR
      field_world_XYZ field_world_POLAR_NORTH field_world_LATLON
      land_eu_XYZ land_eu_POLAR_NORTH land_eu_LATLON land_eu_MERCATOR
      field_off_LATLON land_world_LATLON"
[ $# -gt 0 ] && LIST="$*"
run ()
{
  local n=$1; shift
  local best=999
  for r in 1 2 3
  do
    local s=$(date +%s.%N)
    eval ${GLGRIB:-./bin/glgrib} "$@" --render.offscreen.on --render.offscreen.frames $n --render.offscreen.format "$T/f_%N.png" > /dev/null 2>&1
    local e=$(date +%s.%N)
    best=$(echo "$e - $s" | bc -l | awk -v b=$best '{print ($1 < b) ? $1 : b}')
  done
  echo $best
}
: > $OUT
for c in $LIST
do
  t1=$(run 1 ${CASE[$c]})
  t61=$(run 61 ${CASE[$c]})
  echo "$c $(echo "1000 * ($t61 - $t1) / 60" | bc -l | xargs printf '%.1f') $(echo "1000 * $t1" | bc -l | xargs printf '%.0f')" | tee -a $OUT
done
rm -rf "${T:?}"
