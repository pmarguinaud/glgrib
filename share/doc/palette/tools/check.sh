#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/palette/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/palette/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-palette-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

fail=0

check ()
{
  local what=$1 expected=$2 got=$3
  if [ "$got" == "$expected" ]
  then
    echo "ok     $what"
  else
    echo "FAILED $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

# Colour given by getColor and by the shader formula to a value
color ()
{
  local case=$1 val=$2
  $W/probe $case 2>&1 | awk -v v=$val '$1 == v { print $3 " " $7; exit }'
}

exception ()
{
  $W/probe $1 2>&1 | grep -q "exception :" && echo exception || echo none
}

echo "## C1 : inconsistent palettes"
check "discrete, value below the first threshold"  "#ff0000ff #ff0000ff"  "$(color discrete 5)"
check "discrete, too many thresholds"               exception              "$(exception discrete_more_values)"
check "fixed, too many thresholds"                  exception              "$(exception fixed_more_values)"
check "fixed without values : no crash"             0                      "$($W/probe fixed_no_values > /dev/null 2>&1; echo $?)"
check "generate.levels without rainbow"             exception              "$(exception generate)"
check "ncolors 1 rejected"                          exception              "$($W/probe ncolors 2>&1 | grep -A3 'ncolors 1' | grep -q exception && echo exception)"

echo "## C2 : colour bar format"
for f in "%s" "%d" "%6.4g %g" "abc"
do
  (cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png \
             --field[0].path $D/t850.grb --colorbar.on --colorbar.format "$f" > out.txt 2>&1)
  check "format '$f' rejected" "1" "$?"
done
for f in "%6.4g" "%40.30f" "%+.2e K" "%.0f%%"
do
  (cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png \
             --field[0].path $D/t850.grb --colorbar.on --colorbar.format "$f" > out.txt 2>&1)
  check "format '$f' accepted" "0" "$?"
done

echo "## C3 : rainbow"
check "rainbow, second class"                       "#ff0080ff #ff0080ff"  "$(color rainbow 1.5)"
check "rainbow, middle class"                       "#ff00ffff #ff00ffff"  "$(color rainbow 2.5)"
check "rainbow with two thresholds, middle"         "#fd00fdff #fd00fdff"  "$(color rainbow2 0.5)"

echo "## C5 : one mapping"
for v in 0.05 0.15 0.3 0.45 0.6 0.7 0.9
do
  got=$($W/probe roundtrunc 2>&1 | awk -v v=$v '$1 == v { print ($3 == $7) ? "same" : "different"; exit }')
  check "getColor and shader agree at $v"           same                   "$got"
done

echo "## C9 : equality"
check "equality takes scale, thresholds, linear"    "0 0 0"                "$($W/probe equal 2>&1 | awk '/ : / { printf ("%s%s", sep, $NF); sep = " " }')"

echo "## C10 : ends of a gradient"
check "gradient black to white, max"                "#ffffffff #ffffffff"  "$(color gradient 100)"
check "cold_hot, max"                               "#ff0000ff #ff0000ff"  "$(color cold_hot 10)"
check "cold_hot, middle"                            "#ffffffff #ffffffff"  "$(color cold_hot 0)"

echo "## C13 : classes narrower than an entry"
check "thin class"                                  "#00ff00ff #00ff00ff"  "$(color thin 0.0015)"
check "options given back unchanged"                "colours #ff0000ff 3, values 5" "$($W/probe options 2>&1 | sed -n 's/^   //p' | tail -1)"

echo "## P10 : reverse"
check "jet reversed"                                "#7f0000ff"            "$($W/probe reverse 2>&1 | sed -n '/jet reversed/,$p' | awk '$1 == 0 { print $3; exit }')"

echo "## C6, C7, C8 : images"
VIEW="--view.projection LATLON --view.lat 46.7 --view.lon 15 --view.fov 15 --render.width 1000 --render.height 600"
img ()
{
  (cd $W && rm -f TEST_*.png && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
}
pixel ()
{
  convert $W/TEST_0000.png -format "%[pixel:p{$1,$2}]" info:
}

# Colour bar 0.05 .. 0.95 of 600 pixels : rows 30 .. 570; field clipped behind
img --field[0].path $D/t850.grb --field[0].user_pref.off $VIEW --colorbar.on --view.clip.xmin 0.15 \
    --field[0].palette-{ --colors blue cyan yellow red --values 250 270 275 280 300 --fixed.on --linear.on }-
check "linear bar, top row 28 outside"              "srgb(0,0,0)"          "$(pixel 85 28)"
check "linear bar, top row 31 inside"               "srgb(255,0,0)"        "$(pixel 85 31)"
check "linear bar, bottom row 569 inside"           "srgb(0,0,255)"        "$(pixel 85 569)"

img --field[0].path $D/t850.grb --field[0].user_pref.off $VIEW --colorbar.on --view.clip.xmin 0.15 \
    --field[0].palette-{ --colors blue cyan yellow red --values 250 270 275 280 300 --fixed.on }-
# 277.5 K : 55 % of the height, row 600 - (30 + 0.55 * 540) = 273
check "non-linear bar, yellow at 277.5 K"           "srgb(255,255,20)"      "$(pixel 85 273)"
# 285 K : 70 %, row 192 ; 260 K : 20 %, row 462
check "non-linear bar, red at 285 K"                "srgb(255,0,0)"        "$(pixel 85 192)"
check "non-linear bar, blue at 260 K"               "srgb(0,0,255)"        "$(pixel 85 462)"

img --field[0].path $D/t850.grb --field[0].user_pref.off $VIEW --colorbar.on --colorbar.frame.on --colorbar.frame.color white \
    --view.clip.xmin 0.15 --colorbar.frame.width 0.01 --field[0].palette.name jet
check "frame, left of the bar"                      "srgb(255,255,255)"    "$(pixel 45 300)"

rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
