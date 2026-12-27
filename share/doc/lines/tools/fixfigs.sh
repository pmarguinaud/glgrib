#!/bin/bash
# Make the before | after figures of FIXES.md.
# Run from the top of the source tree after the build : share/doc/lines/tools/fixfigs.sh BEFORE
# BEFORE : top of a built source tree with the line code of master
set -u
B=$1
A=$(pwd)
W=${TMPDIR:-/tmp}/glgrib-lines-fixfigs.$$
F=$A/share/doc/lines/fig
mkdir -p $W
S=coastlines/shp
export MESA_SHADER_CACHE_DISABLE=true
img ()
{
  local tree=$1 n=$2
  shift 2
  rm -rf $W/$n; mkdir -p $W/$n
  (cd $W/$n && GLGRIB_PREFIX=$tree $tree/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  cp -f $W/$n/TEST_0000.png $W/$n.png
}
both ()
{
  local n=$1
  shift
  img $B ${n}_before "$@"
  img $A ${n}_after "$@"
}
fig ()
{
  local n=$1 t1=$2 t2=$3
  montage -label "$t1" $W/${n}_before.png -label "$t2" $W/${n}_after.png -tile 2x1 -geometry 380x380+4+4 \
    -pointsize 16 -background white $F/$n.png
  convert $F/$n.png -background white -alpha remove -alpha off -depth 8 -type TrueColor $F/$n.png
}
both fix_n2 --view.lat 45 --view.lon 10 --coast.on --coast.lines.latmin 30 --coast.lines.latmax 60 --grid.on --grid.color '#606060'
fig fix_n2 "before: latmin 30 latmax 60" "after: the same options"
both fix_n4_dateline --coast.on --coast.lines.format shapeline --coast.lines.path $S/GSHHS_h_L1.shp \
    --view.projection LATLON --view.lon 180 --view.lat 65 --view.fov 6
fig fix_n4_dateline "before: shapefile GSHHS_h_L1" "after"
both fix_n4_pole --coast.on --coast.lines.format shapeline --coast.lines.path $S/GSHHS_i_L5.shp \
    --coast.lines.color red --view.projection POLAR_SOUTH --view.lat -90 --view.fov 15 --grid.on --grid.color '#606060'
fig fix_n4_pole "before: shapefile GSHHS_i_L5" "after"
both fix_n10 --landscape.on --coast.on --coast.lines.color '#ff000040' --border.on --border.lines.color '#ffff0040' \
    --view.lat 46.7 --view.lon 2 --view.fov 8
fig fix_n10 "before: colours with alpha 0x40" "after"
rm -rf $W
