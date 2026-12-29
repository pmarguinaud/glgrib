#!/bin/bash
# Check that the images do not depend on the order of the values in the GRIB messages
# (scanning mode), and that regular Gaussian grids are drawn (SCANNING.md).
# Usage, from the top of the source tree, after the build : 
#   share/doc/scanning/tools/check.sh [glgrib-egl]     (default : build/bin/glgrib-egl)
# JOBS programs run at the same time (default : 4). Every file written goes to a temporary directory,
# removed when all the checks pass. Exit status : number of failures

set -u

G=$(pwd)
B=$(realpath "${1:-build/bin/glgrib-egl}")
D=$G/share/glgrib/testdata
W=$(mktemp -d "${TMPDIR:-/tmp}/glgrib-scanning-check.XXXXXX")
export GLGRIB_PREFIX=$G OMP_NUM_THREADS=2

g++ -O1 -o "$W/gribscan" "$G/share/doc/scanning/tools/gribscan.cc" -leccodes || exit 1

fail=0

check ()
{
  if [ "$3" == "$2" ]
  then
    echo "ok     $1"
  else
    echo "FAILED $1 : expected '$2', got '$3'"
    fail=$((fail+1))
  fi
}

# render NAME options... : one image, in the background
render ()
{
  local n=$W/$1
  shift
  while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-4}" ]
  do
    wait -n
  done
  (
    timeout 60 "$B" --render.offscreen.on --render.offscreen.format "$n-%N.png" --render.width 700 --render.height 500 \
      --render.antialiasing.off "$@" > "$n.txt" 2>&1 < /dev/null
    echo $? > "$n.status"
  ) &
}

# Number of pixels which differ
pixels () { compare -metric AE "$W/$1-0000.png" "$W/$2-0000.png" /dev/null 2>&1; }
# Number of colours : 1 when nothing is drawn
colours () { identify -format %k "$W/$1-0000.png" 2>&1; }
error () { grep -c "$2" "$W/$1.txt"; }

globe="--view.lon 10 --view.lat 30"
map="--view.projection LATLON --view.lon 0 --view.lat 0 --view.fov 30"
# Scanning modes : iScansNegatively, jScansPositively, jPointsAreConsecutive, alternativeRowScanning
# (the last one does not exist in GRIB1)
modes1=$(echo {0,1}{0,1}{0,1}0)
modes2=$(echo {0,1}{0,1}{0,1}{0,1})

modes () # NAME of a series of files
{
  case $1 in
    area|gauss2) echo $modes2 ;;
    *) echo $modes1 ;;
  esac
}

grib_copy -w count=1 "$D/uv200.grib" "$W/u.grib"
grib_copy -w count=2 "$D/uv200.grib" "$W/v.grib"
grib_copy -w count=1 "$D/sst.grib" "$W/sst.grib"
grib_copy -w count=1 "$(ls "$D"/eurat01/* | head -1)" "$W/area.grib"

# Input files

scan () # IN OUT MODE
{
  "$W/gribscan" scan "$1" "$2" ${3:0:1} ${3:1:1} ${3:2:1} ${3:3:1} || fail=$((fail+1))
}

for n in u v sst area
do
  for m in $(modes $n)
  do
    scan "$W/$n.grib" "$W/$n-$m.grib" $m
  done
done

for e in 1 2
do
  for k in regular reduced
  do
    for c in 0 1 2
    do
      "$W/gribscan" gauss "$W/$k$e$c.grib" $e 32 128 $k $c || fail=$((fail+1))
    done
  done
  for m in $(modes gauss$e)
  do
    scan "$W/regular${e}0.grib" "$W/gauss$e-$m.grib" $m
  done
done
grib_set -s longitudeOfFirstGridPointInDegrees=10 "$W/regular20.grib" "$W/shifted.grib"
grib_set -s N=64 "$W/regular20.grib" "$W/part.grib"

# Images

declare -A view=([u]=$globe [sst]=$map [area]="--view.lon 10 --view.lat 48 --view.fov 8" [gauss1]=$globe [gauss2]=$globe)

for n in "${!view[@]}"
do
  for m in $(modes $n)
  do
    render "$n-$m" ${view[$n]} --field[0].path "$W/$n-$m.grib"
  done
done

# Options of each type of field; the vector ones read u and v
declare -A opts=(
  [contour]="--field[0].type CONTOUR"
  [isofill]="--field[0].type ISOFILL"
  [arrows]="--field[0].type VECTOR"
  [barbs]="--field[0].type VECTOR --field[0].vector.arrow.off --field[0].vector.barb.on"
  [stream]="--field[0].type STREAM"
  [strips]="--field[0].geometry.triangle_strip.on"
  [gencoords]="--field[0].geometry.gencoords.on"
  [fit]="--field[0].geometry.gencoords.on --field[0].geometry.gaussian.fit.on"
  [points]="--field[0].scalar.points.on"
  [polar]="--view.projection POLAR_NORTH --view.lat 90"
  [hilo]="--field[0].type CONTOUR --field[0].hilo.on"
)

paths () # OPTION U V
{
  case $1 in
    arrows|barbs|stream) echo "$2 $3" ;;
    *) echo "$2" ;;
  esac
}

for o in "${!opts[@]}"
do
  for m in 0000 0100 1000 1110
  do
    render "$o-$m" $globe ${opts[$o]} --field[0].path $(paths $o "$W/u-$m.grib" "$W/v-$m.grib")
  done
  for k in regular reduced
  do
    render "$o-$k" $globe ${opts[$o]} --field[0].path $(paths $o "$W/${k}21.grib" "$W/${k}22.grib")
  done
done

for k in regular reduced
do
  render "ed1-$k" $globe --field[0].path "$W/${k}10.grib"
  render "ed2-$k" $globe --field[0].path "$W/${k}20.grib"
done

# Two fields with other orders are on the same grid
render diff-0 $globe --field[0].diff.on --field[0].path "$W/u-0000.grib" "$W/v-0000.grib"
render diff-1 $globe --field[0].diff.on --field[0].path "$W/u-0100.grib" "$W/v-1010.grib"

render triangles $globe --field[0].geometry.check.on --field[0].geometry.triangle_strip.off --field[0].path "$W/regular20.grib"
render shifted $globe --field[0].path "$W/shifted.grib"
render part $globe --field[0].path "$W/part.grib"

wait

# Comparisons

for n in u sst area gauss1 gauss2
do
  check "$n : something is drawn" yes "$([ "$(colours "$n-0000")" -gt 20 ] && echo yes)"
  for m in $(modes $n)
  do
    [ $m == 0000 ] || check "$n, scanning mode $m" 0 "$(pixels "$n-0000" "$n-$m")"
  done
done

for o in $(printf "%s\n" "${!opts[@]}" | sort)
do
  check "$o : something is drawn" yes "$([ "$(colours "$o-0000")" -gt 1 ] && [ "$(colours "$o-regular")" -gt 1 ] && echo yes)"
  for m in 0100 1000 1110
  do
    check "$o, scanning mode $m" 0 "$(pixels "$o-0000" "$o-$m")"
  done
  check "$o, regular Gaussian grid" 0 "$(pixels "$o-regular" "$o-reduced")"
done

for e in 1 2
do
  check "Regular Gaussian grid, GRIB $e" 0 "$(pixels "ed$e-regular" "ed$e-reduced")"
done

check "Difference of two fields with other scanning modes" 0 "$(pixels diff-0 diff-1)"
check "Triangles of a regular Gaussian grid" "0 1" "$(error triangles '>>\|jlat = ') $(error triangles 'checkTriangles OK')"
check "Shifted regular Gaussian grid refused" 1 "$(error shifted 'only when they cover the globe')"
check "Part of a regular Gaussian grid refused" 1 "$(error part 'only when they cover the globe')"
check "No crash" "" "$(cat "$W"/*.status | grep -v '^[01]$' | sort | uniq -c)"

if [ $fail == 0 ]
then
  rm -rf "$W"
else
  echo "$fail failures, files in $W"
fi

exit $fail
