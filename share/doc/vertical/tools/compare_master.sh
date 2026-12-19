#!/bin/bash
# Vertical sections : master against PR #23 (branch vertical-heights), on the VERTICAL tests of scripts/runtest.pl.
# usage (from the top of the tree of the branch) : compare_master.sh MASTER_TREE OUTDIR
#   MASTER_TREE : a built tree of master (e.g. a git worktree), whose share/glgrib data are usable
# Images : OUTDIR/old/<test>.png (master), OUTDIR/new/<test>.png (this tree); logs in <test>.log

MASTER=${1:?usage: compare_master.sh MASTER_TREE OUTDIR}
OUT=${2:?usage: compare_master.sh MASTER_TREE OUTDIR}
OUT=$(realpath -m "$OUT")
NEW=$(pwd)
mkdir -p "$OUT/old" "$OUT/new"

# Render test $2 with the tree $1 (old or new); the other arguments are glgrib options
R ()
{
  local v=$1 n=$2 root
  shift 2
  root=$NEW
  [ "$v" = old ] && root=$MASTER
  local cmd="$*"
  cmd=${cmd//$'\n'/ }
  (cd "$root" && eval ./bin/glgrib $cmd --render.offscreen.on \
     --render.offscreen.frames 1 --render.offscreen.format "$OUT/$v/${n}_%N.png" > "$OUT/$v/$n.log" 2>&1)
  echo "$v $n rc=$?"
  \mv -f "$OUT/$v/${n}_0000.png" "$OUT/$v/$n.png" 2> /dev/null
}

# Options of a test of scripts/runtest.pl
T ()
{
  perl -ne "print \"\$1\n\" if (m/\b$1\s*=>\s*'(.*)'/)" scripts/runtest.pl
}

TESTS=$(perl -ne 'print "$1\n" if (m/^\s*.VERTICAL.\s*,.*,\s*(\w+)\s*=>/)' scripts/runtest.pl)
for t in $TESTS
do
  R old $t "$(T $t)"
  R new $t "$(T $t)"
done

# Master does not know the height options of the branch : the same scenes, with the heights typed by hand
# (standard atmosphere, as a user of master would do), under the name <test>_typed.
D=share/glgrib/testdata/glob025
SEC='--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70 --field[0].palette.name cold_hot
  --grid.on --coast.on --colorbar.on --render.width 1200 --view.lat 0 --view.lon 100 --view.fov 28'
declare -A ZKM=([1000]=0.11 [925]=0.76 [850]=1.46 [700]=3.01 [600]=4.21 [500]=5.57 [400]=7.19 [300]=9.16 [200]=11.78 [100]=16.18)

# Files and heights (Earth radii) of the levels $2..., heights in km multiplied by $1 / 6371
P ()
{
  local f=$1 l
  shift
  FILES=""; H=""
  for l in "$@"
  do
    FILES="$FILES $D/pl_${l}_t.grib2"
    H="$H $(echo "${ZKM[$l]} $f" | awk '{printf ("%.5f", $1 * $2 / 6371)}')"
  done
}

# Automatic exaggeration of level.on : the top of the wall at 0.1 Earth radius
P $(echo "0.1 * 6371 / 16.18" | bc -l) 1000 925 850 700 500 300 200 100
R old verticallevel_typed "$SEC --field[0].path $FILES --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
P 50 1000 925 850 700 500 300 200 100
R old verticalgeopotential_typed "$SEC --field[0].path $FILES --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
P 300 1000 925 850 700 500
R old verticalground_typed "$SEC --field[0].path $FILES --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
P $(echo "0.1 * 6371 / 5.57" | bc -l) 1000 850 700 500
R old verticallight_typed "--field[0].type VERTICAL --field[0].path $FILES --field[0].palette.name cold_hot
  --field[0].vertical.lon -30 30 60 --field[0].vertical.lat 50 10 40 --field[0].vertical.height.constant.on
  --field[0].vertical.height.constant.levels $H --coast.on --grid.on --view.lat 30 --view.lon 15 --view.fov 25
  --scene.light.on --scene.light.lon -30 --scene.light.lat 30"
# Surface, 900 hPa (0.99 km), model level 32 (14.96 km), exaggeration 100
W=share/glgrib/testdata/wind+temp/glob025
R old verticalhybrid_typed "--field[0].type VERTICAL --field[0].path $W/SURFTEMPERATURE.grb $W/P900TEMPERATURE.grb $W/S032TEMPERATURE.grb
  --field[0].palette.name cold_hot --field[0].vertical.lon -85 -45 --field[0].vertical.lat -20 -20
  --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.01554 0.23481
  --coast.on --grid.on --view.lat 10 --view.lon -65 --view.fov 25"
R old verticalrelief_typed "$(T verticalrelief | sed 's/--field\[1\].vertical.height.top 0.03/--field[1].vertical.height.constant.on --field[1].vertical.height.constant.levels 0 0.03/')"
# TKE : the heights typed by hand in master are those of the test glob025verticaltke
\cp -f "$OUT/old/glob025verticaltke.png" "$OUT/old/verticaltkelevel_typed.png"
