#!/bin/bash
# Figures of RESOLUTION.md (fig/), with the glgrib of this tree; run from the top of the tree
# after the build : share/doc/lines-resolution/tools/figures.sh
set -e
G=$(pwd)
F=$G/share/doc/lines-resolution/fig
W=${TMPDIR:-/tmp}/glgrib-lines-resolution-fig.$$
mkdir -p $W $F
export GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true GLGRIB_LINES_LOG=1
LINES="--landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lakes.on --coast.lines.color black
       --border.on --border.lines.color red --rivers.on --rivers.lines.color blue --render.width 600 --render.height 600"
img ()
{
  local out=$1; shift
  (cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format $out.png $LINES "$@" 2>&1 \
     | grep '^Lines:' | sed "s|^|$out |" >> $W/log.txt)
}
# Same place (Gulf of Morbihan), four zooms, auto
AUTO="--coast.lines.resolution auto --border.lines.resolution auto --rivers.lines.resolution auto"
for f in 20 3 0.6 0.12
  do
    img zoom_$f $AUTO --view.lon -2.85 --view.lat 47.55 --view.fov $f
  done
montage -label '%t' $W/zoom_20.png $W/zoom_3.png $W/zoom_0.6.png $W/zoom_0.12.png -tile 4x1 -geometry 300x300+4+4 $F/zoom.png
# fov 4.5 (3.1 km/pixel) : l, i (auto), h
for r in l i h
  do
    img res_$r --coast.lines.resolution $r --border.lines.resolution $r --rivers.lines.resolution $r --view.lon -4 --view.lat 48 --view.fov 4.5
    convert $W/res_$r.png -crop 300x300+150+150 +repage $W/crop_$r.png
  done
montage $W/crop_l.png $W/crop_i.png $W/crop_h.png -tile 3x1 -geometry 300x300+4+4 $F/threshold.png
# Plane projection, local zoom : the box of the view read (h)
img latlon $AUTO --view.projection LATLON --view.lon 12 --view.lat 43 --view.fov 0.4
convert $W/latlon.png -resize 300x300 $F/latlon.png
# 8-bit RGB without alpha (xelatex draws 16-bit montages blank)
for f in zoom threshold latlon
  do
    convert $F/$f.png -background white -alpha remove -alpha off -depth 8 PNG24:$F/$f.png
  done
cat $W/log.txt
[ -z "${KEEP:-}" ] && \rm -rf $W
exit 0
