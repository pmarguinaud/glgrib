#!/bin/bash
# Points of vertical sections : full-grid scan (OLD_TREE, e.g. branch vertical-heights) against the walk
# along the arcs (this tree).
# usage (from the top of the tree) : walk.sh OLD_TREE OUTDIR
# Images : OUTDIR/old/<scene>.png, OUTDIR/new/<scene>.png; run time and peak memory in <scene>.time

OLD=${1:?usage: walk.sh OLD_TREE OUTDIR}
OUT=${2:?usage: walk.sh OLD_TREE OUTDIR}
OUT=$(realpath -m "$OUT")
NEW=$(pwd)
mkdir -p "$OUT/old" "$OUT/new"

# Render scene $2 with the tree $1 (old or new); the other arguments are glgrib options
R ()
{
  local v=$1 n=$2 root
  shift 2
  root=$NEW
  [ "$v" = old ] && root=$OLD
  local cmd="$*"
  cmd=${cmd//$'\n'/ }
  (cd "$root" && eval /usr/bin/time -f "'%e %M'" -o "$OUT/$v/$n.time" ./bin/glgrib $cmd --render.offscreen.on \
     --render.offscreen.frames 1 --render.offscreen.format "$OUT/$v/${n}_%N.png" > "$OUT/$v/$n.log" 2>&1)
  \mv -f "$OUT/$v/${n}_0000.png" "$OUT/$v/$n.png" 2> /dev/null
}

# Both versions, same options
B ()
{
  local n=$1
  shift
  R old $n "$@"
  R new $n "$@"
}

# Command of a test of scripts/runtest.pl
T ()
{
  perl -ne "print \"\$1\n\" if (m/\b$1\s*=>\s*'(.*)'/)" scripts/runtest.pl
}

# 1. The VERTICAL tests of the test suite
for t in glob025verticaltke tempvertical1 tempvertical2 tempvertical3 tempvertical4 wirevertical roughvertical \
         verticallevel verticalgeopotential verticalground verticaltkelevel
do
  B $t "$(T $t)"
done

D=share/glgrib/testdata

# 2. Short sections on AROME 1.3 km : 2°, 0.8°, 0.4°, 0.15° and 0.03° along 45N; debug output (points)
A13=$D/aro1.3/SURFTEMPERATURE.grb
SHORT_LON="1 3 9999 3.6 4.4 9999 5.3 5.7 9999 6.5 6.65 9999 7.5 7.53"
SHORT_LAT="45 45 9999 45 45 9999 45 45 9999 45 45 9999 45 45"
B short "--field[0].type VERTICAL --field[0].path $A13 $A13 --field[0].vertical.debug.on
  --field[0].vertical.lon $SHORT_LON --field[0].vertical.lat $SHORT_LAT"

# 3. A section that crosses the AROME 2.5 km domain : it starts and ends outside
A25=$D/aro2.5/SURFTEMPERATURE.grb
B lam "--field[0].type VERTICAL --field[0].path $A25 $A25 --field[0].palette.name cold_hot
  --field[0].vertical.lon -15 20 --field[0].vertical.lat 44 48
  --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.02
  --coast.on --grid.on --view.lat 20 --view.lon 2 --view.fov 12 --render.width 1200 --render.height 900"

# 4. Across the North Pole, lat/lon 0.25° and T1798
G=$D/glob025/pl_500_t.grib2
B pole_latlon "--field[0].type VERTICAL --field[0].path $G $G --field[0].palette.name cold_hot
  --field[0].vertical.lon 10 190 --field[0].vertical.lat 30 30
  --coast.on --grid.on --view.lat 0 --view.lon 100 --view.fov 30 --render.width 1200 --render.height 900"
T18=$D/wind+temp/t1798/S105TEMPERATURE.grb
B pole_t1798 "--field[0].type VERTICAL --field[0].path $T18 $T18 --field[0].palette.name cold_hot
  --field[0].vertical.lon 10 190 --field[0].vertical.lat 30 30
  --coast.on --grid.on --view.lat 0 --view.lon 100 --view.fov 30 --render.width 1200 --render.height 900"

# 5. Run time and peak memory against the number of sections (cost.sh), both trees
(cd "$OLD" && bash "$NEW/share/doc/vertical/tools/cost.sh" "$OUT/old/cost.txt" > /dev/null)
bash share/doc/vertical/tools/cost.sh "$OUT/new/cost.txt" > /dev/null
