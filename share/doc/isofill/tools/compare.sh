#!/bin/bash
# Scenes of share/doc/isofill/COMPARISON.md : old algorithm (--field[0].isofill.polygons.on)
# against the new one (default), with the build of the branch isofill.
# usage (from the top of the tree) : compare.sh OUTDIR ; then compare.py OUTDIR share/doc/isofill/fig/compare

OUT=$1
mkdir -p "$OUT/old" "$OUT/new"

R ()
{
  local dir=$1 n=$2
  shift 2
  local cmd="$*"
  cmd=${cmd//$'\n'/ }
  eval ./bin/glgrib $cmd --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$OUT/$dir/${n}_%N.png" > "$OUT/$dir/$n.log" 2>&1
  \mv -f "$OUT/$dir/${n}_0000.png" "$OUT/$dir/$n.png"
}

# Both algorithms
B ()
{
  local n=$1
  shift
  R old $n "$@" --field[0].isofill.polygons.on
  R new $n "$@"
}

# Command of a test of scripts/runtest.pl
T ()
{
  perl -ne "print \"\$1\n\" if (m/\b$1\s*=>\s*'(.*)'/)" scripts/runtest.pl
}

# The ISOFILL tests of the test suite (first frame)
for t in isofill isofillwire isofilltemp isofilllambert isofilllatlon precipeurope precipfixed fixedpaltemp
do
  B $t "$(T $t)"
done

# Edges : no smoothing
R new isofill_nosmooth "$(T isofill)" --field[0].isofill.smooth.off

# Cloud cover with a level at 100 (= overcast)
N='--landscape.on --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].type ISOFILL --field[0].scale 1.01
  --field[0].palette.name cold_hot --field[0].palette.min 0 --field[0].palette.max 100 --view.lat 50 --view.lon 0
  --view.fov 25 --colorbar.on --render.width 1200 --render.height 800 --field[0].isofill.levels 10 30 50 70 90 100'
B level100 "$N"

# Missing values
M='--field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --field[0].type ISOFILL --coast.on --grid.on
  --field[0].user_pref.off --view.lat 20 --view.lon 10 --colorbar.on --render.width 1200 --render.height 800'
B missing "$M"

# Levels not sorted
U='--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL
  --field[0]-{ --palette.min 294 --palette.max 296 --user_pref.off --palette.name cold_hot_temp
  --isofill.levels 294.5 295.5 295 }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 --render.width 600 --render.height 400'
B unsorted "$U"

# Levels below -100 : difference of mean sea level pressure between two forecasts (Pa)
Z='--field[0].diff.on --field[0].type ISOFILL --field[0].path share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2
  share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].user_pref.off --field[0].palette.name cold_hot
  --field[0].palette.min -2500 --field[0].palette.max 2500 --field[0].isofill.levels -1500 -1000 -500 0 500 1000 1500
  --view.lat 45 --view.lon -10 --view.fov 25 --coast.on --coast.lines.color black --colorbar.on --render.width 1200 --render.height 800'
B negative "$Z"

# Light
L="$(T isofilltemp) --scene.light.on --scene.light.lon 20 --scene.light.lat 20"
B light "$L"

# Cost : time and peak memory against the number of levels
: > "$OUT/cost.txt"
for f in share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb share/glgrib/testdata/t1198c2.2/N.grb
do
  for n in 5 10 20 40 80
  do
    for a in old new
    do
      opt=""
      [ $a = old ] && opt="--field[0].isofill.polygons.on"
      m=$(/usr/bin/time -f "%e %M" ./bin/glgrib --field[0].path $f --field[0].type ISOFILL --field[0].isofill.number $n $opt \
        --render.offscreen.on --render.offscreen.frames 1 --render.offscreen.format "$OUT/cost_%N.png" 2>&1 > /dev/null | tail -1)
      echo "$(basename $f) $n $a $m" >> "$OUT/cost.txt"
    done
  done
done
# Load only (SCALAR), for reference
for f in share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb share/glgrib/testdata/t1198c2.2/N.grb
do
  m=$(/usr/bin/time -f "%e %M" ./bin/glgrib --field[0].path $f --field[0].type SCALAR \
    --render.offscreen.on --render.offscreen.frames 1 --render.offscreen.format "$OUT/cost_%N.png" 2>&1 > /dev/null | tail -1)
  echo "$(basename $f) 0 scalar $m" >> "$OUT/cost.txt"
done
\rm -f "${OUT:?}"/cost_*.png
