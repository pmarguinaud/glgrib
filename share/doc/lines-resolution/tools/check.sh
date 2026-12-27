#!/bin/bash
# Checks of RESOLUTION.md : --*.lines.resolution (c l i h f auto) of the line layers.
# Run from the top of the source tree after the build : share/doc/lines-resolution/tools/check.sh
# Every file written goes to a temporary directory; the data files are only read.
# GLGRIB_LINES_LOG=1 makes glgrib print one line per read of a line layer :
#   Lines: resolution auto l (14.2 km/pixel) path ... box globe points N read_ms T total_ms T
# Exit status : number of failures; KEEP=1 keeps the work directory

set -u

G=$(pwd)
C=$G/share/glgrib/coastlines
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-lines-resolution-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true
export GLGRIB_LINES_LOG=1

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

# run NAME options... : one frame off screen, $W/NAME.png, log in $W/NAME.log
run ()
{
  local n=$1; shift
  (cd $W && timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format $n.png "$@" > $n.log 2>&1)
  echo $? > $W/$n.status
}

# shell NAME SCRIPT options... : glgrib with the shell script (lines of SCRIPT, separated by ;)
shell ()
{
  local n=$1 script=$2; shift 2
  echo "$script" | tr ';' '\n' > $W/$n.in
  (cd $W && timeout 120 $G/bin/glgrib --render.backend egl --shell.on --shell.script $n.in "$@" > $n.log 2>&1)
  echo $? > $W/$n.status
}

reads ()  { grep -c '^Lines:' $W/$1.log; }
# Field after KEY in the line K (1 = first read, -1 = last) of the reads of NAME whose path matches PAT
field ()
{
  local n=$1 pat=$2 k=$3 key=$4
  grep '^Lines:' $W/$n.log | grep -- "$pat" | \
    awk -v k=$k -v key=$key '{l[NR] = $0} END {if (k < 0) k = NR + 1 + k; n = split (l[k], a, " ");
         for (i = 1; i < n; i++) if (a[i] == key) {print a[i+1]; exit}}'
}
file ()   { basename "$(field $1 "$2" $3 file)"; }
letter () { field $1 "$2" $3 auto; }
kmpp ()   { grep '^Lines:' $W/$1.log | grep -- "$2" | sed -n 's/.*(\([0-9.e+-]*\) km\/pixel).*/\1/p' | sed -n "${3}p"; }
box ()    { grep '^Lines:' $W/$1.log | grep -- "$2" | sed -n 's/.* box \(.*\) points .*/\1/p' | sed -n "${3}p"; }
ae ()     { compare -metric AE $W/$1.png $W/$2.png /dev/null 2>&1; }
same ()   { local n=$(ae $1 $2); [ "$n" -le 20 ] && echo yes || echo "no ($n pixels)"; }

COAST="--coast.on --coast.lines.color black"
ALL="$COAST --border.on --border.lines.color red --rivers.on --rivers.lines.color blue"
AUTO="--coast.lines.resolution auto --border.lines.resolution auto --rivers.lines.resolution auto"
WHITE="--landscape.on --landscape.scale 0.999 --landscape.color white"

echo "## Option"
run bad $COAST --coast.lines.resolution x
check "invalid value rejected (exit status)" 1 "$(cat $W/bad.status)"
check "invalid value : accepted values listed" yes \
      "$(grep -q 'accepted values : path c l i h f auto' $W/bad.log && echo yes)"
for o in coast border rivers departements
  do
    run opt_$o --$o.on --$o.lines.resolution l
    check "--$o.lines.resolution accepted" 0 "$(cat $W/opt_$o.status)"
  done

echo "## Default : the file of path (no visible change)"
run def $ALL
check "default : coast gshhs_h.b" gshhs_h.b "$(file def GSHHS 1)"
check "default : borders wdb_borders_h.b" wdb_borders_h.b "$(file def borders 1)"
check "default : rivers wdb_rivers_h.b" wdb_rivers_h.b "$(file def rivers 1)"
check "default : resolution path in the log" path "$(field def GSHHS 1 resolution)"
run def_path $ALL --coast.lines.resolution path --border.lines.resolution path --rivers.lines.resolution path
check "default image = --*.lines.resolution path" yes "$(same def def_path)"
run def_i $COAST --coast.lines.path coastlines/gshhg/GSHHS_bin/gshhs_i.b
check "path gshhs_i.b, resolution path : gshhs_i.b" gshhs_i.b "$(file def_i GSHHS 1)"

echo "## A letter : substituted in the file name of path"
for r in c l i h f
  do
    run let_$r $ALL --coast.lines.resolution $r --border.lines.resolution $r --rivers.lines.resolution $r
    check "resolution $r : gshhs_$r.b wdb_borders_$r.b wdb_rivers_$r.b" "gshhs_$r.b wdb_borders_$r.b wdb_rivers_$r.b" \
          "$(file let_$r GSHHS 1) $(file let_$r borders 1) $(file let_$r rivers 1)"
  done
run let_path $COAST --coast.lines.path coastlines/gshhg/GSHHS_bin/gshhs_i.b --coast.lines.resolution c
check "path gshhs_i.b, resolution c : gshhs_c.b (the letter wins)" gshhs_c.b "$(file let_path GSHHS 1)"
run let_shp $COAST --coast.lines.path coastlines/shp/GSHHS_h_L1.shp --coast.lines.resolution c
check "shapefile GSHHS_h_L1.shp, resolution c : GSHHS_c_L1.shp" GSHHS_c_L1.shp "$(file let_shp GSHHS 1)"
\cp -f $C/gshhg/GSHHS_bin/gshhs_i.b $W/mycoast.b
run let_own $COAST --coast.lines.path $W/mycoast.b --coast.lines.resolution c
check "own file without a letter : read as is" mycoast.b "$(file let_own mycoast 1)"
check "own file without a letter : warning" yes "$(grep -q 'Warning: resolution c ignored for the file' $W/let_own.log && echo yes)"
# NP14 C : simplified copies of the départements (_i, _h), the original is f
DEP="--departements.on --departements.lines.resolution auto"
run dep_fr $DEP --view.lon 2 --view.lat 46.5 --view.fov 9
run dep_bzh $DEP --view.lon -3 --view.lat 48.2 --view.fov 1.5
run dep_zoom $DEP --view.lon -4.5 --view.lat 48.4 --view.fov 0.3
run dep_f $DEP --view.lon -4.5 --view.lat 48.4 --view.fov 0.05
check "departements, auto, France : departements-20180101_i.shp" departements-20180101_i.shp "$(file dep_fr departements 1)"
check "departements, auto, Brittany : departements-20180101_i.shp" departements-20180101_i.shp "$(file dep_bzh departements 1)"
check "departements, auto, 0.2 km per pixel : departements-20180101_h.shp" departements-20180101_h.shp "$(file dep_zoom departements 1)"
check "departements, auto, 0.03 km per pixel : the original" departements-20180101.shp "$(file dep_f departements 1)"
check "departements, auto, France : no warning" 0 "$(grep -c 'Warning' $W/dep_fr.log)"
check "departements, auto, France : fewer than 20 000 points" yes \
      "$(field dep_fr departements 1 points | awk '$1 < 20000 {print "yes"}')"
run dep_h --departements.on --departements.lines.resolution h --view.lon 2 --view.lat 46.5 --view.fov 9
check "departements, resolution h : departements-20180101_h.shp" departements-20180101_h.shp "$(file dep_h departements 1)"
run dep_path --departements.on --view.lon 2 --view.lat 46.5 --view.fov 9
check "departements, default (path) : the original" departements-20180101.shp "$(file dep_path departements 1)"
run let_miss $COAST --coast.lines.path coastlines/shp/GSHHS_h_L1.shp --coast.lines.resolution l
check "explicit letter, missing file (GSHHS_l_L1.shp) : error, layer off, glgrib goes on" "yes 0" \
      "$(grep -q 'Error: Cannot open Shapefile data : coastlines/shp/GSHHS_l_L1.shp' $W/let_miss.log && echo yes) $(cat $W/let_miss.status)"

echo "## auto : choice from the size of a pixel"
# Globe, 1200x800 : fov 20 -> 14 km/pixel
for c in "20 l globe" "5 i globe" "0.6 h box" "0.1 f box"
  do
    set -- $c
    run auto_$1 $ALL $AUTO --view.lon -4 --view.lat 48 --view.fov $1 --render.width 1200
    k=$(kmpp auto_$1 GSHHS 1)
    check "globe fov $1 ($k km/pixel) : $2" "$2 $2 $2" "$(letter auto_$1 GSHHS 1) $(letter auto_$1 borders 1) $(letter auto_$1 rivers 1)"
    b=$(box auto_$1 GSHHS 1)
    check "globe fov $1 : read in the $3" $3 "$([ "$b" == globe ] && echo globe || echo box)"
  done
check "globe fov 20 : file gshhs_l.b" gshhs_l.b "$(file auto_20 GSHHS 1)"
check "globe fov 0.1 : file gshhs_f.b" gshhs_f.b "$(file auto_0.1 GSHHS 1)"
# Every choice agrees with the thresholds 25 5 1 0.2 km (no hysteresis on the first read)
bad=0
for f in 40 20 10 7 5 3 2 1.5 1 0.7 0.5 0.3 0.2 0.15 0.1 0.05
  do
    run sweep $COAST --coast.lines.resolution auto --view.lon 10 --view.lat 45 --view.fov $f
    k=$(kmpp sweep GSHHS 1); l=$(letter sweep GSHHS 1)
    e=$(awk -v k=$k 'BEGIN {print k >= 25 ? "c" : k >= 5 ? "l" : k >= 1 ? "i" : k >= 0.2 ? "h" : "f"}')
    [ "$l" == "$e" ] || bad=$((bad+1))
    echo "$f $k $l" >> $W/sweep.txt
  done
check "16 views : resolution = thresholds 25 5 1 0.2 km/pixel" 0 $bad
# Plane projections
for c in "LATLON 20 l" "LATLON 2.5 i" "LATLON 0.4 h" "MERCATOR 5 i" "POLAR_NORTH 1 h" "POLAR_SOUTH 40 c"
  do
    set -- $c
    run plane_$1_$2 $COAST --coast.lines.resolution auto --view.projection $1 --view.lon 12 --view.lat 43 --view.fov $2
    check "$1 fov $2 ($(kmpp plane_$1_$2 GSHHS 1) km/pixel) : $3" $3 "$(letter plane_$1_$2 GSHHS 1)"
  done

echo "## auto : the box of the view (h, f) holds the lines seen"
# Same image as the whole file at the same resolution : no line of the screen is lost
for c in "XYZ 0.1 -2.85 47.58 f" "XYZ 0.6 -4 48 h" "LATLON 0.4 12 43 h" "POLAR_NORTH 0.3 -20 64 h" "XYZ 0.6 0 89 h" "XYZ 0.5 179.5 -16.5 h"
  do
    set -- $c
    n=$1_$2_$3
    run vb_auto_$n $WHITE $ALL $AUTO --coast.lakes.on --view.projection $1 --view.fov $2 --view.lon $3 --view.lat $4
    run vb_full_$n $WHITE $ALL --coast.lines.resolution $5 --border.lines.resolution $5 --rivers.lines.resolution $5 \
        --coast.lakes.on --view.projection $1 --view.fov $2 --view.lon $3 --view.lat $4
    check "$1 fov $2 at $3 $4 : auto $(letter vb_auto_$n GSHHS 1) box [$(box vb_auto_$n GSHHS 1)] = whole $5 file" \
          yes "$(same vb_auto_$n vb_full_$n)"
  done
check "view on the North Pole : all longitudes" yes "$(box vb_auto_XYZ_0.6_0 GSHHS 1 | awk '$1 == -180 && $2 == 180 {print "yes"}')"
check "view across 180 : box across 180" yes "$(box vb_auto_XYZ_0.5_179.5 GSHHS 1 | awk '$1 < 180 && $2 > 180 {print "yes"}')"

echo "## auto : zoom from the shell, reads and hysteresis"
Z=""
for f in 20 15 10 7 5 4 3 2 1.5 1 0.7 0.5 0.3 0.2 0.15 0.1 0.07 0.05 0.07 0.1 0.15 0.2 0.3 0.5 0.7 1 1.5 2 3 5 10 20
  do
    Z="$Z;set --view.fov $f"
  done
shell zoom "${Z#;};get --coast.lines.resolution" $COAST --coast.lines.resolution auto --view.lon -4 --view.lat 48 --view.fov 20
grep '^Lines:' $W/zoom.log | awk '{print $4, $5, $8, $10, $11, $12, $13}' > $W/zoom.txt
check "zoom in and out (32 views) : 8 reads" 8 "$(reads zoom)"
check "zoom : resolutions read" "l i h f h h i l" "$(grep '^Lines:' $W/zoom.log | awk '{printf "%s%s", (NR > 1 ? " " : ""), $4}')"
check "shell get : the option stays auto" yes "$(grep -q '^--coast.lines.resolution auto' $W/zoom.log && echo yes)"
check "zoom : slowest read below 150 ms" yes \
      "$(grep '^Lines:' $W/zoom.log | awk '{for (i = 1; i < NF; i++) if ($i == "total_ms") if ($(i+1) > m) m = $(i+1)} END {if (m < 150) print "yes"}')"
# Back and forth across the threshold of 5 km/pixel (l/i) : fov 7.76 (5.4 km/pixel) and
# 6.6 (4.6 km/pixel) are within a factor 1.25 of 5
shell hyst "set --view.fov 6.6;set --view.fov 7.76;set --view.fov 6.6;set --view.fov 7.76;set --view.fov 6.6;set --view.fov 7.76" \
      $COAST --coast.lines.resolution auto --view.lon -4 --view.lat 48 --view.fov 7.76
check "hysteresis : 5.4 <-> 4.6 km/pixel, l kept (1 read)" "1 l" "$(reads hyst) $(letter hyst GSHHS 1)"
shell hyst2 "set --view.fov 7.76;set --view.fov 6.6;set --view.fov 7.76;set --view.fov 6.6;set --view.fov 7.76" \
      $COAST --coast.lines.resolution auto --view.lon -4 --view.lat 48 --view.fov 6.6
check "hysteresis : 4.6 <-> 5.4 km/pixel, i kept (1 read)" "1 i" "$(reads hyst2) $(letter hyst2 GSHHS 1)"
shell hyst3 "set --view.fov 6.6;set --view.fov 5.6;set --view.fov 9.4" \
      $COAST --coast.lines.resolution auto --view.lon -4 --view.lat 48 --view.fov 7.76
check "past the factor 1.25 : l, then i at 3.9 km/pixel, l at 6.5 km/pixel" "l i l" \
      "$(letter hyst3 GSHHS 1) $(letter hyst3 GSHHS 2) $(letter hyst3 GSHHS 3)"

echo "## auto : moving at f, read again only out of the box"
shell pan "set --view.lon -2.9;set --view.lon -2.95;set --view.lon -3.0;set --view.lon -4.5;set --view.lon -4.55" \
      $COAST --coast.lines.resolution auto --view.lon -2.85 --view.lat 47.58 --view.fov 0.15
check "pan : 0.05 degree steps in the box, no read; 1.5 degrees, one read" 2 "$(reads pan)"
check "pan : the new box holds the new view" yes "$(box pan GSHHS 2 | awk '$1 < -4.55 && $2 > -4.55 {print "yes"}')"

echo "## auto with fit and explicit bounds"
ARO=$D/aro2.5/SURFTEMPERATURE.grb
run fit $COAST --coast.lines.resolution auto --coast.lines.fit.on --field[0].path $ARO --view.lon -2.85 --view.lat 47.58 --view.fov 0.15
check "fit on + auto at f : resolution f" f "$(letter fit GSHHS 1)"
# NP14 G : the intersection of the box of the field (lon -14.39 .. 18.81) and the box of the view
check "fit on + auto at f : the field box cut by the view box (NP14 G)" yes \
      "$(box fit GSHHS 1 | awk '$1 > -14.3 && $2 < 18.7 && $2 - $1 < 10 && $1 < -2.85 && $2 > -2.85 {print "yes"}')"
run fitwide $COAST --coast.lines.resolution auto --coast.lines.fit.on --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 10
check "fit on + auto at l (no view box) : the box of the field" yes \
      "$(box fitwide GSHHS 1 | awk '$1 < -14.3 && $1 > -14.5 && $2 > 18.7 && $2 < 18.9 {print "yes"}')"
echo "## NP14 F : wide lines"
run wide1 $COAST --coast.lines.resolution auto --view.lon 2 --view.lat 46.7 --view.fov 0.8
run wide3 $COAST --coast.lines.resolution auto --coast.lines.width 3 --view.lon 2 --view.lat 46.7 --view.fov 0.8
check "thin lines at 0.56 km per pixel : h" h "$(letter wide1 GSHHS 1)"
check "lines 3 pixels wide at 0.56 km per pixel : i (thresholds times the width)" i "$(letter wide3 GSHHS 1)"
check "lines 3 pixels wide : still read in the box of the view" yes "$(box wide3 GSHHS 1 | awk '$2 - $1 < 20 {print "yes"}')"
run fitglob $COAST --coast.lines.resolution auto --coast.lines.fit.on --field[0].path $D/t850.grb --view.lon -2.85 --view.lat 47.58 --view.fov 0.15
check "fit on, global field + auto at f : the box of the view" yes "$(box fitglob GSHHS 1 | awk '$2 - $1 < 10 {print "yes"}')"
run expl $COAST --coast.lines.resolution auto --coast.lines.lonmin -5 --coast.lines.lonmax 0 --coast.lines.latmin 46 --coast.lines.latmax 49 \
    --view.lon -2.85 --view.lat 47.58 --view.fov 0.15
check "explicit bounds + auto at f : the bounds" "f -5.00 0.00 46.00 49.00" "$(letter expl GSHHS 1) $(box expl GSHHS 1)"
shell fitshell "set --view.fov 20;set --view.fov 0.15" $COAST --coast.lines.resolution auto --coast.lines.fit.on --field[0].path $ARO \
      --view.lon -2.85 --view.lat 47.58 --view.fov 0.15
check "fit on : zoom out and in, 3 reads (f, l, f), same box of the field" "3 f l f yes" \
      "$(reads fitshell) $(letter fitshell GSHHS 1) $(letter fitshell GSHHS 2) $(letter fitshell GSHHS 3) \
$([ "$(box fitshell GSHHS 1)" == "$(box fitshell GSHHS 3)" ] && echo yes)"

echo "## auto : shapefiles, shell, frames"
run shp $COAST --coast.lines.path coastlines/shp/GSHHS_h_L1.shp --coast.lines.resolution auto --view.lon 10 --view.lat 45 --view.fov 20
check "shapefile, auto l : GSHHS_l_L1.shp missing, GSHHS_i_L1.shp read" "l GSHHS_i_L1.shp" "$(letter shp GSHHS 1) $(file shp GSHHS 1)"
shell sh "set --coast.lines.resolution auto;get --coast.lines.resolution;set --coast.lines.resolution path" \
      $COAST --view.lon -4 --view.lat 48 --view.fov 20
check "shell set auto, then path : h, l, h" "gshhs_h.b gshhs_l.b gshhs_h.b" "$(file sh GSHHS 1) $(file sh GSHHS 2) $(file sh GSHHS 3)"
# Frames : the travelling changes the view at each frame (Scene::update)
run trav $COAST --coast.lines.resolution auto --scene.travelling.on --scene.travelling.frames 40 \
    --scene.travelling.pos1.lon -4 --scene.travelling.pos1.lat 48 --scene.travelling.pos1.fov 20 \
    --scene.travelling.pos2.lon -4 --scene.travelling.pos2.lat 48 --scene.travelling.pos2.fov 0.1 \
    --render.offscreen.frames 42 --view.lon -4 --view.lat 48 --view.fov 20
grep '^Lines:' $W/trav.log | awk '{print $4, $5, $12, $13}' > $W/trav.txt
check "travelling fov 20 -> 0.1 in 40 frames : l, i, h ... f, each resolution read once or more in order" yes \
      "$(grep '^Lines:' $W/trav.log | awk '{printf "%s", $4}' | grep -qE '^li+h+f+$' && echo yes)"
check "travelling : at most 10 reads in 42 frames" yes "$([ $(reads trav) -le 10 ] && echo yes)"

echo "## Times (warm, total_ms of the log : read + upload)"
for c in "20 l" "5 i" "0.6 h" "0.1 f"
  do
    set -- $c
    for i in 1 2 3; do run time_$1_$i $ALL $AUTO --view.lon -4 --view.lat 48 --view.fov $1; done
    for p in GSHHS borders rivers
      do
        t=$(for i in 1 2 3; do field time_$1_$i $p 1 total_ms; done | sort -n | sed -n 2p)
        echo "       fov $1 ($2) $p : $(field time_$1_1 $p 1 points) points, median total $t ms"
      done
  done

[ -z "${KEEP:-}" ] && \rm -rf $W

echo "$fail failure(s)"
exit $fail
