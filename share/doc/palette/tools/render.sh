#!/bin/bash
# Images of PALETTE.md, made with glgrib (EGL) of this source tree
# Run from the top of the source tree : share/doc/palette/tools/render.sh [CASE...]

set -u

G=$(pwd)
D=$G/share/glgrib/testdata
F=${FIG:-$G/share/doc/palette/fig}
W=${TMPDIR:-/tmp}/glgrib-palette.$$
mkdir -p $W $F

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

T850="--field[0].path $D/t850.grb --field[0].user_pref.off"
VIEW="--view.projection LATLON --view.lat 46.7 --view.lon 15 --view.fov 15 --coast.on --coast.lines.color black --render.width 1000 --render.height 600"

run ()
{
  local name=$1
  shift
  echo "== $name"
  (cd $W && rm -f TEST_*.png && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png "$@" 2>&1 | tail -3)
  if [ -f $W/TEST_0000.png ]
  then
    mv $W/TEST_0000.png $F/$name.png
  else
    echo "no image ($name)"
  fi
}

CASES=${*:-"fixed_bar fixed_bar_linear ncolors_scalar ncolors_isofill rainbow rainbow_direct format_s format_long stream_fixed vector_fixed"}

for c in $CASES
do
  case $c in
    fixed_bar)
      # Fixed palette with uneven thresholds, linear.on off : colours drawn
      # with equal heights, labels at their value
      run $c $T850 $VIEW --colorbar.on --field[0].palette-{ --colors blue cyan yellow red --values 250 270 275 280 300 --fixed.on }- ;;
    fixed_bar_linear)
      run $c $T850 $VIEW --colorbar.on --field[0].palette-{ --colors blue cyan yellow red --values 250 270 275 280 300 --fixed.on --linear.on }- ;;
    ncolors_scalar)
      # 5 colours of jet over 250 .. 300 : raster (shader, rounding)
      run $c $T850 $VIEW --colorbar.on --field[0].palette-{ --name jet --ncolors 6 --min 250 --max 300 }- ;;
    ncolors_isofill)
      # Same palette, isofill (getColor, truncation) with levels every 10 K
      run $c $T850 $VIEW --colorbar.on --field[0].type ISOFILL --field[0].isofill.levels 260 270 280 290 --field[0].palette-{ --name jet --ncolors 6 --min 250 --max 300 }- ;;
    rainbow)
      # Rainbow from red to blue (indirect, the default) : 5 classes
      run $c $T850 $VIEW --colorbar.on --field[0].palette-{ --colors red blue --values 250 260 270 280 290 300 --rainbow.on }- ;;
    rainbow_direct)
      run $c $T850 $VIEW --colorbar.on --field[0].palette-{ --colors red blue --values 250 260 270 280 290 300 --rainbow.on --rainbow.direct.on }- ;;
    format_s)
      run $c $T850 $VIEW --colorbar.on --colorbar.format %s ;;
    format_long)
      run $c $T850 $VIEW --colorbar.on --colorbar.format %40.30f ;;
    stream_fixed)
      # Streamlines with a fixed palette : thresholds 0 2 4 40
      run $c --field[0].path "$D/data_uv.grib%shortName=\"u\"" "$D/data_uv.grib%shortName=\"v\"" --field[0].user_pref.off \
             --field[0].type STREAM $VIEW --colorbar.on --field[0].palette-{ --colors blue green red --values 0 5 10 40 --fixed.on --linear.on }- ;;
    vector_fixed)
      # Same field, vector norm (shader of the raster, enlight.h)
      run $c --field[0].path "$D/data_uv.grib%shortName=\"u\"" "$D/data_uv.grib%shortName=\"v\"" --field[0].user_pref.off \
             --field[0].type VECTOR --field[0].vector.arrow.off $VIEW --colorbar.on --field[0].palette-{ --colors blue green red --values 0 5 10 40 --fixed.on --linear.on }- ;;
  esac
done

# Figures of the report : two images side by side, with a caption each

pair ()
{
  local out=$1 a=$F/$2.png la=$3 b=$F/$4.png lb=$5
  [ -f $a ] && [ -f $b ] || return 0
  convert \( $a -resize 700x -gravity north -background white -splice 0x34 -font DejaVu-Sans -pointsize 20 -annotate +0+6 "$la" \) \
          \( $b -resize 700x -gravity north -background white -splice 0x34 -font DejaVu-Sans -pointsize 20 -annotate +0+6 "$lb" \) \
          +append $F/$out.png
  \rm -f $a $b
}

pair c7_fixed_bar fixed_bar "fixed palette, linear.off (default)" fixed_bar_linear "same palette, linear.on"
pair c5_ncolors ncolors_scalar "raster (shader: rounding)" ncolors_isofill "isofill (getColor: truncation)"
pair c3_rainbow rainbow "rainbow red to blue (indirect, the default)" rainbow_direct "rainbow.direct.on"
pair c6_stream stream_fixed "streamlines, fixed palette 0 5 10 40" vector_fixed "vector norm, same palette"

rm -rf $W
