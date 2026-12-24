#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/animation/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/animation/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-animation-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

for p in probe check
do
  g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/$p.cc -o $W/$p \
      -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends
done

GLGRIB="$G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png"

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

probe ()
{
  (cd $W && $W/probe "$@" 2> /dev/null)
}

chk ()
{
  (cd $W && $W/check "$@" 2> /dev/null)
}

# Exit status of glgrib with these options (1 frame, 64 x 64)
status ()
{
  (cd $W && $GLGRIB --render.width 64 --render.height 64 "$@" > /dev/null 2>&1; echo $?)
}

I="--field[0].path $D/interp/01.grb $D/interp/36.grb"

echo "## A3 : update in the right order"
out=$(probe 6 -- $I --field[0].user_pref.off --field[0].palette.name cold_hot --scene.interpolation.on \
        --scene.interpolation.frames 4 --colorbar.on --scene.light.on --scene.light.date_from_grib.on \
        --scene.lon_at_hour 12)
check "colour bar range = field range at every frame" 0 \
      "$(echo "$out" | awk '$15 != $18 || $16 != $19 { n++ } END { print n+0 }')"
check "sun and view at frame 1 follow the date of frame 1 (09:45)" "35.019 35.019" \
      "$(echo "$out" | awk '$2 == 1 { print $4, $8 }')"
V="--field[0].path $D/wind+temp/glob025/P900WIND.U.PHYS.grb $D/wind+temp/glob025/P900WIND.V.PHYS.grb"
V="$V --field[0].type VECTOR --coast.on --render.width 400 --render.height 400"
mkdir -p $W/t1 $W/t2
(cd $W/t1 && $GLGRIB $V --render.offscreen.frames 3 --scene.travelling.on --scene.travelling.frames 2 \
   --scene.travelling.pos1.fov 30 --scene.travelling.pos2.lon 2 --scene.travelling.pos2.lat 46 \
   --scene.travelling.pos2.fov 5 > out.txt 2>&1)
(cd $W/t2 && $GLGRIB $V --view.lon 2 --view.lat 46 --view.fov 5 > out.txt 2>&1)
px=$(compare -metric AE $W/t1/TEST_0002.png $W/t2/TEST_0000.png null: 2>&1)
check "travelling : last image = view at pos2 (vector sampling, < 100 pixels)" yes \
      "$([ "${px%% *}" -lt 100 ] 2> /dev/null && echo yes || echo "no ($px)")"

echo "## A4 : interpolated fields created only when needed, and resized"
U="--field[0].path $D/wind+temp/glob025/P900WIND.U.PHYS.grb $D/wind+temp/glob025/P900WIND.V.PHYS.grb"
U="$U $D/wind+temp/glob025/P020WIND.U.PHYS.grb $D/wind+temp/glob025/P020WIND.V.PHYS.grb"
U="$U --field[0].type VECTOR --view.lon 2 --view.lat 46 --view.fov 10 --coast.on --render.width 600 --render.height 600"
mkdir -p $W/v1 $W/v2
(cd $W/v1 && $GLGRIB $U --scene.interpolation.on --scene.interpolation.frames 2 > out.txt 2>&1)
(cd $W/v2 && $GLGRIB $U > out.txt 2>&1)
px=$(compare -metric AE $W/v1/TEST_0000.png $W/v2/TEST_0000.png null: 2>&1)
check "interpolated vector field sampled for the view (< 100 pixels)" yes \
      "$([ "${px%% *}" -lt 100 ] 2> /dev/null && echo yes || echo "no ($px)")"
C="--render.offscreen.frames 40 --field[0].path $D/glob025/pl_500_t.grib2 $D/glob025/pl_850_t.grib2"
mkdir -p $W/c1 $W/c2
t1=$( (cd $W/c1 && /usr/bin/time -f "%e" $GLGRIB $C --scene.interpolation.on --scene.interpolation.frames 1 2>&1 > out.txt | tail -1) )
t2=$( (cd $W/c2 && /usr/bin/time -f "%e" $GLGRIB $C 2>&1 > out.txt | tail -1) )
check "40 frames, slot constant after frame 1 : time with interpolation < 1.5 x without ($t1 s, $t2 s)" yes \
      "$(awk -v a=$t1 -v b=$t2 'BEGIN { print (a < 1.5 * b) ? "yes" : "no" }')"
check "options set by the shell kept by the interpolation" "slot 1 palette cold_hot" \
      "$(chk 6 shellfield -- $I --field[0].user_pref.off --scene.interpolation.on --scene.interpolation.frames 2)"

echo "## A6 : Ctrl-TAB"
check "toggleRotateLight starts the light rotation" "1 -2.000" \
      "$(probe 2 togglelight -- --scene.light.on | awk '/scene has/ { r = $NF } $2 == 1 { l = $8 } END { print r, l }')"

echo "## A7 : travelling from the shell"
check "travelling set at frame 4 starts at frame 4, reaches pos2 at frame 8" \
      "0.000 0.000 30.000 | 67.500 33.750 15.000" \
      "$(probe 9 shelltravel | awk '$2 == 4 { a = $4 " " $5 " " $6 } $2 == 7 { b = $4 " " $5 " " $6 } END { print a " | " b }')"
check "travelling set from the shell, last frame at pos2" "90.000 45.000 10.000" \
      "$(probe 9 shelltravel | awk '$2 == 8 { print $4, $5, $6 }')"

echo "## A8 : travelling without fov"
check "positions without fov keep the fov of the view" "20.000 20.000" \
      "$(probe 3 -- --scene.travelling.on --scene.travelling.frames 2 --scene.travelling.pos2.lon 90 \
         | awk '$2 == 0 { a = $6 } $2 == 2 { b = $6 } END { print a, b }')"
mkdir -p $W/f0
(cd $W/f0 && $GLGRIB --render.width 200 --render.height 200 --landscape.on --scene.travelling.on \
   --scene.travelling.frames 2 --scene.travelling.pos2.lon 90 --render.offscreen.frames 3 > out.txt 2>&1)
check "travelling without fov : images not black" yes \
      "$(convert $W/f0/TEST_0002.png -format '%[fx:mean>0.05?1:0]' info: | sed 's/1/yes/;s/^0$/no/')"
check "fov 200 rejected" 1 "$(status --scene.travelling.pos2.fov 200)"

echo "## A9 : sun position (NOAA : 3.55 -14.33, -12.85 0.52, -4.09 -14.88)"
for c in "2024/02/11_12:00:00 3.55 -14.33" "2024/09/22_12:44:00 -12.85 0.52" "2024/11/03_12:00:00 -4.09 -14.88"
do
  set -- $c
  got=$(probe 1 -- --scene.light.on --scene.light.date $1 | awk '{ print $8, $9 }')
  check "sun at $1 within 0.05 deg of NOAA ($got)" yes \
        "$(echo $got | awk -v lon=$2 -v lat=$3 '{ d1 = $1 - lon; d2 = $2 - lat; print (d1 < 0.05 && d1 > -0.05 && d2 < 0.05 && d2 > -0.05) ? "yes" : "no" }')"
done
check "lon_at_hour 12 = longitude of the sun" "166.254 166.254" \
      "$(probe 1 -- --field[0].path $D/interp/01.grb --scene.light.on --scene.light.date_from_grib.on \
         --scene.lon_at_hour 12 | awk '{ print $4, $8 }')"

echo "## A15 : title"
check "title string kept between frames" "title 'Temperature' date ''" \
      "$(chk 3 strings -- --field[0].path $D/interp/01.grb --scene.title.on --scene.title.text Temperature)"

echo "## A16 : date of the scene"
check "date of the current field (field 1 selected)" "2019/07/11_12:00:00" \
      "$(probe 1 -- --field[0].path $D/interp/01.grb --field[1].path $D/interp/36.grb \
         --scene.select.field_rank 1 | awk '{ print $NF }')"
check "default date format" "date '2019/07/10_01:00:00'" \
      "$(chk 1 strings -- --field[0].path $D/interp/01.grb --scene.date.on | sed 's/.*\(date\)/\1/')"
check "--scene.date.format" "date '10/07/2019 01h'" \
      "$(chk 1 strings -- --field[0].path $D/interp/01.grb --scene.date.on --scene.date.format '%d/%m/%Y %Hh' \
         | sed 's/.*\(date\)/\1/')"
check "--scene.date.x, .y, .a accepted" 0 \
      "$(status --field[0].path $D/interp/01.grb --scene.date.on --scene.date.x 0 --scene.date.y 1 --scene.date.a NW)"

echo "## A17 : code"
check "no undefined getters in Scene.h" 0 \
      "$(grep -c 'getGridColorOptions\|getColorBarOptions\|getTextOptions\|getDateOptions\|getLightOptions\|getTitleOptions' $G/include/glGrib/Scene.h)"
check "no lightCol in the shaders" 0 "$(cat $G/src/glGrib/shaders/*/*.h $G/src/glGrib/shaders/src/* | grep -c lightCol)"
check "one Lambert formula (light.h)" 1 "$(cat $G/src/glGrib/shaders/*/*.h $G/src/glGrib/shaders/src/* | grep -c 'max (dot (normal, lightDir)')"
check "help of night" 1 "$($G/bin/glgrib --help-long 2>&1 | grep -c 'Fraction of light during the night')"
check "night 2 rejected" 1 "$(status --scene.light.night 2)"
check "lon_at_hour 25 rejected" 1 "$(status --scene.lon_at_hour 25)"
check "lon_at_hour -1 accepted" 0 "$(status --scene.lon_at_hour -1)"

echo
echo "$fail failure(s)"
\rm -rf $W
exit $fail
