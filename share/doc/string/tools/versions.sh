#!/bin/bash
# Scenes of share/doc/string/fig/versions : run from the top of the tree with each build
# (master, text-fixes, text-glyphs) into tmp-cmp/M, tmp-cmp/A, tmp-cmp/B, then
#   python3 share/doc/string/tools/versions.py tmp-cmp share/doc/string/fig/versions
# Render the comparison scenes with the current build into $1 (run from the top of the tree).
# The commands only use options present on master, A and B.

OUT=$1
mkdir -p "$OUT"
G=./bin/glgrib

run ()
{
  local name=$1
  shift
  $G "$@" --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$OUT/${name}_%N.png" > /dev/null 2>&1
  mv "$OUT/${name}_0000.png" "$OUT/$name.png"
}

# scene.text is attached to the right side : x from 1 - W/H to 1
# 600 x 200 window : W/H = 3, left edge at x = -2
run overlap --render.width 600 --render.height 200 \
  --scene.text.on --scene.text.s OVERLAP XXXXXXX --scene.text.x -1.9 -1.8 \
  --scene.text.y 0.5 0.55 --scene.text.a W W --scene.text.font.bitmap.scale 0.2 \
  --scene.text.font.color.foreground white

run cities --render.width 800 --render.height 800 --landscape.on --cities.on \
  --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on \
  --cities.labels.on --cities.labels.font.color.foreground white --cities.labels.font.bitmap.scale 0.04 \
  --view.lat 51.3 --view.lon 6.5 --view.fov 1.5

run title --render.width 800 --render.height 800 --landscape.on \
  --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb \
  --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --scene.title.on

run pole --render.width 600 --render.height 600 --landscape.on \
  --grid.on --grid.labels.on --grid.labels.lat 90 --grid.labels.font.color.foreground yellow \
  --view.lat 75 --view.lon 0 --view.fov 12

run hilo --render.width 1200 --render.height 800 --coast.on --coast.lines.color black \
  --field[0].path share/glgrib/testdata/z500.grb --field[0].type CONTOUR \
  --field[0].palette.colors black --field[0].hilo.on --field[0].hilo.font.color.foreground white \
  --field[0].hilo.font.bitmap.scale 0.03 --landscape.on --view.lat 49 --view.lon 2 --view.fov 10.5 --view.projection POLAR_NORTH

run colorbar --render.width 1200 --render.height 800 --landscape.on \
  --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb \
  --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --colorbar.on
