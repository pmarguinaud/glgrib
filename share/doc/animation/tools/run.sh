#!/bin/bash
# Reproduce the findings of ANIMATION.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/animation/tools/run.sh

set -u

G=$(pwd)
T=$G/share/doc/animation/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-animation.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# probe.cc uses Batch, which lives in the EGL backend plugin
g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

P=$W/probe
GLGRIB="$G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png"

section ()
{
  echo
  echo "### $*"
}

probe ()
{
  (cd $W && $P "$@" > probe.out 2>&1; status=$?; grep -v '^$' probe.out; \
   [ $status -ne 0 ] && echo "   probe: exit status $status")
}

section "A1: travelling of the test 'travelling' (72 frames, travelling.frames 100 by default)"
probe 72 -- --scene.travelling.on --scene.travelling.pos1.lon 0 --scene.travelling.pos1.lat 0 \
  --scene.travelling.pos1.fov 30 --scene.travelling.pos2.lon 90 --scene.travelling.pos2.lat 45 \
  --scene.travelling.pos2.fov 10 | sed -n '1p;71,72p'

section "A1: interpolation of the test 'interpolation' (72 frames, interpolation.frames 200)"
probe 72 -- --field[0].path $D/interp/01.grb $D/interp/36.grb --scene.interpolation.on \
  --scene.interpolation.frames 200 | sed -n '1p;72p'

section "A1: travelling over 4 frames : 5 images to reach pos2"
probe 6 -- --scene.travelling.on --scene.travelling.frames 4 --scene.travelling.pos1.fov 30 \
  --scene.travelling.pos2.lon 90 --scene.travelling.pos2.lat 45 --scene.travelling.pos2.fov 10

section "A2: interpolation, field[1] has one file only"
probe 3 -- --field[0].path $D/interp/01.grb $D/interp/36.grb --field[1].path $D/interp/01.grb \
  --scene.interpolation.on --scene.interpolation.frames 2
(cd $W && $GLGRIB --render.offscreen.frames 3 --field[0].path $D/interp/01.grb $D/interp/36.grb \
   --field[1].path $D/interp/01.grb --scene.interpolation.on --scene.interpolation.frames 2 > out.txt 2>&1)
echo "glgrib: exit status $?"

section "A3: one frame late : the colour bar, the view (lon_at_hour) and the sun (date_from_grib) follow the field of the previous frame"
probe 6 -- --field[0].path $D/interp/01.grb $D/interp/36.grb --field[0].user_pref.off \
  --field[0].palette.name cold_hot --scene.interpolation.on --scene.interpolation.frames 4 \
  --colorbar.on --scene.light.on --scene.light.date_from_grib.on --scene.lon_at_hour 12

section "A4: interpolated vector field : arrows not sampled for the view (pixels different from the same field without interpolation)"
V="--field[0].path $D/wind+temp/glob025/P900WIND.U.PHYS.grb $D/wind+temp/glob025/P900WIND.V.PHYS.grb"
V="$V $D/wind+temp/glob025/P020WIND.U.PHYS.grb $D/wind+temp/glob025/P020WIND.V.PHYS.grb"
V="$V --field[0].type VECTOR --view.lon 2 --view.lat 46 --view.fov 10 --coast.on --render.width 600 --render.height 600"
mkdir -p $W/v1 $W/v2
(cd $W/v1 && $GLGRIB $V --scene.interpolation.on --scene.interpolation.frames 2 > out.txt 2>&1)
(cd $W/v2 && $GLGRIB $V > out.txt 2>&1)
echo "pixels different, frame 0 (slot 0) : $(compare -metric AE $W/v1/TEST_0000.png $W/v2/TEST_0000.png null: 2>&1)"

section "A5: light rotation is ignored when the sun position comes from a date"
probe 3 -- --scene.light.on --scene.light.rotate.on --scene.light.rotate.rate 10 \
  --scene.light.date 2024/06/21_12:00:00
section "A5: light rotation without date"
probe 3 -- --scene.light.on --scene.light.rotate.on --scene.light.rotate.rate 10
section "A5: earth rotation is ignored with lon_at_hour"
probe 3 -- --scene.rotate_earth.on --scene.rotate_earth.rate 10 --scene.lon_at_hour 12 \
  --field[0].path $D/interp/01.grb
section "A5: earth rotation is suspended during a travelling"
probe 5 -- --scene.rotate_earth.on --scene.rotate_earth.rate 10 --scene.travelling.on \
  --scene.travelling.frames 2 --scene.travelling.pos2.lon 40 --scene.travelling.pos1.fov 20 \
  --scene.travelling.pos2.fov 20
section "A5: light moved by hand (setLightPos) with a date : overwritten"
probe 3 lightpos -- --scene.light.on --scene.light.date 2024/06/21_12:00:00

section "A6: Ctrl-TAB (Window::toggleRotateLight) : setSceneOptions drops the light"
probe 2 togglelight -- --scene.light.on

section "A7: travelling given by the shell after 4 frames : jumps to pos2"
probe 8 shelltravel

section "A8: travelling without fov : fov 0, black images"
mkdir -p $W/f0
(cd $W/f0 && $GLGRIB --render.width 200 --render.height 200 --landscape.on --scene.travelling.on \
   --scene.travelling.frames 2 --scene.travelling.pos2.lon 90 --render.offscreen.frames 3 > out.txt 2>&1)
for f in $W/f0/TEST_*.png
do
  echo "$(basename $f) mean intensity $(convert $f -format '%[fx:mean]' info:)"
done

section "A9: sub-solar point, glgrib (probe) and glgrib formula (sun.py)"
for d in 2024/02/11_12:00:00 2024/09/22_12:44:00 2024/11/03_12:00:00
do
  echo "$d $(probe 1 -- --scene.light.on --scene.light.date $d | awk '{print "light", $8, $9}')"
done
python3 -I $T/sun.py table
python3 -I $T/sun.py 2025

section "A10: rotations : the earth turns westward, light and view are never wrapped"
probe 40 -- --scene.light.on --scene.light.rotate.on --scene.light.rotate.rate 10 \
  --scene.rotate_earth.on --scene.rotate_earth.rate 10 | sed -n '1p;40p'

section "A11: interpolation : palette range of each frame (user_pref.off, no min/max)"
probe 5 -- --field[0].path $D/interp/01.grb $D/interp/36.grb --field[0].user_pref.off \
  --field[0].palette.name cold_hot --scene.interpolation.on --scene.interpolation.frames 4 \
  | awk '{print $1, $2, $11, $12, $13, $14, $15, $16}'

section "A12: snapshot numbers : an existing file shifts the numbers"
mkdir -p $W/n
(cd $W/n && touch TEST_0001.png && $GLGRIB --render.width 64 --render.height 64 --render.offscreen.frames 3 > out.txt 2>&1 && ls -s)

section "A13: cost of interpolation (40 frames of glob025, 2 levels)"
mkdir -p $W/c1 $W/c2
C="--render.offscreen.frames 40 --field[0].path $D/glob025/pl_500_t.grib2 $D/glob025/pl_850_t.grib2"
(cd $W/c1 && /usr/bin/time -f "interpolation.on : %e s" $GLGRIB $C --scene.interpolation.on --scene.interpolation.frames 20 2>&1 > out.txt | tail -1)
(cd $W/c2 && /usr/bin/time -f "interpolation.off: %e s" $GLGRIB $C 2>&1 > out.txt | tail -1)

rm -rf $W
