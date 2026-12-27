#!/bin/bash
# Read time (warm page cache : median of 5 runs ; cold : median of 3 runs after
# dropping the file from the page cache), bytes read, maximum resident memory,
# master 18049ab8 (old) and this branch (new) ; Markdown table on stdout
# measure.sh BUILD_DIR SHP_DIR (copies of the shapefiles : the reader may write a .db)
BUILD=${1:-/home/marguina/glgrib/tmp-study/coast-domain/build}
SHP=${2:-/home/marguina/glgrib/tmp-study/coast-domain/shp}
TOP=$(cd $(dirname $0)/../../../.. && pwd)
G=$TOP/share/glgrib/coastlines/gshhg/GSHHS_bin
LR=$BUILD/lineread
declare -A w c b m

median () { sort -n | awk '{a[NR]=$1} END {print a[int((NR+1)/2)]}'; }
field () { awk -v k=$1 '{for (i = 1; i < NF; i++) if ($i == k) print $(i+1)}'; }

echo "| file | domain | points | warm ms old | new | cold ms old | new | MB read old | new | max RSS MB old | new |"
echo "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|"
for file in "gshhg $G/gshhs_c.b" "gshhg $G/gshhs_h.b" "gshhg $G/gshhs_f.b" "shapeline $SHP/GSHHS_h_L1.shp"
  do
    set -- $file
    fmt=$1; path=$2
    for dom in "globe:0 0 0 0" "France:-5 10 41 52" "10x10:100 110 0 10" "across 180:170 190 -50 -30"
      do
        name=${dom%%:*}; box=${dom#*:}
        line="| $(basename $path) | $name $([ "$name" != globe ] && echo "($box)")"
        for v in old new; do $LR $v $fmt $path $box > /dev/null; done
        for v in old new
          do
            w[$v]=$(for i in 1 2 3 4 5; do $LR $v $fmt $path $box; done | field time_ms | median)
            c[$v]=$(for i in 1 2 3; do LINEREAD_COLD=1 $LR $v $fmt $path $box; done | field time_ms | median)
            out=$($LR $v $fmt $path $box)
            pts=$(echo $out | field points)
            b[$v]=$(echo $out | field read_bytes | awk '{printf "%.1f", $1/1e6}')
            m[$v]=$(echo $out | field maxrss_kb | awk '{printf "%.0f", $1/1024}')
          done
        echo "$line | $pts | ${w[old]} | ${w[new]} | ${c[old]} | ${c[new]} | ${b[old]} | ${b[new]} | ${m[old]} | ${m[new]} |"
      done
  done
