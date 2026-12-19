#!/bin/bash
# Figures of share/doc/string/STRING.md; run from the top of the glgrib tree.
# Frames are written to a work directory (default ./tmp-string), removed at the end.

set -e

FIG=share/doc/string/fig
WORK=${1:-./tmp-string}
GLGRIB=./bin/glgrib

mkdir -p "$FIG" "$WORK"

# scene.text strings are attached to the right side of the window : x goes from 1 - W/H (left
# edge) to 1 (right edge); xpos W H FRAC gives the x of a fraction FRAC of the width
xpos ()
{
  echo "1 - $1 / $2 + $3 * $1 / $2" | bc -l
}

run ()
{
  local out=$1
  shift
  $GLGRIB "$@" --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$WORK/${out}_%N.png" > /dev/null
  mv "$WORK/${out}_0000.png" "$WORK/$out.png"
}

# 1. The five font atlases, same text, same size on screen (cap height about 14 pixels)
for f in 01 02 04 08 16
  do
    run font$f --render.width 700 --render.height 100 \
      --scene.text.on --scene.text.s "Hamburg 1013 hPa  T=-2.5 C  [font $f.bmp]" \
      --scene.text.x $(xpos 700 100 0.05) --scene.text.y 0.5 --scene.text.a W \
      --scene.text.font.bitmap.path fonts/$f.bmp --scene.text.font.bitmap.scale 0.2 \
      --scene.text.font.color.foreground black --scene.text.font.color.background white
    convert "$WORK/font$f.png" -crop 440x40+30+30 -filter point -resize 300% "$WORK/fontc$f.png"
  done
convert "$WORK"/fontc{01,02,04,08,16}.png -append "$FIG/fonts.png"

# 2. Alignments : a "+" (aligned C) marks the anchor of each string
S=() ; X=() ; Y=() ; A=()
i=0
for a in NW N NE W C E SW S SE
  do
    x=$(xpos 900 500 0.$((2 + 3 * (i % 3))))
    y=0.$((8 - 3 * (i / 3)))
    S+=("+" "Align $a") ; X+=($x $x) ; Y+=($y $y) ; A+=(C $a)
    i=$((i+1))
  done
run align --render.width 900 --render.height 500 \
  --scene.text.on --scene.text.s "${S[@]}" --scene.text.x "${X[@]}" --scene.text.y "${Y[@]}" \
  --scene.text.a "${A[@]}" --scene.text.font.bitmap.scale 0.06 \
  --scene.text.font.color.foreground black --scene.text.font.color.background white
cp "$WORK/align.png" "$FIG/align.png"

# 3. Non-ASCII text (UTF-8)
run nonascii --render.width 700 --render.height 120 \
  --scene.text.on --scene.text.s "ASCII : Meteo-France, 25 C" "UTF-8 : Météo-France, 25°C" \
  --scene.text.x $(xpos 700 120 0.05) $(xpos 700 120 0.05) --scene.text.y 0.75 0.35 --scene.text.a W W \
  --scene.text.font.bitmap.scale 0.25 \
  --scene.text.font.color.foreground black --scene.text.font.color.background white
cp "$WORK/nonascii.png" "$FIG/nonascii.png"

# 4. Grid labels (String3D) in the four projections
for p in XYZ LATLON MERCATOR POLAR_NORTH
  do
    run proj_$p --render.width 600 --render.height 600 --landscape.on \
      --grid.on --grid.labels.on --grid.labels.font.color.foreground yellow \
      --view.projection $p --view.lat 30 --view.lon 0 --view.fov 30
  done
convert \( "$WORK/proj_XYZ.png" "$WORK/proj_LATLON.png" +append \) \
        \( "$WORK/proj_MERCATOR.png" "$WORK/proj_POLAR_NORTH.png" +append \) -append \
        -resize 1200x "$FIG/proj.png"

# 5. Labels at the pole : longitude labels put on latitude 90 (and 85 for comparison)
for l in 85 90
  do
    run pole_$l --render.width 600 --render.height 600 --landscape.on \
      --grid.on --grid.labels.on --grid.labels.lat $l --grid.labels.font.color.foreground yellow \
      --view.lat 75 --view.lon 0 --view.fov 12
  done
convert "$WORK/pole_85.png" "$WORK/pole_90.png" +append -resize 1200x "$FIG/pole.png"

# 6. Size on screen : the same city labels at three zooms
for f in 2 4 8
  do
    run zoom_$f --render.width 600 --render.height 600 --landscape.on \
      --cities.on --cities.points.scale 1.01 --cities.points.size.value 2 \
      --cities.labels.on --cities.labels.font.color.foreground red --cities.labels.font.bitmap.scale 0.04 \
      --view.lat 46.7 --view.lon 2 --view.fov $f
  done
convert "$WORK/zoom_2.png" "$WORK/zoom_4.png" "$WORK/zoom_8.png" +append -resize 1500x "$FIG/zoom.png"

# 7. The text test cases (run them first : NAME=... AUTO=1 perl scripts/runtest.pl)
T="text title cities grid_labels hilo contourlabels tickslabels colorbar mapscale"
for t in $T
  do
    convert "test.run/$t/TEST_0000.png" -resize 400x400 -gravity center -background black -extent 400x400 "$WORK/m_$t.png"
  done
convert \( "$WORK"/m_{text,title,cities}.png +append \) \( "$WORK"/m_{grid_labels,hilo,contourlabels}.png +append \) \
        \( "$WORK"/m_{tickslabels,colorbar,mapscale}.png +append \) -append "$FIG/tests.png"

# fig/discard.png was made by hand : the overlap test and cities (--view.lat 50 --view.lon 8
# --view.fov 4), with the original FONT.fs and with the discard on alpha (section 7.1 of STRING.md)

rm -f "$WORK"/*.png
rmdir "$WORK"
