#!/bin/bash
# bench.sh OUTFILE (from the top of the tree) : time per frame (ms) of each case, offscreen 100x100 :
# (time of 61 frames - time of 1 frame) / 60, minimum of 3 runs; also the time of 1 frame (setup)
OUT=${1:?}
T=$(mktemp -d)
W=share/glgrib/testdata/wind+temp
uv () { echo "--field[0].path $1/${2}WIND.U.PHYS.grb $1/${2}WIND.V.PHYS.grb --field[0].type VECTOR --field[0].user_pref.off --field[0].vector.norm.off"; }
V="--view.lat 45 --view.lon 0 --view.fov 10 --render.width 100 --render.height 100"
declare -A CASE
CASE[empty]="--landscape.on --landscape.color white $V"
CASE[t1798_arrows]="$(uv $W/t1798 S105) $V"
CASE[t1798_barbs]="$(uv $W/t1798 S105) --field[0].vector.arrow.off --field[0].vector.barb.on $V"
CASE[t1798_dense]="$(uv $W/t1798 S105) --field[0].vector.density 200 $V"
CASE[t1798_norm]="$(uv $W/t1798 S105) --field[0].vector.norm.on --field[0].vector.arrow.off $V"
CASE[g025_arrows]="$(uv $W/glob025 P900) $V"
CASE[g025_barbs]="$(uv $W/glob025 P900) --field[0].vector.arrow.off --field[0].vector.barb.on $V"
CASE[g025_latlon]="$(uv $W/glob025 P900) --view.projection LATLON $V"
run ()
{
  local n=$1; shift
  local best=999
  for r in 1 2 3
  do
    local s=$(date +%s.%N)
    eval ./bin/glgrib "$@" --render.offscreen.on --render.offscreen.frames $n --render.offscreen.format "$T/f_%N.png" > /dev/null 2>&1
    local e=$(date +%s.%N)
    best=$(echo "$e - $s" | bc -l | awk -v b=$best '{print ($1 < b) ? $1 : b}')
  done
  echo $best
}
: > $OUT
for c in empty t1798_arrows t1798_barbs t1798_dense t1798_norm g025_arrows g025_barbs g025_latlon
do
  t1=$(run 1 ${CASE[$c]})
  t61=$(run 61 ${CASE[$c]})
  echo "$c $(echo "1000 * ($t61 - $t1) / 60" | bc -l | xargs printf '%.1f') $(echo "1000 * $t1" | bc -l | xargs printf '%.0f')" | tee -a $OUT
done
rm -rf "${T:?}"
