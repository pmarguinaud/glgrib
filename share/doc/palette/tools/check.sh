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

echo "## P9 : stored palettes"
p9 () { $W/probe p9 2>&1 | sed -n "/$1/,/^\$/p" | awk -v v=$2 '$1 == v { print $3 " " $7; exit }'; }
check "blue_red_5 classes : 0.5 first colour"          "#82cafcff #82cafcff"  "$(p9 'blue_red_5 : classes$' 0.5)"
check "blue_red_5 classes : 1.5 second colour"         "#cce5e5ff #cce5e5ff"  "$(p9 'blue_red_5 : classes$' 1.5)"
check "blue_red_5 classes : 2.5 transparent"           "#00000000 #00000000"  "$(p9 'blue_red_5 : classes$' 2.5)"
check "blue_red_5 classes : 4.5 last colour"           "#ff7f0eff #ff7f0eff"  "$(p9 'blue_red_5 : classes$' 4.5)"
check "blue_red_5 classes, user values : 10 in 8..16"  "#ff7f0eff #ff7f0eff"  "$(p9 'user values' 10)"
check "blue_red_5 gradient.on : a mix at 1.5"          yes \
      "$(p9 'blue_red_5 : gradient' 1.5 | awk '$1 != "#cce5e5ff" && $1 != "#82cafcff" {print "yes"}')"
check "red to transparent : red, half transparent"     yes \
      "$(p9 'premultiplied' 0.5 | awk '$1 ~ /^#ff0000/ {print "yes"}')"
check "kind : 198 classes, 141 gradients"              "classes|198 gradient|141" \
      "$(sqlite3 $G/share/glgrib/glGrib.db 'SELECT kind, COUNT(*) FROM PALETTES GROUP BY kind;' | tr '\n' ' ' | sed 's/ $//')"
check "blue_red1_11, blue_red1_15 removed"             0 \
      "$(sqlite3 $G/share/glgrib/glGrib.db "SELECT COUNT(*) FROM PALETTES WHERE name IN ('blue_red1_11', 'blue_red1_15');")"
mkdir -p $W/olddb/share/glgrib
\cp -f $G/share/glgrib/glGrib.db $W/olddb/glGrib.db
sqlite3 $W/olddb/glGrib.db 'ALTER TABLE PALETTES DROP COLUMN kind;'
check "glGrib.db of the user without kind : gradient"  yes \
      "$(cd $W/olddb && GLGRIB_PREFIX=$W/olddb $W/probe p9 2>&1 | sed -n '/blue_red_5 : classes$/,/^$/p' | awk '$1 == 1.5 && $3 != "#cce5e5ff" {print "yes"; exit}')"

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

echo "## Decision P4 : no built-in palettes"
check "cold_hot_temp rejected"                      exception              "$(exception cold_hot_temp)"
check "cloud rejected"                              exception              "$(exception cloud)"
(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png \
           --field[0].path $D/t850.grb --field[0].palette.name cold_hot_temp > out.txt 2>&1)
check "glgrib, cold_hot_temp : exit status"         1                      "$?"
check "glgrib, cold_hot_temp : message"             yes                    "$(grep -q 'unknown palette cold_hot_temp : not in table PALETTES of glGrib.db' $W/out.txt && echo yes)"
check "no palette name left in glGrib.db options"   0                      "$(sqlite3 $G/share/glgrib/glGrib.db "SELECT COUNT (*) FROM (SELECT OPTIONS FROM CLNOMA2OPTIONS UNION ALL SELECT OPTIONS FROM GRIB2OPTIONS) WHERE OPTIONS LIKE '%cold_hot_temp%' OR OPTIONS LIKE '%name cloud %' OR OPTIONS LIKE '%\"cloud\"%'")"
check "glGrib.db is a file"                         file                   "$(test -f $G/share/glgrib/glGrib.db -a ! -L $G/share/glgrib/glGrib.db && echo file)"
# Tables of default, cold_hot and cloud_auto (ncolors 256 and 5, reversed or not) : the
# reference p4-tables.ref was made with the colours built in, before P4
check "default, cold_hot, cloud_auto : same tables" same                   "$($W/probe tables 2>&1 | cmp -s - $T/p4-tables.ref && echo same)"
# The three palettes come from glGrib.db : a copy without the row, in the current directory
# (searched first by Resolve), gives an error
for p in default cold_hot cloud_auto
do
  mkdir -p $W/db-$p
  \cp -f $G/share/glgrib/glGrib.db $W/db-$p/glGrib.db
  sqlite3 $W/db-$p/glGrib.db "DELETE FROM PALETTES WHERE name = '$p';"
  [ $p == default ] && name="" || name="--field[0].palette.name $p"
  (cd $W/db-$p && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png \
             --field[0].path $D/t850.grb --field[0].user_pref.off $name > out.txt 2>&1)
  check "$p from glGrib.db : error without the row" yes "$(grep -qi "unknown palette $p : not in table PALETTES of glGrib.db" $W/db-$p/out.txt && echo yes)"
done
# Diff mode (--diff.path) : same image as the difference drawn with cold_hot, and an error
# when cold_hot is not in glGrib.db
diffimg ()
{
  (cd $1 && rm -f TEST_*.png && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png "${@:2}" > out.txt 2>&1)
}
I1=$D/interp/01.grb
I2=$D/interp/36.grb
mkdir -p $W/diff1 $W/diff2
diffimg $W/diff1 --diff.on --diff.path $I1 $I2
diffimg $W/diff2 --field[0].diff.on --field[0].user_pref.off --field[0].palette.name cold_hot --field[0].path $I1 $I2
check "diff mode draws with cold_hot"               0                      "$(compare -metric AE $W/diff1/TEST_0000.png $W/diff2/TEST_0000.png null: 2>&1)"
diffimg $W/db-cold_hot --diff.on --diff.path $I1 $I2
check "diff mode, cold_hot from glGrib.db"          yes                    "$(grep -q 'Unknown palette cold_hot' $W/db-cold_hot/out.txt && echo yes)"

rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
