#!/bin/bash
# Reproduce the findings of LINES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/lines/tools/run.sh
# Every file written goes to a temporary directory; the data files are only read.

set -u

G=$(pwd)
T=$G/share/doc/lines/tools
C=$G/share/glgrib/coastlines
W=${TMPDIR:-/tmp}/glgrib-lines.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/readers.cc -o $W/readers \
    -L$G/lib -lglGrib -lshp -Wl,-rpath,$G/lib 2> /dev/null

section ()
{
  echo
  echo "### $*"
}

# glgrib NAME options... : run glgrib off screen in $W/NAME, print the exit status and the last line
glgrib ()
{
  local n=$1
  shift
  mkdir -p $W/run-$n
  (cd $W/run-$n && $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1) 2> /dev/null
  echo "$n : exit status $? : $(grep -v '^ *$' $W/run-$n/out.txt | tail -1)"
}

section "GSHHG files : levels, closed polygons, longitudes (own parser)"
for f in GSHHS_bin/gshhs_c.b GSHHS_bin/gshhs_h.b WDBII_bin/wdb_borders_f.b WDBII_bin/wdb_rivers_f.b
do
  $W/readers gshhg $C/gshhg/$f
done

section "Reading times and sizes (GSHHG::read, ShapeLib::read)"
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_f.b 1
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1234
$W/readers read gshhg $C/gshhg/WDBII_bin/wdb_borders_f.b 1
$W/readers read gshhg $C/gshhg/WDBII_bin/wdb_rivers_f.b all
$W/readers read shapeline $C/departements/departements-20180101.shp all

section "N2 : longitude/latitude selection (lonmin lonmax latmin latmax)"
echo "-- none"
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1 | sed -n 3p
echo "-- latmin -60 only (expected : north of 60S; latmin is never tested)"
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1 0 0 -60 0 | sed -n 3p
echo "-- latmin 30 latmax 60 (expected : 30N..60N)"
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1 0 0 30 60 | sed -n 3p
echo "-- lonmin -180 lonmax 180 latmin 30 latmax 60"
$W/readers read gshhg $C/gshhg/GSHHS_bin/gshhs_h.b 1 -180 180 30 60 | sed -n 3p

section "N4 : shapefiles cut at the date line and at the South Pole"
for f in shp/GSHHS_h_L1.shp shp/GSHHS_i_L5.shp naturalearth/ne_10m_land.shp
do
  $W/readers shp $C/$f
done

section "N5 : DBase reads every field one byte early"
$W/readers dbase $C/departements/departements-20180101
$W/readers dbase $C/shp/GSHHS_c_L1
echo "-- the same values in the .db files of the source tree"
sqlite3 $C/shp/GSHHS_c_L1.db "SELECT * FROM dbase LIMIT 2;"
echo "-- selector 'level = 1' on GSHHS_c_L1 (742 records of level 1) :"
sqlite3 $C/shp/GSHHS_c_L1.db "SELECT count (*) FROM dbase WHERE level = 1;"
echo "-- numbers stored as text : surf_km2 > 5000 (text) vs CAST (numeric)"
sqlite3 $C/departements/departements-20180101.db "SELECT count (*) FROM dbase WHERE surf_km2 > 5000;" \
  "SELECT count (*) FROM dbase WHERE CAST (surf_km2 AS REAL) > 5000;" \
  "SELECT nom, surf_km2 FROM dbase WHERE surf_km2 > 5000 AND CAST (surf_km2 AS REAL) < 5000;"

section "N6 : the .db cache written next to the shapefile"
D=$C/departements/departements-20180101
mkdir -p $W/ro $W/nodbf $W/wrongfmt
cp $D.shp $D.shx $D.dbf $W/ro/
cp $D.shp $D.shx $W/nodbf/
cp $C/gshhg/GSHHS_bin/gshhs_c.b $W/wrongfmt/
chmod a-w $W/ro
glgrib ro --departements.on --departements.lines.path $W/ro/departements-20180101.shp
glgrib nodbf --departements.on --departements.lines.path $W/nodbf/departements-20180101.shp
echo "files left : $(cd $W/nodbf && ls -s *.db)"
glgrib wrongfmt --coast.on --coast.lines.format shapeline --coast.lines.path $W/wrongfmt/gshhs_c.b
echo "files left : $(cd $W/wrongfmt && ls -s *.db)"
chmod u+w $W/ro
echo "-- shapefiles of the source tree without a .db (crash when installed read-only) :"
(cd $C && for f in */*.shp; do [ -f ${f%.shp}.db ] || echo "   $f"; done)

section "N7 : errors abort glgrib"
glgrib nofile --coast.on --coast.lines.path nofile.b
glgrib badsel --departements.on --departements.lines.selector "foo = 1"
glgrib gshhgshp --coast.on --coast.lines.path coastlines/departements/departements-20180101.shp
printf 'set --coast.lines.path nofile.b\nclose\n' > $W/badpath.cmd
glgrib shellbadpath --coast.on --shell.on --shell.script $W/badpath.cmd

section "N8 : point shapefile drawn as a line"
$W/readers points $W/three

section "N9 : shell set --X.off then --X.on loses the options"
printf 'get --coast.lines.color\nset --coast.off\nset --coast.on\nget --coast.lines.color\nget --border.lines.color\nset --border.off\nset --border.on\nget --border.lines.color\nget --cities.points.color\nset --cities.off\nset --cities.on\nget --cities.points.color\nclose\n' > $W/off.cmd
(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format X_%N.png \
   --coast.on --coast.lines.color red --border.on --border.lines.color red \
   --cities.on --cities.points.color red --shell.on --shell.script $W/off.cmd 2>&1 | grep color)

section "N10 : the alpha of the line colour is ignored"
glgrib opaque --landscape.on --coast.on --coast.lines.color '#ff0000ff' --view.lat 46.7 --view.lon 2 --view.fov 8
glgrib alpha --landscape.on --coast.on --coast.lines.color '#ff000040' --view.lat 46.7 --view.lon 2 --view.fov 8
echo "pixels that differ : $(compare -metric AE $W/run-opaque/TEST_0000.png $W/run-alpha/TEST_0000.png /dev/null 2>&1)"

section "glGribDBase2SQLite"
g++ -std=c++11 -O1 -I$G/include $G/src/glGrib/glGribDBase2SQLite.cc -o $W/dbase2sqlite \
    -L$G/lib -lglGrib -Wl,-rpath,$G/lib 2> /dev/null
(cd $W && ./dbase2sqlite > out.txt 2>&1) 2> /dev/null
echo "no argument : exit status $? : $(tail -1 $W/out.txt)"
(cd $W && ./dbase2sqlite missing > out.txt 2>&1) 2> /dev/null
echo "missing .dbf : exit status $? : $(tail -1 $W/out.txt), left $(cd $W && ls -s missing.db)"

rm -rf $W
