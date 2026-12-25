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

# Shell script in a window (GLFW on Xvfb) : the palette is changed at slot 0, the slot changes
# at every frame (200 frames at 20 per second), snapshot 2 s later
mkdir -p $W/pal
cat > $W/pal/pal.cmd << 'EOF'
set --field[0].palette.name cold_hot
sleep 2
get --field[0].slot
get --field[0].palette.name
snapshot
close
EOF
out=$(cd $W/pal && timeout 60 xvfb-run -a $G/bin/glgrib-glfw --render.width 300 --render.height 300 $I \
        --field[0].user_pref.off --scene.interpolation.on --scene.interpolation.frames 200 --scene.fps 20 \
        --scene.center.on --shell.on --shell.script pal.cmd 2> /dev/null)
check "palette set by the shell kept across slot changes (slot 0 < s < 1, cold_hot)" "yes cold_hot" \
      "$(echo "$out" | awk '$1 == "--field[0].slot" { s = ($2 > 0) && ($2 < 1) ? "yes" : "no" } $1 == "--field[0].palette.name" { p = $2 } END { print s, p }')"
check "snapshot in colours (mean saturation > 0.1 ; grey palette : 0)" 1 \
      "$(convert $W/pal/snapshot_0000.png -colorspace HSL -channel G -separate -format '%[fx:mean > 0.1]' info: 2>&1)"

echo "## A6 : Ctrl-TAB"
check "toggleRotateLight starts the light rotation (after the first image, AP11)" "1 -1.000" \
      "$(probe 2 togglelight -- --scene.light.on | awk '/scene has/ { r = $NF } $2 == 1 { l = $8 } END { print r, l }')"

echo "## A7 : travelling from the shell"
check "travelling set at frame 4 starts at frame 4, reaches pos2 at frame 8 (great circle, AP16)" \
      "0.000 0.000 30.000 | 59.639 40.789 13.161" \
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

# Number of PNG files written in a new directory by glgrib with these options
nimages ()
{
  local w=$W/n.$RANDOM
  mkdir -p $w
  (cd $w && $GLGRIB --render.width 64 --render.height 64 "$@" > /dev/null 2>&1)
  ls $w | grep -c '\.png$'
}

# Number of pixels that differ between two images
ae ()
{
  local px=$(compare -metric AE "$1" "$2" null: 2>&1)
  echo ${px%% *}
}

# Render one image (200 x 200) in $W/img/$1.png with the options that follow
img ()
{
  local name=$1
  shift
  mkdir -p $W/img/$name
  (cd $W/img/$name && $GLGRIB --render.width 200 --render.height 200 --render.antialiasing.off "$@" > out.txt 2>&1)
  \cp -f $W/img/$name/TEST_0000.png $W/img/$name.png
}

R=$G/scripts/runtest.pl

echo "## AP9 : --render.offscreen.frames 0 = the whole timeline"
check "travelling.frames 5 : 6 images" 6 \
      "$(nimages --render.offscreen.frames 0 --scene.travelling.on --scene.travelling.frames 5 --scene.travelling.pos2.lon 90)"
check "interpolation of 2 files, frames 3 : 4 images" 4 \
      "$(nimages --render.offscreen.frames 0 $I --scene.interpolation.on --scene.interpolation.frames 3)"
check "both : the longer (travelling 2 : 3, interpolation 3 : 4)" 4 \
      "$(nimages --render.offscreen.frames 0 $I --scene.interpolation.on --scene.interpolation.frames 3 \
         --scene.travelling.on --scene.travelling.frames 2 --scene.travelling.pos2.lon 90)"
check "no animation : 1 image" 1 "$(nimages --render.offscreen.frames 0 $I)"
check "timeline of the test interpolation (3 files, frames 2) : 5" "timeline 5" \
      "$(chk 0 timeline -- --field[0].path $D/interp/01.grb $D/interp/36.grb $D/interp/01.grb --scene.interpolation.on --scene.interpolation.frames 2)"
check "tests travelling and interpolation : frames 71, 72 images" 2 \
      "$(grep -E " (travelling|interpolation) +=> " $R | grep -c 'frames 71 .*--render.offscreen.frames 72')"
check "test interpolation : last image at the date of the second file" "2019/07/11_12:00:00" \
      "$(probe 72 -- $I --scene.interpolation.on --scene.interpolation.frames 71 | awk '$2 == 71 { print $NF }')"
check "test travelling : last image at pos2" "90.000 45.000 10.000" \
      "$(probe 72 -- --scene.travelling.on --scene.travelling.frames 71 --scene.travelling.pos1.fov 30 \
         --scene.travelling.pos2.lon 90 --scene.travelling.pos2.lat 45 --scene.travelling.pos2.fov 10 \
         | awk '$2 == 71 { print $4, $5, $6 }')"
check "test offscreen : one cloud layer" 1 \
      "$(grep -E " offscreen +=> " $R | grep -o 'SURFNEBUL' | wc -l)"
check "help of frames" 1 "$($G/bin/glgrib --help-long 2>&1 | grep -c 'frames.*0 : the whole timeline')"

echo "## AP10 : precedence of the animations"
out=$( (cd $W && $GLGRIB --render.width 64 --render.height 64 --render.offscreen.frames 3 --scene.travelling.on \
          --scene.lon_at_hour 12 --scene.rotate_earth.on --scene.light.on --scene.light.rotate.on \
          --scene.light.date 2024/01/01_12:00:00 2>&1) )
check "one warning per pair, at setup (4 pairs, 3 frames)" 4 "$(echo "$out" | grep -c '^Warning')"
check "travelling over lon_at_hour" 1 "$(echo "$out" | grep -c 'travelling overrides --scene.lon_at_hour')"
check "lon_at_hour over rotate_earth" 1 "$(echo "$out" | grep -c 'lon_at_hour overrides --scene.rotate_earth')"
check "date over light.rotate" 1 "$(echo "$out" | grep -c 'date of the light .* overrides --scene.light.rotate')"
check "no warning without conflict" 0 \
      "$( (cd $W && $GLGRIB --render.width 64 --render.height 64 --scene.rotate_earth.on --scene.light.on \
            --scene.light.rotate.on 2>&1) | grep -c '^Warning')"
check "rules in the help (rotate_earth, lon_at_hour, travelling, light.rotate)" 4 \
      "$($G/bin/glgrib --help-long 2>&1 | grep -c 'overridden by\|overrides lon_at_hour')"
check "the date wins over light.rotate (light at the sun, frame 2)" "0.726 -23.059" \
      "$(probe 3 -- --scene.light.on --scene.light.rotate.on --scene.light.date 2024/01/01_12:00:00 | awk '$2 == 2 { print $8, $9 }')"

echo "## AP11 : rotations"
out=$(probe 40 -- --scene.rotate_earth.on --scene.rotate_earth.rate 10 --scene.light.on --scene.light.rotate.on \
        --scene.light.rotate.rate 10)
check "first image not rotated" "0.000 0.000" "$(echo "$out" | awk '$2 == 0 { print $4, $8 }')"
check "rotate_earth turns eastward (view longitude decreases), light westward" "-10.000 -10.000" \
      "$(echo "$out" | awk '$2 == 1 { print $4, $8 }')"
check "longitudes wrapped into [-180, 180) (frame 39 : -390 = -30)" "-30.000 -30.000" \
      "$(echo "$out" | awk '$2 == 39 { print $4, $8 }')"
check "all longitudes in [-180, 180)" 0 \
      "$(echo "$out" | awk '$4 < -180 || $4 >= 180 || $8 < -180 || $8 >= 180 { n++ } END { print n+0 }')"
check "lon_at_hour in [-180, 180) (01:00 UT, hour 0 : -15.0 - eqtime)" yes \
      "$(probe 1 -- --field[0].path $D/interp/01.grb --scene.lon_at_hour 0 | awk '{ print ($4 >= -180 && $4 < 0) ? "yes" : "no " $4 }')"

echo "## AP12 : palette range of an interpolation"
out=$(probe 5 -- $I --field[0].user_pref.off --field[0].palette.name cold_hot --scene.interpolation.on --scene.interpolation.frames 2)
check "range of all the time steps at every frame" "255.56 338.03" \
      "$(echo "$out" | awk '{ for (i = 1; i < NF; i++) if ($i == "palette") print $(i+1), $(i+2) }' | sort -u)"
check "range of the preferences kept (test interpolation)" "253.15 313.15" \
      "$(probe 3 -- $I --field[0].palette.name cold_hot_temp --scene.interpolation.on --scene.interpolation.frames 1 \
         | awk '{ for (i = 1; i < NF; i++) if ($i == "palette") print $(i+1), $(i+2) }' | sort -u)"
check "range given on the command line kept" "260.00 300.00" \
      "$(probe 3 -- $I --field[0].user_pref.off --field[0].palette.name cold_hot --field[0].palette.min 260 \
         --field[0].palette.max 300 --scene.interpolation.on --scene.interpolation.frames 1 \
         | awk '{ for (i = 1; i < NF; i++) if ($i == "palette") print $(i+1), $(i+2) }' | sort -u)"

echo "## AP13 : layers darkened by the light (light at 180 : night over the view)"
H="--field[0].path $D/harmonics/SPEC.+0008.+0004.grb --field[0].type CONTOUR --field[0].palette.colors white"
L="--scene.light.on --scene.light.lon 180"
LP="--scene.light.on --scene.light.lon -138.091 --scene.light.lat 32.736"
img c0 $H
img c1 $H $L
img c2 $H $L --field[0].light.off
check "contours lit" yes "$([ "$(ae $W/img/c0.png $W/img/c1.png)" -gt 500 ] && echo yes || echo no)"
check "contours with --field[0].light.off not lit" 0 "$(ae $W/img/c0.png $W/img/c2.png)"
S="--field[0].path $D/t31c2.4/S015WIND.U.PHYS.grb $D/t31c2.4/S015WIND.V.PHYS.grb --field[0].type STREAM"
img s0 $S
img s1 $S $L
check "streamlines lit" yes "$([ "$(ae $W/img/s0.png $W/img/s1.png)" -gt 500 ] && echo yes || echo no)"
P="--geopoints[0].on --geopoints[0].path $D/geopoints/ssmis_light.nc --geopoints[0].points.palette.name cold_hot"
P="$P --geopoints[0].lon col_4 --geopoints[0].lat col_3 --geopoints[0].val col_5 --view.lat -32.736 --view.lon 41.909"
img p0 $P
img p1 $P $LP
img p2 $P $LP --geopoints[0].light.off
check "geopoints lit" yes "$([ "$(ae $W/img/p0.png $W/img/p1.png)" -gt 500 ] && echo yes || echo no)"
check "geopoints with --geopoints[0].light.off not lit" 0 "$(ae $W/img/p0.png $W/img/p2.png)"
O="--coast.on --grid.on --cities.on --scene.title.on --scene.title.text Title --ticks.labels.on"
img o0 $O
img o1 $O $L
check "overlays (coast, grid, cities, title, ticks) not lit" 0 "$(ae $W/img/o0.png $W/img/o1.png)"
# White landscape, sun at 90E : the terminator crosses the view
T="--landscape.on --landscape.path landscape/white.bmp --scene.light.on --scene.light.lon 90"
img w0 $T
img w1 $T --scene.light.twilight 4
img w2 $T --scene.light.twilight 0
mid () { convert $1 -colorspace gray -fx '(u > 0.2 && u < 0.9) ? 1 : 0' -format '%[fx:round(100*mean)]' info: ; }
m0=$(mid $W/img/w0.png); m1=$(mid $W/img/w1.png)
check "twilight 4 : sharp boundary (pixels between night and day : $m0 % Lambert, $m1 % twilight)" yes \
      "$([ $m1 -lt 3 ] && [ $m0 -gt 15 ] && echo yes || echo no)"
check "twilight 0 = Lambert (default)" 0 "$(ae $W/img/w0.png $W/img/w2.png)"
check "twilight 200 rejected" 1 "$(status --scene.light.twilight 200)"

echo "## AP14 : %N off screen"
mkdir -p $W/n1
echo dummy > $W/n1/TEST_0001.png
(cd $W/n1 && $GLGRIB --render.width 64 --render.height 64 --render.offscreen.frames 3 > /dev/null 2>&1)
(cd $W/n1 && $GLGRIB --render.width 64 --render.height 64 --render.offscreen.frames 3 > /dev/null 2>&1)
check "two runs of 3 frames : TEST_0000 .. 0002, overwritten" "TEST_0000.png TEST_0001.png TEST_0002.png" "$(cd $W/n1 && echo *.png)"
check "the existing TEST_0001.png replaced by the frame" PNG "$(file -b $W/n1/TEST_0001.png | cut -c1-3)"
mkdir -p $W/n2
echo dummy > $W/n2/S_0000.png
(cd $W/n2 && $W/check 2 snapshot -- --render.width 64 --render.height 64 > /dev/null 2>&1)
check "snapshots by hand skip existing files" "S_0000.png S_0001.png S_0002.png" "$(cd $W/n2 && echo *.png)"

echo "## AP16 : travelling path and pace"
TR="--scene.travelling.on --scene.travelling.pos1.fov 30 --scene.travelling.pos2.lon 90 --scene.travelling.pos2.lat 45 --scene.travelling.pos2.fov 10"
check "midpoint on the great circle, geometric zoom (35.264 30.000, sqrt (30 x 10) = 17.321)" "35.264 30.000 17.321" \
      "$(probe 3 -- $TR --scene.travelling.frames 2 | awk '$2 == 1 { print $4, $5, $6 }')"
check "same zoom ratio at every step (30 x 3^(-a) : 22.795, 17.321, 13.161, 10)" "22.795 17.321 13.161 10.000" \
      "$(probe 5 -- $TR --scene.travelling.frames 4 --scene.travelling.pos2.lon 0 --scene.travelling.pos2.lat 0 --scene.travelling.pos2.fov 10 \
         | awk '$2 > 0 { printf ("%s%s", s, $6); s = " " } END { print "" }')"
check "ease.on : smoothstep (a = 0.25 : 0.15625, fov 30 x 3^(-0.15625) = 25.268)" "25.268" \
      "$(probe 2 -- $TR --scene.travelling.frames 4 --scene.travelling.ease.on --scene.travelling.pos2.lon 0 \
         --scene.travelling.pos2.lat 0 | awk '$2 == 1 { print $6 }')"
check "ends kept with ease.on" "0.000 0.000 30.000 | 90.000 45.000 10.000" \
      "$(probe 5 -- $TR --scene.travelling.frames 4 --scene.travelling.ease.on \
         | awk '$2 == 0 { a = $4 " " $5 " " $6 } $2 == 4 { b = $4 " " $5 " " $6 } END { print a " | " b }')"
check "--scene.fps 20 in a window : 2 frames per update 0.1 s apart (view -2, -4)" "-2 -4" \
      "$(probe 3 realtime -- --scene.fps 20 --scene.rotate_earth.on | awk '$2 > 0 { printf ("%s%d", s, $4 - 0.5); s = " " } END { print "" }')"
check "--scene.fps 0 in a window : one frame per update" "-1.000 -2.000" \
      "$(probe 3 realtime -- --scene.rotate_earth.on | awk '$2 > 0 { printf ("%s%s", s, $4); s = " " } END { print "" }')"
check "--scene.fps ignored off screen" "-1.000 -2.000" \
      "$(probe 3 -- --scene.fps 20 --scene.rotate_earth.on | awk '$2 > 0 { printf ("%s%s", s, $4); s = " " } END { print "" }')"

echo "## DP18 : side of the date and the title (window 400 x 200)"
DT="--field[0].path $D/interp/01.grb --scene.date.on --scene.title.on --scene.title.text Title --render.width 400 --render.height 200"
for c in "d0" "d1 --scene.date.side RIGHT --scene.title.side LEFT" "d2 --scene.date.side LEFT" "d3 --scene.title.side RIGHT"
do
  set -- $c
  n=$1
  shift
  mkdir -p $W/img/$n
  (cd $W/img/$n && $GLGRIB $DT "$@" > out.txt 2>&1)
done
check "defaults : date RIGHT, title LEFT (same image)" 0 "$(ae $W/img/d0/TEST_0000.png $W/img/d1/TEST_0000.png)"
check "--scene.date.side LEFT moves the date" yes \
      "$([ "$(ae $W/img/d0/TEST_0000.png $W/img/d2/TEST_0000.png)" -gt 10 ] && echo yes || echo no)"
check "--scene.title.side RIGHT moves the title" yes \
      "$([ "$(ae $W/img/d0/TEST_0000.png $W/img/d3/TEST_0000.png)" -gt 10 ] && echo yes || echo no)"
check "side UP rejected" 1 "$(status --scene.date.side UP)"

echo
echo "$fail failure(s)"
\rm -rf $W
exit $fail
