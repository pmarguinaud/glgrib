#!/bin/bash
# Figures of ANIMATION.md, made with glgrib (EGL) of this source tree
# Run from the top of the source tree : share/doc/animation/tools/figures.sh
# REF : directory of the reference images of the tests (TEST_*.png of travelling and interpolation)

set -u

G=$(pwd)
T=$G/share/doc/animation/tools
D=$G/share/glgrib/testdata
F=${FIG:-$G/share/doc/animation/fig}
REF=${REF:-$G/../merge-render/options-fixes}
W=${TMPDIR:-/tmp}/glgrib-animation-fig.$$
mkdir -p $W $F

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

GLGRIB="$G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png"

# Montages are written with 8 bits per channel : xelatex does not show 16-bit PNG
M8="-depth 8"

montage $M8 -label "frame 0" $REF/travelling/TEST_0000.png -label "frame 35" $REF/travelling/TEST_0035.png \
  -label "frame 71 (last)" $REF/travelling/TEST_0071.png -tile 3x1 -geometry 300x300+6+6 -pointsize 18 \
  PNG24:$F/travel_test.png
montage $M8 -label "frame 0" $REF/interpolation/TEST_0000.png -label "frame 71 (last)" $REF/interpolation/TEST_0071.png \
  -tile 2x1 -geometry 420x420+6+6 -pointsize 20 PNG24:$F/interp_test.png

V="--field[0].path $D/wind+temp/glob025/P900WIND.U.PHYS.grb $D/wind+temp/glob025/P900WIND.V.PHYS.grb"
V="$V $D/wind+temp/glob025/P020WIND.U.PHYS.grb $D/wind+temp/glob025/P020WIND.V.PHYS.grb"
V="$V --field[0].type VECTOR --view.lon 2 --view.lat 46 --view.fov 10 --coast.on --render.width 600 --render.height 600"
mkdir -p $W/v1 $W/v2
(cd $W/v1 && $GLGRIB $V --scene.interpolation.on --scene.interpolation.frames 2 > out.txt 2>&1)
(cd $W/v2 && $GLGRIB $V > out.txt 2>&1)
montage $M8 -label "no interpolation" $W/v2/TEST_0000.png -label "interpolation.on, frame 0 (slot 0)" $W/v1/TEST_0000.png \
  -tile 2x1 -geometry 450x450+6+6 -pointsize 20 PNG24:$F/vector_interp.png

mkdir -p $W/l1
(cd $W/l1 && $GLGRIB --render.width 1000 --render.height 500 --view.projection LATLON --view.fov 36.5 \
   --field[0].path $D/t850.grb --field[0].palette.name cold_hot --field[0].user_pref.off \
   --field[1].path $D/z500.grb --field[1].type CONTOUR --field[1].palette.colors yellow --field[1].user_pref.off \
   --coast.on --coast.lines.color white --grid.on --grid.color white \
   --scene.light.on --scene.light.lon 0 --scene.light.lat 0 > out.txt 2>&1)
convert $W/l1/TEST_0000.png -resize 800x $M8 PNG24:$F/light_layers.png

python3 -I $T/sunplot.py $F/sun_error.png

rm -rf $W
