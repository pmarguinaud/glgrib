#!/bin/bash
# bench.sh OUTFILE (from the top of the tree) : time per frame (ms) of the landscape,
# offscreen 100x100 : (time of 61 frames - time of 1 frame) / 60, minimum of 3 runs;
# also the time of 1 frame (setup, mostly the loading of the image)
OUT=${1:?usage: bench.sh OUTFILE}
T=$(mktemp -d)
export GLGRIB_PREFIX=$(pwd)
export MESA_SHADER_CACHE_DISABLE=true
W="--render.width 100 --render.height 100 --render.backend egl"
declare -A CASE
LIST=""
for n in 500 250 100
do
  CASE[xyz_nlat$n]="--landscape.on --landscape.grid.number_of_latitudes $n $W"
  CASE[latlon_nlat$n]="--landscape.on --landscape.grid.number_of_latitudes $n $W --view.projection LATLON --view.fov 35.5"
  LIST="$LIST xyz_nlat$n latlon_nlat$n"
done
CASE[xyz_color]="--landscape.on --landscape.color white $W"
CASE[none]="$W"
LIST="$LIST xyz_color none"
run ()
{
  local n=$1; shift
  local best=999
  for r in 1 2 3
  do
    local s=$(date +%s.%N)
    ./bin/glgrib "$@" --render.offscreen.on --render.offscreen.frames $n --render.offscreen.format "$T/f_%N.png" > /dev/null 2>&1
    local e=$(date +%s.%N)
    best=$(echo "$e - $s" | bc -l | awk -v b=$best '{print ($1 < b) ? $1 : b}')
  done
  echo $best
}
: > $OUT
echo "# case  ms/frame  setup(ms)" | tee -a $OUT
for c in $LIST
do
  t1=$(run 1 ${CASE[$c]})
  t61=$(run 61 ${CASE[$c]})
  echo "$c $(echo "1000 * ($t61 - $t1) / 60" | bc -l | xargs printf '%.1f') $(echo "1000 * $t1" | bc -l | xargs printf '%.0f')" | tee -a $OUT
done
rm -rf "${T:?}"
