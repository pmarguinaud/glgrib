#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/fields/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/fields/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-fields-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

P=$W/probe
T224=$D/wind+temp/t0224
TT=$T224/S105TEMPERATURE.grb
UV="$T224/S105WIND.U.PHYS.grb $T224/S105WIND.V.PHYS.grb"
NP="--field[0].user_pref.off"

fail=0

check ()
{
  local what=$1 expected=$2 got=$3
  if [ "$got" == "$expected" ]
  then
    echo "ok     $what"
  else
    echo "FAILED $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

# Render one image : NAME options...
render ()
{
  local name=$1; shift
  mkdir -p $W/$name
  (cd $W/$name && timeout 300 $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png --render.width 600 --render.height 600 "$@" > log 2>&1)
}

# Number of pixels that differ between two renders
ndiff ()
{
  compare -metric AE $W/$1/TEST_0000.png $W/$2/TEST_0000.png null: 2>&1 | awk '{ print ($1 > 0) ? "differ" : "same" }'
}

# Field of hiloCount : name=value in the output of the probe
hilo ()
{
  local key=$1; shift
  $P hilo "$@" 2>&1 | tr ' ' '\n' | awk -F= -v k=$key '$1 == k { print $2 }'
}

echo "## F5 : high and low labels"
check "no label on missing points (values above 280 K missing)" 0 \
  "$($P hilo 10 $TT --missing.on --missing.value 9999 --missing.epsilon 9719 | sed -n 's/.*missing points=\([0-9]*\).*/\1/p')"
check "t49 orography, radius 10 : fewer than 100 H (was 1676)" yes \
  "$(h=$(hilo H 10 $D/t49/Z.grb); [ $h -lt 100 ] && echo yes || echo $h)"
check "radius below the mesh : not every point is H (was 4096)" yes \
  "$(h=$(hilo H 1 $D/t49/Z.grb); [ $h -lt 4096 ] && echo yes || echo $h)"
check "low cloud cover t1198, radius 1 : set-up below 5 s (was 28 s)" yes \
  "$(t=$(hilo setup 1 $D/t1198c2.2/SURFNEBUL.BASSE.grb); awk -v t=$t 'BEGIN { print (t < 5) ? "yes" : t }')"

echo "## F6 : high and low labels with collision are reproducible"
H="--field[0].path $TT $NP --field[0].hilo.on --field[0].hilo.radius 2.5 --field[0].hilo.collision.on"
for i in 1 2 3; do render hilocol_$i $H; done
check "runs 1 and 2 identical" same "$(ndiff hilocol_1 hilocol_2)"
check "runs 1 and 3 identical" same "$(ndiff hilocol_1 hilocol_3)"

echo "## F8 : goto max, cursor value"
printf 'goto max\nget --view.lat --view.lon\nclose\n' > $W/gotomax.cmd
out=$(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --field[0].path $D/sst.grib $NP \
        --shell.on --shell.script $W/gotomax.cmd 2>&1 | tail -1)
check "goto max on the SST : not the missing point 83.6 N 330 E" "--view.lat -21.999998 --view.lon 123 " "$out"
(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --field[0].path $D/sst.grib $NP \
   --field[0].no_value_pointer.on --shell.on --shell.script $W/gotomax.cmd > /dev/null 2>&1)
check "goto max with no_value_pointer.on : no crash" 0 "$?"
check "cursor : 'missing' and %8.6g (code)" 2 \
  "$(grep -c -e '" %8s", "missing"' -e '" %8.6g"' $G/src/glGrib/Window.cc)"

echo "## F9 : VERTICAL visible and scale"
A="--view.lon 25 --view.lat 5 --view.fov 25 --field[0].type VERTICAL --field[0].vertical.lon 87. 87. 30. --field[0].vertical.lat 0. 70. 70. --field[0].path $D/t31c2.4/Z.grb $D/t31c2.4/Z.grb --field[0].palette.name topo $NP --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.2"
render vert_vis $A
render vert_invis $A --field[0].visible.off
render vert_none --view.lon 25 --view.lat 5 --view.fov 25
check "visible.off hides the section" differ "$(ndiff vert_vis vert_invis)"
check "visible.off gives the image without field" same "$(ndiff vert_invis vert_none)"
check "getScale returns opts.scale" "getScale 1.1" \
  "$($P scale 1.2 --user_pref.off --type VERTICAL --scale 1.1 --vertical.lon 87. 87. 30. --vertical.lat 0. 70. 70. \
     --path $D/t31c2.4/Z.grb $D/t31c2.4/Z.grb --vertical.height.constant.on --vertical.height.constant.levels 0 0.2 \
     | sed -n 's/.*VERTICAL \(getScale [0-9.]*\);.*/\1/p')"

echo "## F10 : palette range of STREAM and PARTICLE after setPaletteOptions"
for t in STREAM PARTICLE
do
  check "$t : 0 .. max speed" "0 .. 29.8964" \
    "$($P normed $t $UV | sed -n 's/.*after setPaletteOptions (same options): //p')"
done

echo "## F11 : code"
check "FieldIsoFill derives from Field" 1 "$(grep -c 'class FieldIsoFill : public Field$' $G/include/glGrib/FieldIsoFill.h)"
grib_set -s bitsPerValue=0 -d 100 $D/t49/Z.grb $W/const.grb
A="--field[0].type CONTOUR --field[0].path $D/t49/Z.grb $NP --field[0].scale 1.01"
render cont_h $A --field[0].geometry.height.on --field[0].geometry.height.path $W/const.grb --field[0].geometry.height.scale 0.1
render cont_noh $A
check "CONTOUR on a constant height : lines drawn" same "$(ndiff cont_h cont_noh)"
check "setScale rescales the contour labels" "getScale 1.2, labels 1.2012 .. 1.2012" \
  "$($P scale 1.2 --user_pref.off --type CONTOUR --contour.labels.on --path $D/t49/Z.grb | sed -n 's/.*after setScale (1.2): //p')"

echo "## X1 : preferences (palette only, saved in ~/.glGribrc, none in diff mode)"
# A temporary HOME : the real ~/.glGribrc is never read nor written
H1=$W/home1 H2=$W/home2
mkdir -p $H1 $H2/.glGribrc
DB=$G/share/glgrib/glGrib.db
sum0=$(md5sum < $DB)
T0=$D/glob01/lfpw_0_0_0_sfc_0_t.grib2
PR=$D/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2
# 1, 3 : Field::saveOptions, what Ctrl-S calls (Window::saveCurrentPalette), on a field with other options
out=$(cd $W && HOME=$H1 $P save --path $T0 --palette.name viridis --palette.min 250 --palette.max 300 \
        --type CONTOUR --contour.levels 260 270 2>&1)
check "Ctrl-S creates ~/.glGribrc/glGrib.db from the installed one" "Created $H1/.glGribrc/glGrib.db from $DB" \
  "$(echo "$out" | sed -n 1p)"
check "Ctrl-S prints what and where" \
  "Saved the palette of GRIB2 0/0/0 into $H1/.glGribrc/glGrib.db : --palette.name \"viridis\" --palette.min \"250\" --palette.max \"300\"" \
  "$(echo "$out" | sed -n 2p)"
check "Ctrl-S stores the palette only" '--palette.name "viridis" --palette.min "250" --palette.max "300"' \
  "$(sqlite3 $H1/.glGribrc/glGrib.db 'SELECT options FROM GRIB2OPTIONS WHERE discipline = 0 AND parameterCategory = 0 AND parameterNumber = 0;')"
check "Ctrl-S leaves the installed glGrib.db unchanged" "$sum0" "$(md5sum < $DB)"
check "the saved palette is applied back" "type=SCALAR palette=viridis min=250 max=300" \
  "$(cd $W && HOME=$H1 $P pref --path $T0 | cut -d' ' -f1-4)"
check "Ctrl-S on a difference saves nothing" \
  "Cannot save the palette into $H1/.glGribrc/glGrib.db : the palette of a difference is not saved" \
  "$(cd $W && HOME=$H1 $P save --diff.on --path $T0 $T0 2>&1)"
check "Ctrl-S without a writable home : message, no abort" \
  "Cannot save the palette into /nonexistent/.glGribrc/glGrib.db : cannot create /nonexistent/.glGribrc: Permission denied|0" \
  "$(cd $W && HOME=/nonexistent $P save --path $T0 2>&1)|$?"
# 2 : old entries of a user database (the installed glGrib.db of master) : only --palette.* applied
git -C $G show 18049ab8:share/glgrib/glGrib.db > $H2/.glGribrc/glGrib.db
check "old entry of prmsl (--type CONTOUR, levels) : SCALAR, its --palette.colors only" "type=SCALAR palette=default colors=1" \
  "$(cd $W && HOME=$H2 $P pref --path $PR | awk '{ print $1, $2, $5 }')"
# An old entry with geometry and vector options, as master's 192/128/235 and SURFAOSIP
sqlite3 $H2/.glGribrc/glGrib.db "UPDATE GRIB2OPTIONS SET options = '--geometry.triangle_strip.off --vector.arrow.color \"#00ff00ff\" --palette.name \"magma\"' WHERE discipline = 0 AND parameterCategory = 0 AND parameterNumber = 0;"
check "old entry with --geometry and --vector options : palette only" "palette=magma triangle_strip=1 arrow=#ffffffff" \
  "$(cd $W && HOME=$H2 $P pref --path $T0 | awk '{ print $2, $6, $7 }')"
check "an option given wins over the preference" "palette=magma min=253.15" \
  "$(cd $W && HOME=$H1 $P pref --path $T0 --palette.name magma --palette.min 253.15 | cut -d' ' -f2-3)"
# 4 : no preferences in diff mode
check "diff of two temperatures : no preferences (default palette)" "type=SCALAR palette=default" \
  "$(cd $W && HOME=$H1 $P pref --diff.on --path $T0 $T0 | cut -d' ' -f1-2)"
TD="--field[0].diff.on --field[0].path $D/interp/01.grb $D/interp/36.grb --field[0].scale 1.01 --view.lon 2 --view.lat 46.7 --view.fov 5"
HOME=$H1 render diff_pref $TD
HOME=$H1 render diff_nopref $TD $NP
check "diff rendered with and without user_pref : same image" same "$(ndiff diff_pref diff_nopref)"
# 5 : the installed database holds palettes only
check "installed glGrib.db : no option other than --palette.*" 0 \
  "$(sqlite3 $DB 'SELECT options FROM CLNOMA2OPTIONS UNION ALL SELECT options FROM GRIB2OPTIONS;' \
     | tr ' ' '\n' | grep '^--' | grep -vc '^--palette\.')"
check "installed glGrib.db : no CLNOMA = diff, no prmsl entry" 0 \
  "$(sqlite3 $DB "SELECT COUNT(*) FROM CLNOMA2OPTIONS WHERE CLNOMA IN ('diff', 'MSLPRESSURE');")$(sqlite3 $DB 'SELECT COUNT(*) FROM GRIB2OPTIONS WHERE discipline = 0 AND parameterCategory = 3 AND parameterNumber = 1;' | sed 's/^0$//')"
check "prmsl with the installed glGrib.db : SCALAR, default palette" "type=SCALAR palette=default" \
  "$(cd $W && HOME=$H1 $P pref --path $PR | cut -d' ' -f1-2)"

echo
echo "$fail failure(s)"
\rm -rf $W
exit $fail
