#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/lines/tools/check.sh
# Every file written goes to a temporary directory; the data files are only read.
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/lines/tools
C=$G/share/glgrib/coastlines
W=${TMPDIR:-/tmp}/glgrib-lines-check.$$
mkdir -p $W
touch $W/start

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/checkprobe.cc -o $W/probe \
    -L$G/lib -lglGrib -lshp -Wl,-rpath,$G/lib
g++ -std=c++11 -O1 -I$G/include $T/dbf2db.cc -o $W/dbf2db \
    -L$G/lib -lglGrib -lsqlite3 -Wl,-rpath,$G/lib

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

# Field NAME of the output of the probe : probe ARGS... NAME
probe ()
{
  local n=$#
  local name=${!n}
  $W/probe "${@:1:$((n-1))}" | awk -v k=$name '{ for (i = 1; i < NF; i++) if ($i == k) print $(i+1) }'
}

# glgrib NAME options... : run glgrib off screen in $W/run-NAME
glgrib ()
{
  local n=$1
  shift
  mkdir -p $W/run-$n
  (cd $W/run-$n && $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  echo $? > $W/run-$n/status
}

status () { cat $W/run-$1/status; }
output () { grep -v '^ *$' $W/run-$1/out.txt | tail -1; }
pixels () { compare -metric AE $W/run-$1/TEST_0000.png $W/run-$2/TEST_0000.png /dev/null 2>&1; }

H=$C/gshhg/GSHHS_bin/gshhs_h.b

echo "## N2 : lon/lat selection"
check "latmin 30 latmax 60 alone : the band 30N-60N"          444128  "$(probe gshhg $H 1 30 60 0 0 points)"
check "same band with lonmin -180 lonmax 180"                 444128  "$(probe gshhg $H 1 30 60 -180 180 points)"
check "latmin -60 alone is applied"                           1626414 "$(probe gshhg $H 1 -60 90 0 0 points)"
check "box across 180 : 170 -170 = 170 190"                   "$(probe gshhg $H 1 -90 90 170 190 points)" \
                                                              "$(probe gshhg $H 1 -90 90 170 -170 points)"
check "no doubled restart with a box"                         0       "$(probe gshhg $H 1 30 60 0 0 doubled-restarts)"
check "default box : every point"                             1626452 "$(probe gshhg $H 1 -90 90 0 0 points)"

echo "## N2 follow-up : lines cut at the edge of the box"
arc () { $W/probe arc $W/arc "$@" | sed 's/ *$//'; }
check "segment cut at both lon edges"                         "5,0 15,0 |"                  "$(arc 0 0 20 0 -90 90 5 15)"
check "segment cut at both lat edges"                         "5,5 15,15 |"                 "$(arc 0 0 20 20 5 15 0 0)"
check "segment across 180, box across 180"                    "175,10 185,10 |"             "$(arc 170 10 -170 10 -90 90 175 -175)"
check "segment across 180, leaves and enters the box"         "170,10 175,10 | 185,10 -170,10" "$(arc 170 10 -170 10 -90 90 -175 175)"
check "segment inside : unchanged"                            "10,0 10,30"                  "$(arc 10 0 10 30 -90 90 0 0)"
for b in "30 60 0 0" "30 60 -10 40" "-90 90 170 -170" "0 90 300 20"
do
  check "GSHHG box $b : no point outside"                     0   "$(probe gshhg $H 1 $b outside)"
  check "GSHHG box $b : points on the edge"                   yes "$([ "$(probe gshhg $H 1 $b edge)" -gt 20 ] && echo yes)"
  check "GSHHG box $b : no segment longer than without box"   yes "$(awk -v a=$(probe gshhg $H 1 $b maxseg) -v b=$(probe gshhg $H 1 -90 90 0 0 maxseg) 'BEGIN { print (a <= b) ? "yes" : "no" }')"
done
check "shapefile box 30 60 -10 40 : no point outside"         0   "$(probe shp $C/shp/GSHHS_h_L1.shp 1 30 60 -10 40 outside)"
check "shapefile box 30 60 -10 40 : points on the edge"       yes "$([ "$(probe shp $C/shp/GSHHS_h_L1.shp 1 30 60 -10 40 edge)" -gt 20 ] && echo yes)"

echo "## N3 : level options"
glgrib rivers_all --rivers.on --view.lat 46.7 --view.lon 2 --view.fov 8
glgrib rivers_1 --rivers.on --rivers.levels 1 --view.lat 46.7 --view.lon 2 --view.fov 8
check "--rivers.levels 1 draws fewer rivers"                  yes "$([ "$(pixels rivers_all rivers_1)" -gt 1000 ] && echo yes)"
glgrib lakes_shp --coast.on --coast.lakes.on --coast.lines.path coastlines/shp/GSHHS_c_L1.shp
check "lakes.on with a shapefile : warning"                   yes "$(grep -q 'Warning: --coast.lakes.on ignored' $W/run-lakes_shp/out.txt && echo yes)"
glgrib sel_gshhg --coast.on --coast.lines.selector 'level = 1'
check "selector with a GSHHG file : warning"                  yes "$(grep -q 'Warning: selector ignored' $W/run-sel_gshhg/out.txt && echo yes)"

echo "## N4 : seams of shapefiles drawn as lines"
check "GSHHS_h_L1 as lines : no segment along 180"            0  "$(probe shp $C/shp/GSHHS_h_L1.shp 1 -90 90 0 0 seg180)"
check "ne_10m_land as lines : no segment along 180"           0  "$(probe shp $C/naturalearth/ne_10m_land.shp 1 -90 90 0 0 seg180)"
check "GSHHS_i_L5 as lines : no point at the South Pole"      0  "$(probe shp $C/shp/GSHHS_i_L5.shp 1 -90 90 0 0 pole)"
check "land layer : rings kept whole (segments along 180)"    28 "$(probe shp $C/naturalearth/ne_10m_land.shp 0 -90 90 0 0 seg180)"
check "land layer : rings kept whole (South Pole)"            3  "$(probe shp $C/shp/GSHHS_i_L5.shp 0 -90 90 0 0 pole)"

echo "## N5 : the .dbf reader"
mkdir -p $W/db
cp $C/departements/departements-20180101.dbf $C/shp/GSHHS_c_L1.dbf $C/naturalearth/ne_10m_land.dbf $W/db/
for f in departements-20180101 GSHHS_c_L1 ne_10m_land
do
  $W/dbf2db $W/db/$f $W/db/$f.db
done
check "fields not shifted : first record of GSHHS_c_L1"       "0-E|1.0|WVS|-1.0|0.0" \
      "$(sqlite3 $W/db/GSHHS_c_L1.db 'SELECT id, level, source, parent_id, sibling_id FROM dbase LIMIT 1;')"
check "selector level = 1 on GSHHS_c_L1"                      742 "$(sqlite3 $W/db/GSHHS_c_L1.db 'SELECT count (*) FROM dbase WHERE level = 1;')"
check "numbers are REAL : surf_km2 > 5000"                    76  "$(sqlite3 $W/db/departements-20180101.db 'SELECT count (*) FROM dbase WHERE surf_km2 > 5000;')"
check "last character kept : surf_km2 of La Réunion"          2505.0 "$(sqlite3 $W/db/departements-20180101.db 'SELECT surf_km2 FROM dbase WHERE rowid = 1;')"
check "NUL padding removed (ne_10m_land)"                     4   "$(sqlite3 $W/db/ne_10m_land.db 'SELECT length (featurecla) FROM dbase LIMIT 1;')"
# Mark the first record deleted
hl=$(od -An -tu2 -j8 -N2 $W/db/departements-20180101.dbf | tr -d ' ')
printf '*' | dd of=$W/db/departements-20180101.dbf bs=1 seek=$hl conv=notrunc 2> /dev/null
\rm -f $W/db/departements-20180101.db
$W/dbf2db $W/db/departements-20180101 $W/db/departements-20180101.db
check "deleted record left out"                               101 "$(sqlite3 $W/db/departements-20180101.db 'SELECT count (*) FROM dbase;')"
check "rowid = shape number + 1 after a deleted record"       Aude "$(sqlite3 $W/db/departements-20180101.db 'SELECT nom FROM dbase WHERE rowid = 2;')"

echo "## N7 : errors do not abort glgrib"
glgrib nofile --coast.on --coast.lines.path nofile.b
check "missing file : exit status"                            0  "$(status nofile)"
check "missing file : message with the path"                  "Error: Cannot open GSHHG data : nofile.b" "$(output nofile)"
glgrib badsel --departements.on --departements.lines.selector "foo = 1"
check "bad selector : exit status"                            0  "$(status badsel)"
check "bad selector : message"                                yes "$(grep -q 'Error: Shapefile coastlines/departements/departements-20180101.shp : no such column: foo' $W/run-badsel/out.txt && echo yes)"
printf 'set --coast.lines.path nofile.b\nget --coast.on\nset --coast.lines.path coastlines/gshhg/GSHHS_bin/gshhs_c.b\nset --coast.on\nget --coast.on\nclose\n' > $W/badpath.cmd
glgrib shellbadpath --coast.on --shell.on --shell.script $W/badpath.cmd
check "shell set with a wrong path : session goes on"         "0 --coast.off --coast.on" \
      "$(status shellbadpath) $(grep -o -- '--coast.o[nf]*' $W/run-shellbadpath/out.txt | tr '\n' ' ' | sed 's/ $//')"
glgrib notgshhg --coast.on --coast.lines.path coastlines/departements/departements-20180101.dbf
check "not a GSHHG file : message"                            yes "$(grep -q 'Not a GSHHG file' $W/run-notgshhg/out.txt && echo yes)"
glgrib gshhgshp --departements.on --departements.lines.format gshhg --view.lat 46.7 --view.lon 2 --view.fov 8
glgrib gshhgshp0 --departements.on --view.lat 46.7 --view.lon 2 --view.fov 8
check ".shp read as a shapefile whatever the format"          0  "$(pixels gshhgshp gshhgshp0)"

glgrib landnofile --land.on --land.layers[0].path nofile.shp
check "--land, missing file : exit status"                    0  "$(status landnofile)"
check "--land, missing file : message with the path"          "Error: Cannot open Shapefile data : nofile.shp" "$(output landnofile)"
printf 'set --land.layers[0].path nofile.shp\nget --land.on\nset --land.layers[0].path coastlines/shp/GSHHS_c_L1.shp\nset --land.on\nget --land.on\nclose\n' > $W/landbadpath.cmd
glgrib shelllandbadpath --land.on --shell.on --shell.script $W/landbadpath.cmd
check "shell set --land with a wrong path : session goes on"  "0 --land.off --land.on" \
      "$(status shelllandbadpath) $(grep -o -- '--land.o[nf]*' $W/run-shelllandbadpath/out.txt | tr '\n' ' ' | sed 's/ $//')"

echo "## N8 : shape types"
check "point shapefile rejected"                              yes "$($W/probe points $W/three | grep -q 'holds Point shapes' && echo yes)"
check "a new strip at each record (GSHHS_i_L5 : 162 records)" 162 "$(probe shp $C/shp/GSHHS_i_L5.shp 0 -90 90 0 0 strips)"

echo "## N9 : shell off/on keeps the options"
L="coast.lines.color border.lines.color rivers.lines.color departements.lines.color cities.points.color grid.color
   land.layers[0].color landscape.color arrowkey.color mapscale.position.xmin"
A=""
for x in $L
do
  o=${x%%.*}
  printf "set --$o.off\nset --$o.on\nget --$x\n"
  [ $x == mapscale.position.xmin ] && v=0.2 || v=red
  A="$A --$o.on --$x $v"
done > $W/off.cmd
echo close >> $W/off.cmd
glgrib offon $A --shell.on --shell.script $W/off.cmd
for x in $L
do
  [ $x == mapscale.position.xmin ] && v=0.2 || v="#ff0000ff"
  check "--${x%%.*} off then on" "--$x $v" "$(grep -F -- "--$x " $W/run-offon/out.txt | sed 's/ *$//')"
done

echo "## N10 : alpha of the line colour"
glgrib opaque --landscape.on --coast.on --coast.lines.color '#ff0000ff' --view.lat 46.7 --view.lon 2 --view.fov 8
glgrib alpha --landscape.on --coast.on --coast.lines.color '#ff000040' --view.lat 46.7 --view.lon 2 --view.fov 8
check "alpha changes the pixels"                              yes "$([ "$(pixels opaque alpha)" -gt 1000 ] && echo yes)"
check "no do_alpha nor light in MONO"                         0   "$(grep -c 'do_alpha\|set (light)' $G/src/glGrib/shaders/src/MONO.vs $G/src/glGrib/Lines.cc | awk -F: '{ s += $2 } END { print s }')"

echo "## N13 : byte order"
check "GSHHG decoded with shifts, no unconditional swap"      "0 2" "$(grep -c iswap $G/src/glGrib/GSHHG.cc) $(grep -c 'be32 (' $G/src/glGrib/GSHHG.cc | awk '{ print ($1 >= 2) ? 2 : $1 }')"
check "DBase header decoded little-endian"                    3   "$(grep -c '= le (' $G/include/glGrib/DBase.h)"

echo "## N14 : code"
check "one copy of the options : Lines has no OptionsLines member" 0 "$(grep -c 'OptionsLines opts' $G/include/glGrib/Lines.h)"
printf 'set --coast.lines.visible.off\nget --coast.lines.visible.on\nclose\n' > $W/hide.cmd
glgrib hide --coast.on --shell.on --shell.script $W/hide.cmd
check "shell sees the visibility of the drawn lines"          "--coast.lines.visible.off" "$(grep -o -- '--coast.lines.visible.o[nf]*' $W/run-hide/out.txt)"
check "Polygon renamed LineStrips"                            "no yes" "$([ -f $G/include/glGrib/Polygon.h ] && echo yes || echo no) $([ -f $G/include/glGrib/LineStrips.h ] && echo yes)"
check "dead code removed (SHPPartTypeName, maxsize)"          0   "$(cat $G/src/glGrib/ShapeLib.cc $G/src/glGrib/Cities.cc | grep -c 'SHPPartTypeName\|maxsize')"
check "no doubled restart (GSHHG, full file)"                 0   "$(probe gshhg $H 1 -90 90 0 0 doubled-restarts)"
check "help of latmin says what it does"                      yes "$($G/bin/glgrib --pod 2>/dev/null | grep -A6 -- '--coast.lines.latmin' | grep -q 'north of' && echo yes)"

echo "## NP10 : no attribute cache, in-memory table with a selector"
check "glGribDBase2SQLite removed"                            "no 0" \
      "$([ -f $G/src/glGrib/glGribDBase2SQLite.cc ] && echo yes || echo no) $(cd $G && git grep -c -i dbase2sqlite -- src include CMakeLists.txt BUILD.md packaging | wc -l)"
check "no .db file of a shapefile in git"                     0 "$(cd $G && git ls-files 'share/glgrib/coastlines/*.db' | wc -l)"
# A copy of the départements without .db, in a read-only directory
mkdir -p $W/ro/coastlines/departements
for e in shp shx dbf
do
  cp $C/departements/departements-20180101.$e $W/ro/coastlines/departements/
done
chmod a-w $W/ro/coastlines/departements
glgrib dep_ro --departements.on --departements.lines.path $W/ro/coastlines/departements/departements-20180101.shp \
       --departements.lines.selector "code_insee = '29' or code_insee = '22'" --view.lat 48.2 --view.lon -3.5 --view.fov 3
glgrib dep_sel --departements.on --departements.lines.selector "code_insee = '29' or code_insee = '22'" \
       --view.lat 48.2 --view.lon -3.5 --view.fov 3
glgrib dep_all --departements.on --view.lat 48.2 --view.lon -3.5 --view.fov 3
check "selector works in a read-only directory without .db"   "0 0" "$(status dep_ro) $(pixels dep_ro dep_sel)"
check "the selector selects (fewer lines than without it)"    yes "$([ "$(pixels dep_sel dep_all)" -gt 1000 ] && echo yes)"
check "nothing written next to the shapefile"                 0 "$(ls $W/ro/coastlines/departements | grep -c '\.db$')"
check "no .db written anywhere during the checks"            0 "$(find -L $C $W $HOME/.glGribrc -newer $W/start -not -path "$W/db/*" -name '*.db' 2> /dev/null | wc -l)"
check "numbers are REAL in the selector : surf_km2 > 5000"    yes "$(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format sel_%N.png \
       --departements.on --departements.lines.selector 'surf_km2 > 5000' > sel.txt 2>&1; ! grep -q Error sel.txt && echo yes)"
chmod u+w $W/ro/coastlines/departements
# Time and memory of the largest .dbf (GSHHS_h_L1, 144,749 records)
/usr/bin/time -f "%e %M" -o $W/time.txt $W/probe shp $C/shp/GSHHS_h_L1.shp 1 -90 90 0 0 points > /dev/null
/usr/bin/time -f "%e %M" -o $W/time_sel.txt $W/probe shpsel $C/shp/GSHHS_h_L1.shp "level = 1" points > $W/sel_points.txt
read t0 m0 < $W/time.txt
read t1 m1 < $W/time_sel.txt
echo "       GSHHS_h_L1 : without selector $t0 s $m0 kB, with selector $t1 s $m1 kB"
check "selector level = 1 on GSHHS_h_L1 : every record"       "$(probe shp $C/shp/GSHHS_h_L1.shp 1 -90 90 0 0 points)" \
      "$(awk '{ for (i = 1; i < NF; i++) if ($i == "points") print $(i+1) }' $W/sel_points.txt)"
check "selector on GSHHS_h_L1 : under 2 s and 40 MB more"     yes \
      "$(awk -v t0=$t0 -v t1=$t1 -v m0=$m0 -v m1=$m1 'BEGIN { if ((t1 - t0 < 2) && (m1 - m0 < 40000)) print "yes" }')"

echo "## NP13 : far side of the globe hidden"
nonblack () { convert $W/run-$1/TEST_0000.png -threshold 0 -format '%[fx:round(mean*w*h)]' info:; }
F="--coast.lines.lonmin -60 --coast.lines.lonmax 60 --coast.lines.latmin -90 --coast.lines.latmax 90"
glgrib far_persp --coast.on $F --border.on ${F//coast/border} --view.lon 180
glgrib far_ortho --coast.on $F --view.lon 180 --view.transformation ORTHOGRAPHIC
glgrib far_latlon --coast.on $F --view.projection LATLON
glgrib near_persp --coast.on $F --view.lon 0
check "globe centred on 180 : Europe and Africa hidden"       0   "$(nonblack far_persp)"
check "same, orthographic camera"                             0   "$(nonblack far_ortho)"
check "plane projection unchanged : Europe and Africa drawn"  yes "$([ "$(nonblack far_latlon)" -gt 1000 ] && echo yes)"
check "globe centred on 0 : Europe and Africa drawn"          yes "$([ "$(nonblack near_persp)" -gt 1000 ] && echo yes)"
check "no option lines.far"                                   0   "$($G/bin/glgrib --pod 2>/dev/null | grep -c 'lines\.far')"

echo "## NP11 : Antarctica in the coast"
for a in ice_front grounding_line none
do
  glgrib ant_$a --coast.on --coast.antarctica $a --view.lat -90 --view.fov 9
  glgrib antshp_$a --coast.on --coast.antarctica $a --coast.lines.path coastlines/shp/GSHHS_i_L1.shp --view.lat -90 --view.fov 9
done
glgrib ant_default --coast.on --view.lat -90 --view.fov 9
check "default is ice_front"                                  0   "$(pixels ant_default ant_ice_front)"
check "ice_front draws Antarctica (GSHHG)"                    yes "$([ "$(nonblack ant_ice_front)" -gt 1000 ] && echo yes)"
check "grounding_line draws another line (GSHHG)"             yes "$([ "$(pixels ant_ice_front ant_grounding_line)" -gt 1000 ] && echo yes)"
check "none : no Antarctica (GSHHG ; a few islands)"         yes "$([ "$(nonblack ant_none)" -lt 100 ] && echo yes)"
check "ice_front draws Antarctica (shapefile GSHHS_i_L1)"     yes "$([ "$(nonblack antshp_ice_front)" -gt 1000 ] && echo yes)"
check "grounding_line draws another line (shapefile)"         yes "$([ "$(pixels antshp_ice_front antshp_grounding_line)" -gt 1000 ] && echo yes)"
check "none : no Antarctica (shapefile ; a few islands)"     yes "$([ "$(nonblack antshp_none)" -lt 100 ] && echo yes)"
glgrib ant_bad --coast.on --coast.antarctica foo
check "other values rejected"                                 yes "$(grep -q 'ice_front grounding_line none' $W/run-ant_bad/out.txt && echo yes)"

echo "## NP14 : borders and rivers at resolution h"
check "default path of the borders"                           yes "$($G/bin/glgrib --pod 2>/dev/null | grep -A5 -- '--border.lines.path' | grep -q 'wdb_borders_h.b' && echo yes)"
check "default path of the rivers"                            yes "$($G/bin/glgrib --pod 2>/dev/null | grep -A5 -- '--rivers.lines.path' | grep -q 'wdb_rivers_h.b' && echo yes)"
check "default path of the coast (unchanged)"                 yes "$($G/bin/glgrib --pod 2>/dev/null | grep -A5 -- '--coast.lines.path' | grep -q 'gshhs_h.b' && echo yes)"

echo "## NP12 : width and dashes"
V="--view.lat 46.7 --view.lon 2 --view.fov 8 --coast.on --border.on --rivers.on"
glgrib w_default $V
glgrib w_0 $V --coast.lines.width 0 --border.lines.width 0 --rivers.lines.width 0
glgrib w_3 $V --coast.lines.width 3 --border.lines.width 3 --rivers.lines.width 3
glgrib d_0 $V --border.lines.dash.patterns XXXX---- --border.lines.dash.length 20
glgrib d_3 $V --border.lines.width 3 --border.lines.dash.patterns XXXX---- --border.lines.dash.length 20
glgrib b_3 $V --border.lines.width 3
check "width 0 identical to the default"                      0   "$(pixels w_default w_0)"
check "width 3 : wider lines"                                 yes "$([ "$(nonblack w_3)" -gt $((2 * $(nonblack w_0))) ] && echo yes)"
check "dashes, thin lines : fewer pixels"                     yes "$([ "$(nonblack d_0)" -lt "$(nonblack w_0)" ] && echo yes)"
check "dashes, width 3 : fewer pixels than solid"             yes "$([ "$(nonblack d_3)" -lt "$(nonblack b_3)" ] && echo yes)"
glgrib wfar --coast.on $F --coast.lines.width 3 --view.lon 180
glgrib dfar --coast.on $F --coast.lines.dash.patterns XX-- --view.lon 180
check "wide lines : far side hidden"                          0   "$(nonblack wfar)"
check "dashed lines : far side hidden"                        0   "$(nonblack dfar)"
glgrib dep_w --departements.on --departements.lines.width 2 --view.lat 46.7 --view.lon 2 --view.fov 8
check "departements with a width"                             yes "$([ "$(nonblack dep_w)" -gt 1000 ] && echo yes)"
check "options of every line layer"                           12  "$($G/bin/glgrib --pod 2>/dev/null | grep -c -E -- '--(coast|border|rivers|departements)\.lines\.(width|dash\.patterns|dash\.length)>')"

rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
