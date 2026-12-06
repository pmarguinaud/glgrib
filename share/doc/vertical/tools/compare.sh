#!/bin/bash
# Heights of vertical sections : master (reference) against the branch vertical-heights.
# usage (from the top of the tree of the branch) : compare.sh MASTER_TREE OUTDIR
#   MASTER_TREE : a built tree of master (e.g. a git worktree), whose share/glgrib data are usable
# Images : OUTDIR/old/<scene>.png (master), OUTDIR/new/<scene>.png (this tree)

MASTER=${1:?usage: compare.sh MASTER_TREE OUTDIR}
OUT=${2:?usage: compare.sh MASTER_TREE OUTDIR}
OUT=$(realpath -m "$OUT")
NEW=$(pwd)
mkdir -p "$OUT/old" "$OUT/new"

# Render scene $2 with the tree $1 (old or new); the other arguments are glgrib options
R ()
{
  local v=$1 n=$2 root
  shift 2
  root=$NEW
  [ "$v" = old ] && root=$MASTER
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
for t in glob025verticaltke tempvertical1 tempvertical2 tempvertical3 tempvertical4 wirevertical roughvertical
do
  B $t "$(T $t)"
done

D=share/glgrib/testdata/glob025
LEVELS="1000 925 850 700 600 500 400 300 250 200 150 100"
# Heights of the levels in the standard atmosphere (km), as a user would type them
HEIGHTS_KM="0.11 0.76 1.46 3.01 4.21 5.57 7.19 9.16 10.36 11.78 13.61 16.18"
T=""; Z=""
for l in $LEVELS; do T="$T $D/pl_${l}_t.grib2"; Z="$Z $D/pl_${l}_z.grib2"; done
H=$(for h in $HEIGHTS_KM; do echo "$h" | awk '{printf ("%.5f ", 50 * $1 / 6371)}'; done)
# Same levels, shuffled
TS=""
for l in 500 1000 150 700 250 925 100 400 850 200 600 300; do TS="$TS $D/pl_${l}_t.grib2"; done

# A meridian section from 60S to 70N along 10E, seen face-on
SEC='--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70
  --field[0].palette.name cold_hot --grid.on --coast.on --colorbar.on --render.width 1200 --render.height 900
  --view.lat 0 --view.lon 100 --view.fov 28'

# 2. No height option : invented shape (old) against uniform (new)
B default "$SEC --field[0].path $T"

# Explicit uniform step : unchanged
B uniform "$SEC --field[0].path $T --field[0].vertical.height.uniform.on --field[0].vertical.height.uniform.dz 0.01"

# 3. Heights typed by hand (old) against heights from the GRIB levels (new), exaggeration 50
R old level "$SEC --field[0].path $T --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
R new level "$SEC --field[0].path $T --field[0].vertical.height.level.on --field[0].vertical.height.exaggeration 50"
R new level_auto "$SEC --field[0].path $T --field[0].vertical.height.level.on"
R new level_shuffled "$SEC --field[0].path $TS --field[0].vertical.height.level.on --field[0].vertical.height.exaggeration 50"

# 4. Heights from the geopotential (new), exaggeration 50, against the typed heights (old)
R old geopotential "$SEC --field[0].path $T --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H"
R new geopotential "$SEC --field[0].path $T --field[0].vertical.height.path $Z --field[0].vertical.height.exaggeration 50"

# 5. Same, lower troposphere (1000-500 hPa), exaggeration 300 : the levels follow the troughs and ridges
L5="1000 925 850 700 600 500"
T5=""; Z5=""; H5=""
for l in $L5; do T5="$T5 $D/pl_${l}_t.grib2"; Z5="$Z5 $D/pl_${l}_z.grib2"; done
H5=$(echo "0.11 0.76 1.46 3.01 4.21 5.57" | awk '{for (i = 1; i <= NF; i++) printf ("%.5f ", 300 * $i / 6371)}')
R old geopotential300 "$SEC --field[0].path $T5 --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels $H5"
R new geopotential300 "$SEC --field[0].path $T5 --field[0].vertical.height.path $Z5 --field[0].vertical.height.exaggeration 300"

# 6. Ground : no orography on this grid in the test data; the 925 hPa geopotential stands for the ground
R new ground300 "$SEC --field[0].path $T5 --field[0].vertical.height.path $Z5 --field[0].vertical.height.exaggeration 300
  --field[0].vertical.height.ground.path $D/pl_925_z.grib2"

# 7. TKE on heights above ground : typed list (old, test glob025verticaltke) against the GRIB levels (new)
TKE=""
for h in 20 500 1000 1500 2000 2500 3000; do TKE="$TKE $D/sfc_${h}_tke.grib2"; done
K='--landscape.on --colorbar.on --render.width 1200 --grid.on --view.fov 25 --field[0].type VERTICAL
  --field[0].vertical.lon 0. 30. 60. 90. 120. 150. 180. 210. 240. 270. 300. 330. 0.
  --field[0].vertical.lat +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 --field[0].palette.min 0 --field[0].palette.max 5
  --field[0].palette.colors "#85c68855" "#c1afcf" "#f2bc92" "#fef896" "#4777ae"'
R old tke "$K --field[0].path $TKE --field[0].vertical.height.constant.on
  --field[0].vertical.height.constant.levels 0.002 0.05 0.1 0.15 0.20 0.25 0.30"
R new tke "$K --field[0].path $TKE --field[0].vertical.height.level.on"
