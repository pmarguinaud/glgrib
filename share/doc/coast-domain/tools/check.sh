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

# 8. Q13 : --*.lines.fit.on restricts the lines to the lat/lon box of the fields. The box glgrib
#    uses is checked through images : fit on gives the same image as the bounds computed by
#    fieldbox.py from all the grid points (with the margin, 2 degrees by default)
D=$G/share/glgrib/testdata
GG="env GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true timeout 120 $G/bin/glgrib --render.backend egl"
COMMON="--landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black
        --coast.lines.path $C/gshhg/GSHHS_bin/gshhs_i.b --render.width 500 --render.height 400"

# Render $W/NAME.png with the options that follow
img ()
{
  local out=$1; shift
  (cd $W && $GG --render.offscreen.on --render.offscreen.format $out.png $COMMON "$@" > $out.log 2>&1)
}

ae ()
{
  compare -metric AE $W/$1.png $W/$2.png /dev/null 2>&1
}

# Same image, up to the run-to-run noise of the driver (MSAA : up to about 10 pixels for the
# same command line); the lines removed by a domain change thousands of pixels
same ()
{
  local n=$(ae $1 $2)
  [ "$n" -le 20 ] && echo "yes" || echo "no ($n pixels)"
}

differ ()
{
  [ "$(ae $1 $2)" -gt 200 ] && echo yes
}

# Synthetic grids written in $W : a lat/lon grid across 180 (150..224, 20..72), a band around
# the North Pole (lat 54..90, all longitudes)
grib_set -s longitudeOfFirstGridPointInDegrees=150,longitudeOfLastGridPointInDegrees=224 \
  $D/eurat01/10_0_unknown.grib2 $W/dateline.grib2
grib_set -s latitudeOfFirstGridPointInDegrees=90,latitudeOfLastGridPointInDegrees=54,jDirectionIncrementInDegrees=0.1 \
  $D/t850.grb $W/band.grb

ARO=$D/aro2.5/SURFTEMPERATURE.grb
EUR=$D/eurat01/lfpw_0_0_0_pl_1000_t.grib2

# Global grids : no restriction (lat/lon and Gaussian)
check "fieldbox.py : global grid, no box" "none" "$(python3 -I $T/fieldbox.py $D/t850.grb)"
for f in $D/t850.grb $D/t49/Z.grb
  do
    n=$(basename $f .grb)
    img glob_off_$n --field[0].path $f --view.lon 2 --view.lat 46 --view.fov 20
    img glob_fit_$n --field[0].path $f --view.lon 2 --view.lat 46 --view.fov 20 --coast.lines.fit.on
    check "global grid ($n) : fit on = fit off" "yes" "$(same glob_off_$n glob_fit_$n)"
  done

# Limited areas : Lambert (AROME 2.5 km), lat/lon across Greenwich (eurat01), lat/lon across 180,
# polar band (all longitudes, latitude limit only)
for c in "aro $ARO 2 46.7 9" "eur $EUR 5 47 14" "dateline $W/dateline.grib2 180 45 14" "band $W/band.grb 0 70 14"
  do
    set -- $c
    box=$(python3 -I $T/fieldbox.py $2)
    img lam_off_$1 --field[0].path $2 --view.lon $3 --view.lat $4 --view.fov $5
    img lam_fit_$1 --field[0].path $2 --view.lon $3 --view.lat $4 --view.fov $5 --coast.lines.fit.on
    img lam_box_$1 --field[0].path $2 --view.lon $3 --view.lat $4 --view.fov $5 $box
    check "$1 : fit on = explicit box ($box)" "yes" "$(same lam_fit_$1 lam_box_$1)"
    check "$1 : fit on removes lines" "yes" "$(differ lam_fit_$1 lam_off_$1)"
  done
check "fieldbox.py : across 180, box 148..226" "yes" \
      "$(python3 -I $T/fieldbox.py $W/dateline.grib2 | grep -q 'lonmin 148.0000 --coast.lines.lonmax 226.0000' && echo yes)"
check "fieldbox.py : polar band, all longitudes, 52..90" "yes" \
      "$(python3 -I $T/fieldbox.py $W/band.grb | grep -q 'lonmin -180.0000 --coast.lines.lonmax 180.0000 --coast.lines.latmin 52.0000 --coast.lines.latmax 90.0000' && echo yes)"

# Margin 0 : the box of the points
img margin0_fit --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 --coast.lines.fit.on --coast.lines.fit.margin 0
img margin0_box --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 $(python3 -I $T/fieldbox.py $ARO 0)
check "aro : margin 0 = explicit box with no margin" "yes" "$(same margin0_fit margin0_box)"

# Union of the boxes of the fields : eurat01 (-32..42) and the grid across 180 (150..224) ; the
# smallest arc holding both is 150..402, so 148..404 and 18..74 with the margin
img union_fit --field[0].path $D/eurat01/10_0_unknown.grib2 --field[1].path $W/dateline.grib2 \
    --view.lon 100 --view.lat 60 --view.fov 30 --coast.lines.fit.on
img union_box --field[0].path $D/eurat01/10_0_unknown.grib2 --field[1].path $W/dateline.grib2 \
    --view.lon 100 --view.lat 60 --view.fov 30 \
    --coast.lines.lonmin 148 --coast.lines.lonmax 404 --coast.lines.latmin 18 --coast.lines.latmax 74
check "union of two fields (eurat01, across 180) = 148..404 18..74" "yes" "$(same union_fit union_box)"

# Explicit bounds win over fit
img expl_fit --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 --coast.lines.fit.on \
    --coast.lines.lonmin -5 --coast.lines.lonmax 10 --coast.lines.latmin 41 --coast.lines.latmax 52
img expl_box --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 \
    --coast.lines.lonmin -5 --coast.lines.lonmax 10 --coast.lines.latmin 41 --coast.lines.latmax 52
check "explicit bounds win over fit" "yes" "$(same expl_fit expl_box)"

# Other line layers : borders
img border_fit --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 --coast.off --border.on --border.lines.color red --border.lines.fit.on
img border_box --field[0].path $ARO --view.lon 2 --view.lat 46.7 --view.fov 9 --coast.off --border.on --border.lines.color red \
    $(python3 -I $T/fieldbox.py $ARO 2 --border.lines)
check "borders : fit on = explicit box" "yes" "$(same border_fit border_box)"
check "borders : fit on removes lines" "yes" "$(img border_off --field[0].path $ARO --view.lon 2 --view.lat 46.7 \
      --view.fov 9 --coast.off --border.on --border.lines.color red; differ border_fit border_off)"

# No field : no restriction
img nofield_off --view.lon 2 --view.lat 46.7 --view.fov 9
img nofield_fit --view.lon 2 --view.lat 46.7 --view.fov 9 --coast.lines.fit.on
check "no field : fit on = fit off" "yes" "$(same nofield_off nofield_fit)"

# The lines follow the fields changed from the shell, and are read again only when the box
# changes (the field is hidden : its palette would depend on the previous fields; a hidden field
# counts as the others); the coast file is opened once at start, not again for another field on the same
# grid, once more for a field on another grid
printf '%s\n' "set --field[0].path $D/eurat01/pl_1000_r.grib2" "sleep 1" \
              "set --field[0].path $W/dateline.grib2" "sleep 1" "snapshot" "sleep 1" > $W/shell.in
(cd $W && strace -f -e trace=openat -o $W/strace.out env GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true \
   timeout 120 $G/bin/glgrib --render.backend egl --shell.on --shell.script $W/shell.in $COMMON \
   --field[0].path $EUR --field[0].visible.off --view.lon 180 --view.lat 45 --view.fov 14 --coast.lines.fit.on \
   > shell.log 2>&1)
img shell_direct --field[0].path $W/dateline.grib2 --field[0].visible.off --view.lon 180 --view.lat 45 --view.fov 14 \
    --coast.lines.fit.on
\mv -f $W/snapshot_0000.png $W/shell_snapshot.png
check "shell : lines follow the new field" "yes" "$(same shell_snapshot shell_direct)"
check "shell : coast file opened twice (start, new grid)" "2" "$(grep -c 'gshhs_i.b.*= [0-9]' $W/strace.out)"

# KEEP=1 : keep the work directory (images of the checks 8)
[ -z "${KEEP:-}" ] && \rm -rf $W

echo "$fail failure(s)"
exit $fail
