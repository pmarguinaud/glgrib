#!/bin/bash
# Scenes of share/doc/string/fig/results : master against the final version (text-unicode).
# usage : results.sh M|F OUTDIR, run from the top of the tree with the master build (M) or
# the final build (F), then
#   python3 share/doc/string/tools/results.py OUTDIR share/doc/string/fig/results
# where OUTDIR holds M/ and F/.
# Sizes of the labels on the map : master draws them 500 x scale pixels high, the final
# version scale x window height; at 800 pixels, the scales of F are those of M x 500 / 800.

V=$1
OUT=$2/$V
mkdir -p "$OUT"
G=./bin/glgrib

run ()
{
  local name=$1
  shift
  $G "$@" --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$OUT/${name}_%N.png" > /dev/null 2>&1
  \mv -f "$OUT/${name}_0000.png" "$OUT/$name.png"
}

# Scale of the labels on the map for a window of 800 pixels
lab ()
{
  if [ "$V" = "M" ]
  then
    echo "$1"
  else
    python3 -c "print ($1 * 500 / 800)"
  fi
}

# scene.text is attached to the right side : x from 1 - W/H to 1

# Non-ASCII text (900 x 260 : left edge at x = -2.46)
run unicode --render.width 900 --render.height 260 \
  --scene.text.on --scene.text.s "Météo-France, 25°C" "Łódź, Δp ≥ 5 hPa" \
  --scene.text.x -2.4 -2.4 --scene.text.y 0.7 0.3 --scene.text.a W W --scene.text.font.bitmap.scale 0.15 \
  --scene.text.font.color.foreground black --scene.text.font.color.background white

# Large text (180 pixels)
run large --render.width 1200 --render.height 300 \
  --scene.text.on --scene.text.s "Wind 25 m/s" --scene.text.x -2.9 --scene.text.y 0.5 --scene.text.a W \
  --scene.text.font.bitmap.scale 0.6 \
  --scene.text.font.color.foreground black --scene.text.font.color.background white

# Small text (10 pixels)
run small --render.width 400 --render.height 300 \
  --scene.text.on --scene.text.s "Geopotential 500 hPa" "Temperature (K) at 850 hPa" "Wind gusts, max 31 m/s" \
  --scene.text.x -0.3 -0.3 -0.3 --scene.text.y 0.6 0.5 0.4 --scene.text.a W W W \
  --scene.text.font.bitmap.scale 0.033 \
  --scene.text.font.color.foreground black --scene.text.font.color.background white

# Default fonts : title, colour bar, grid labels
run default --render.width 1200 --render.height 800 --landscape.on \
  --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb \
  --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 \
  --scene.title.on --colorbar.on --grid.on --grid.labels.on --view.lat 30 --view.lon 10

# High/low labels
run hilo --render.width 1200 --render.height 800 --coast.on --coast.lines.color black \
  --field[0].path share/glgrib/testdata/z500.grb --field[0].type CONTOUR \
  --field[0].palette.colors black --field[0].hilo.on --field[0].hilo.font.color.foreground white \
  --field[0].hilo.font.bitmap.scale $(lab 0.03) --landscape.on --view.lat 49 --view.lon 2 --view.fov 10.5 \
  --view.projection POLAR_NORTH

# Overlapping city labels
CITIES="--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1
  --cities.points.size.variable.on --cities.labels.on --cities.labels.font.color.foreground white"
run cities --render.width 800 --render.height 800 $CITIES \
  --cities.labels.font.bitmap.scale $(lab 0.04) --view.lat 51.3 --view.lon 6.5 --view.fov 1.5

# Background : box (master), halo (final)
HALO=""
[ "$V" = "F" ] && HALO="--cities.labels.font.halo.width 0.12"
run halo --render.width 800 --render.height 800 $CITIES \
  --cities.labels.font.color.background black $HALO \
  --cities.labels.font.bitmap.scale $(lab 0.04) --view.lat 51.3 --view.lon 6.5 --view.fov 1.5

# Collision handling (final only)
EUROPE="$CITIES --cities.labels.population_min 300000 --cities.labels.font.color.background black
  --view.lat 48 --view.lon 8 --view.fov 6"
[ "$V" = "F" ] && EUROPE="$EUROPE --cities.labels.font.halo.width 0.12"
run europe --render.width 800 --render.height 800 $EUROPE --cities.labels.font.bitmap.scale $(lab 0.04)
if [ "$V" = "F" ]
then
  run collision --render.width 800 --render.height 800 $EUROPE --cities.labels.font.bitmap.scale $(lab 0.04) \
    --cities.labels.collision.on
fi

# Size of the window : the same scene at 400 and 1200 pixels
for W in 400 1200
do
  run window$W --render.width $W --render.height $W $CITIES \
    --cities.labels.font.bitmap.scale $(lab 0.04) --view.lat 51.3 --view.lon 6.5 --view.fov 3
done

# Labels at the pole
run pole --render.width 800 --render.height 800 --landscape.on \
  --grid.on --grid.labels.on --grid.labels.lat 90 --grid.labels.font.color.foreground yellow \
  --view.lat 75 --view.lon 0 --view.fov 12
