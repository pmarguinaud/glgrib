#!/bin/bash
# Draw a field on a gaussian grid with ISOFILL, with the old algorithm (polygons cut on the CPU,
# --field[0].isofill.polygons.on) and with the new one (band chosen per fragment, default).
# By default, two interactive windows (GLFW) side by side : old on the left, new on the right.
#
# usage (from the top of the glgrib tree) :
#   share/doc/isofill/tools/isofill_gauss.sh [-p] [-f FILE] [-n NUMBER | -l "L1 L2 ..."] [-W WIDTH] [-H HEIGHT] [-o OUTDIR]
#     -p         no window : write PNG images (old.png, new.png, both.png) in OUTDIR
#     -f FILE    GRIB file (default : temperature, T1798 reduced gaussian grid, 4.3 M points)
#     -n NUMBER  number of levels, evenly spaced between the min and max of the field (default 10)
#     -l LEVELS  explicit levels (quoted list), instead of -n; the palette spans the levels
#     -W, -H     size of each window or image (default 900 x 700)
#     -o OUTDIR  directory of the images with -p (default isofill_gauss)
#   Extra glgrib options can follow "--", e.g. -- --view.lat 46 --view.lon 2 --view.fov 5
#   In a window : drag with the mouse to rotate, wheel to zoom; close the windows to quit
#   (the two windows are independent).

FILE=share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb
NUMBER=10
LEVELS=""
OUTDIR=isofill_gauss
PNG=0
WIDTH=900
HEIGHT=700

while getopts "pf:n:l:W:H:o:" opt
do
  case $opt in
    p) PNG=1 ;;
    f) FILE=$OPTARG ;;
    n) NUMBER=$OPTARG ;;
    l) LEVELS=$OPTARG ;;
    W) WIDTH=$OPTARG ;;
    H) HEIGHT=$OPTARG ;;
    o) OUTDIR=$OPTARG ;;
    *) sed -n '6,17p' "$0"; exit 1 ;;
  esac
done
shift $((OPTIND - 1))
[ "$1" = "--" ] && shift
EXTRA=("$@")

if [ $PNG = 1 ]
then
  GLGRIB=./bin/glgrib
else
  GLGRIB=./bin/glgrib-glfw
  if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ]
  then
    echo "No display : use -p to write images" >&2
    exit 1
  fi
fi

if [ ! -x $GLGRIB ]
then
  echo "Run this script from the top of the glgrib tree, after make" >&2
  exit 1
fi

if [ -n "$LEVELS" ]
then
  # Palette over the range of the levels, one band width beyond each end
  read -r PMIN PMAX < <(echo $LEVELS | tr ' ' '\n' | sort -g | awk 'NR == 1 {a = $1} NR == 2 {b = $1} {z = y; y = $1}
    END {d1 = (NR > 1) ? b - a : 1; d2 = (NR > 1) ? y - z : 1; print a - d1, y + d2}')
  LEV=(--field[0].isofill.levels $LEVELS --field[0].palette.min "$PMIN" --field[0].palette.max "$PMAX")
else
  LEV=(--field[0].isofill.number "$NUMBER")
fi

# Common options : field, levels, palette, view, decorations
OPTS=(--field[0].path "$FILE" --field[0].type ISOFILL --field[0].user_pref.off
      --field[0].palette.name cold_hot_temp "${LEV[@]}"
      --coast.on --coast.lines.color black --grid.on --colorbar.on
      --view.lat 30 --view.lon 10 --render.width "$WIDTH" --render.height "$HEIGHT"
      "${EXTRA[@]}")

# 1- old algorithm : triangles of one band drawn as they are, the others cut into polygons on the CPU
OLD=(--field[0].isofill.polygons.on)
# 2- new algorithm : one pass, the band of each pixel chosen in the fragment shader
NEW=()

if [ $PNG = 1 ]
then
  mkdir -p "$OUTDIR"
  draw ()
  {
    local name=$1
    shift
    /usr/bin/time -f "$name : %e s, %M KB" $GLGRIB "${OPTS[@]}" "$@" \
      --render.offscreen.on --render.offscreen.frames 1 --render.offscreen.format "$OUTDIR/${name}_%N.png" > /dev/null
    \mv -f "$OUTDIR/${name}_0000.png" "$OUTDIR/$name.png"
    echo "$name : $OUTDIR/$name.png"
  }
  draw old "${OLD[@]}"
  draw new "${NEW[@]}"
  if command -v convert > /dev/null
  then
    convert "$OUTDIR/old.png" "$OUTDIR/new.png" +append "$OUTDIR/both.png"
    echo "both : $OUTDIR/both.png (old left, new right)"
  fi
  exit 0
fi

# Two windows side by side
$GLGRIB "${OPTS[@]}" "${OLD[@]}" --render.title "isofill : old algorithm (polygons)" \
  --render.position.x 0 --render.position.y 0 &
pid_old=$!
$GLGRIB "${OPTS[@]}" "${NEW[@]}" --render.title "isofill : new algorithm (per fragment)" \
  --render.position.x $((WIDTH + 10)) --render.position.y 0 &
pid_new=$!

echo "Two windows : old algorithm (left), new algorithm (right); close them to quit"
wait $pid_old $pid_new
