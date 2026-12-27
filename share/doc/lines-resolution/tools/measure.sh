#!/bin/bash
# Read times of the coasts (level 1) and borders (class 1, countries) per resolution, whole globe and boxes of the view of auto
# (median of 5 warm runs, of 3 cold runs), with lineread of share/doc/coast-domain/tools;
# Markdown table on stdout. Run from the top of the tree after the build
G=$(pwd)
C=$G/share/glgrib/coastlines/gshhg
W=${TMPDIR:-/tmp}/glgrib-lines-resolution-measure.$$
mkdir -p $W
$G/share/doc/coast-domain/tools/build.sh $W > /dev/null 2>&1 || exit 1
LR=$W/lineread
median () { sort -n | awk '{a[NR]=$1} END {print a[int((NR+1)/2)]}'; }
field () { awk -v k=$1 '{for (i = 1; i < NF; i++) if ($i == k) print $(i+1)}'; }
echo "| file | box | points | warm ms | cold ms | MB read |"
echo "|---|---|---:|---:|---:|---:|"
# Boxes of the view read by auto at Brittany : h at 1 km/pixel (800 pixels high), f at 0.2 km/pixel
for c in "GSHHS_bin/gshhs land" "WDBII_bin/wdb_borders land"
  do
    set -- $c
    for r in c l i h f
      do
        for box in "globe:-180 180 -90 90" "h view:-13 6 41 54" "f view:-5.5 -0.5 45.5 49.5"
          do
            name=${box%%:*}; b=${box#*:}
            [ "$name" == "h view" ] && [ $r != h ] && continue
            [ "$name" == "f view" ] && [ $r != f ] && continue
            p=$C/$1_$r.b
            $LR new gshhg $p $b $2 > /dev/null
            w=$(for i in 1 2 3 4 5; do $LR new gshhg $p $b $2; done | field time_ms | median)
            k=$(for i in 1 2 3; do LINEREAD_COLD=1 $LR new gshhg $p $b $2; done | field time_ms | median)
            out=$($LR new gshhg $p $b $2)
            echo "| $(basename $p) | $name $([ "$name" != globe ] && echo "($b)") | $(echo $out | field points) | $w | $k | $(echo $out | field read_bytes | awk '{printf "%.1f", $1/1e6}') |"
          done
      done
  done
\rm -rf $W
