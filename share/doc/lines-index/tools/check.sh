#!/bin/bash
# NP14 D : the index of pieces of GSHHG files gives the same lines as reading whole records.
# Run from the top of the source tree after the build : share/doc/lines-index/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/lines-index/tools
W=${TMPDIR:-/tmp}/glgrib-lines-index-check.$$
mkdir -p $W

g++ -std=c++17 -O2 -I$HOME/glgrib/usr/include -I$G/include $T/indexcheck.cc -o $W/indexcheck \
    -L$G/lib -lglGrib -Wl,-rpath,$G/lib || exit 1

fail=0
n=0

cd $G/share/glgrib

echo "## Same points and strips with and without the index (11 files, 6 boxes, 2 orders)"
for f in coastlines/gshhg/GSHHS_bin/gshhs_{c,l,i,h,f}.b coastlines/gshhg/WDBII_bin/wdb_borders_{i,h,f}.b \
         coastlines/gshhg/WDBII_bin/wdb_rivers_{i,h,f}.b
do
  for b in "-5.5 -0.5 45.5 49.5" "170 -170 -50 -30" "0 0 80 90" "0 0 -90 -60" "100 140 -10 30" "-100 -60 20 50"
  do
    a=$($W/indexcheck $f $b)
    c=$($W/indexcheck $f $b nobox)
    n=$((n+1))
    if echo "$a" | grep -q ': same' && echo "$c" | grep -q ': same' \
       && [ "${a##*checksum }" == "${c##*checksum }" ]
    then
      :
    else
      echo "FAILED $f box $b : $a / $c"
      fail=$((fail+1))
    fi
  done
done
echo "ok     $((n-fail)) of $n cases"

echo "## Times, gshhs_f.b (first read : whole records; again : pieces)"
for b in "-5.5 -0.5 45.5 49.5" "-13 6 41 54" "100 140 -10 30"
do
  echo "       $($W/indexcheck coastlines/gshhg/GSHHS_bin/gshhs_f.b $b | sed 's/^.*box/box/; s/, checksum.*//')"
done

cd $G
[ -z "${KEEP:-}" ] && \rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
