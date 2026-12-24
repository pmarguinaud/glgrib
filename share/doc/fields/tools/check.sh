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

echo
echo "$fail failure(s)"
\rm -rf $W
exit $fail
