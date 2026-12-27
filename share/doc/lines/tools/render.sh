#!/bin/bash
# Make the figures of LINES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/lines/tools/render.sh

set -u

G=$(pwd)
F=$G/share/doc/lines/fig
S=$G/share/glgrib/coastlines/shp
W=${TMPDIR:-/tmp}/glgrib-lines-fig.$$
mkdir -p $W $F

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# img NAME options... : render $W/NAME.png
img ()
{
  local n=$1
  shift
  mkdir -p $W/$n
  (cd $W/$n && $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  cp $W/$n/TEST_0000.png $W/$n.png
}

# fig NAME files... : side by side, labelled with the titles given as "file:title"
fig ()
{
  local n=$1
  shift
  local args=()
  for a in "$@"
  do
    args+=(-label "${a#*:}" "$W/${a%%:*}.png")
  done
  montage "${args[@]}" -tile ${#}x1 -geometry 380x380+4+4 -pointsize 16 -background white $F/$n.png
  convert $F/$n.png -background white -alpha remove -alpha off -depth 8 -type TrueColor $F/$n.png
}

# N1, N4 : Antarctica
img ant_bin --landscape.on --coast.on --coast.lakes.on --coast.lines.color red \
    --view.projection POLAR_SOUTH --view.lat -90 --view.fov 30
img ant_shp --coast.on --coast.lines.format shapeline --coast.lines.path $S/GSHHS_i_L5.shp \
    --coast.lines.color red --view.projection POLAR_SOUTH --view.lat -90 --view.fov 15 \
    --grid.on --grid.color '#606060'
fig n1_antarctica "ant_bin:--coast.on --coast.lakes.on" "ant_shp:shapefile GSHHS_i_L5 as coast"

# N2 : selection
img sel_lat --coast.on --coast.lines.latmin 30 --coast.lines.latmax 60 \
    --view.projection LATLON --grid.on --grid.color '#606060'
img sel_all --coast.on --coast.lines.lonmin -180 --coast.lines.lonmax 180 \
    --coast.lines.latmin 30 --coast.lines.latmax 60 --view.projection LATLON --grid.on --grid.color '#606060'
fig n2_selection "sel_lat:latmin 30 latmax 60" "sel_all:same + lonmin -180 lonmax 180"

# N4 : date line
img dl_shp --coast.on --coast.lines.format shapeline --coast.lines.path $S/GSHHS_h_L1.shp \
    --view.projection LATLON --view.lon 180 --view.lat 65 --view.fov 6
img dl_bin --coast.on --view.projection LATLON --view.lon 180 --view.lat 65 --view.fov 6
fig n4_dateline "dl_shp:shapefile GSHHS_h_L1" "dl_bin:GSHHG gshhs_h.b (default)"

# N11 : width
V="--landscape.on --coast.on --coast.lines.color red --border.on --border.lines.color yellow"
img w800  $V --view.lat 46.7 --view.lon 2 --view.fov 8
img w2400 $V --view.lat 46.7 --view.lon 2 --view.fov 8 --render.width 2400 --render.height 2400
convert $W/w800.png -crop 300x300+250+250 $W/w800c.png
convert $W/w2400.png -crop 900x900+750+750 -resize 300x300 $W/w2400c.png
fig n11_width "w800c:800 x 800" "w2400c:2400 x 2400, reduced"

# N12 : far side of the globe
img far --coast.on --border.on --border.lines.color red --view.lon 180 --grid.on --grid.color '#404040'
img near --coast.on --border.on --border.lines.color red --view.lon 180 --grid.on --grid.color '#404040' \
    --landscape.on --landscape.color '#202040'
fig n12_farside "far:XYZ, lon 180, no landscape" "near:same with a landscape"

rm -rf $W
