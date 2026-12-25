#!/bin/bash
# Checks of DOMAIN.md : the line readers of this tree (new) give the same
# points and indices as those of master 18049ab8 (old), and read less.
# Run from the top of the source tree after the build : share/doc/coast-domain/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/coast-domain/tools
C=$G/share/glgrib/coastlines
W=${TMPDIR:-/tmp}/glgrib-coast-domain-check.$$
mkdir -p $W/shp

$T/build.sh $W > /dev/null || exit 1
LR=$W/lineread

# Copies of the shapefiles : the reader writes a .db next to a shapefile that has none
for f in GSHHS_c_L1 GSHHS_h_L1
  do
    \cp -f $C/shp/$f.* $W/shp/
  done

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

# Points, indices and hash of the arrays
arrays ()
{
  $LR "$@" | awk '{print $2, $4, $6}'
}

field ()
{
  local k=$1; shift
  $LR "$@" | awk -v k=$k '{for (i = 1; i < NF; i++) if ($i == k) print $(i+1)}'
}

DOMAINS=("0 0 0 0" "-5 10 41 52" "0 2 49 50.5" "100 110 0 10" "170 190 -50 -30" "-190 -170 -50 -30"
         "0 360 -90 -60" "-20 0 60 70" "350 370 -10 10" "-180 180 -90 90" "170 -170 -50 -30")

# 1. Same points and indices, old and new, for every domain, GSHHG files (coast with and without
#    lakes, borders, rivers) and shapefiles
for file in "gshhg $C/gshhg/GSHHS_bin/gshhs_c.b land" "gshhg $C/gshhg/GSHHS_bin/gshhs_h.b land" \
            "gshhg $C/gshhg/GSHHS_bin/gshhs_h.b all" "gshhg $C/gshhg/WDBII_bin/wdb_borders_i.b all" \
            "gshhg $C/gshhg/WDBII_bin/wdb_rivers_i.b all" \
            "shapeline $W/shp/GSHHS_c_L1.shp all" "shapeline $W/shp/GSHHS_h_L1.shp all"
  do
    set -- $file
    for d in "${DOMAINS[@]}"
      do
        old=$(arrays old $1 $2 $d $3)
        new=$(arrays new $1 $2 $d $3)
        check "same arrays $(basename $2) $3 [$d] ($(echo $new | cut -d' ' -f1) points)" "$old" "$new"
      done
  done

# 2. Domain across 180 : both ways of writing it give the same points, and some
H=$C/gshhg/GSHHS_bin/gshhs_h.b
a=$(arrays new gshhg $H 170 190 -50 -30 land)
b=$(arrays new gshhg $H -190 -170 -50 -30 land)
check "across 180, 170..190 = -190..-170 (gshhs_h)" "$a" "$b"
n=$(echo $a | cut -d' ' -f1)
check "across 180, points kept on both sides (gshhs_h)" "yes" "$([ $n -gt 1000 ] && echo yes)"
LR_DUMP=$W/dump180
$LR new gshhg $H 170 190 -50 -30 land $LR_DUMP > /dev/null
check "across 180, points east and west of 180 (gshhs_h)" "2" \
      "$(awk '$1 != "R" {if ($1 > 3.1416 || $1 < 0) w = 1; else e = 1} END {print w + e}' $LR_DUMP)"

# 3. Polygons partly inside the domain are kept : a box on the coast of Normandy, inside the bounds of Eurasia
n=$(field points new gshhg $H 0 2 49 50.5 land)
check "polygon partly inside kept (Eurasia, 0..2 49..50.5)" "yes" "$([ $n -gt 100 ] && echo yes)"

# 4. No domain : nothing skipped, same bytes read
for f in gshhs_c.b gshhs_h.b
  do
    o=$(field points old gshhg $C/gshhg/GSHHS_bin/$f 0 0 0 0 all)
    n=$(field points new gshhg $C/gshhg/GSHHS_bin/$f 0 0 0 0 all)
    check "no domain, all points ($f)" "$o" "$n"
  done

# 5. Small domain : less read (gshhs_h, GSHHS_h_L1.shp)
for file in "gshhg $H" "shapeline $W/shp/GSHHS_h_L1.shp"
  do
    o=$(field read_bytes old $file -5 10 41 52 land)
    n=$(field read_bytes new $file -5 10 41 52 land)
    check "France : fewer bytes read ($(basename ${file#* }), $o -> $n)" "yes" "$([ $n -lt $o ] && echo yes)"
  done

# 6. Bounds of the GSHHG headers : the points are within 1 degree (the margin of the test)
for f in $C/gshhg/GSHHS_bin/gshhs_[chilf].b $C/gshhg/WDBII_bin/wdb_*_[chilf].b
  do
    d=$(python3 -I $T/bbox.py $f | awk '{print $2}')
    check "header bounds within 1 degree of the points ($(basename $f) : $d)" "yes" \
          "$(awk -v d=$d 'BEGIN {if (d < 1.0) print "yes"}')"
  done

# 7. latmin alone turns the domain on (master tested latmax twice) : -90..-60 with lon 0..360 
#    equals latmin = -90 latmax = -60 ; latmin = 41 alone keeps only the points with 41 <= lat <= 0 : none
check "latmin alone : domain on (no point with 41 <= lat <= 0)" "0" "$(field points new gshhg $H 0 0 41 0 land)"

\rm -rf $W

echo "$fail failure(s)"
exit $fail
