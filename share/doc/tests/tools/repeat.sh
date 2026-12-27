#!/bin/bash
# Render tests several times and measure the run-to-run differences.
# Usage: repeat.sh TREE WORK N TEST...
#   TREE : a built source tree (bin/glgrib-egl, lib/, share/, scripts/)
#   WORK : scratch directory; the renders go to WORK/<test>/<run>/
#   N    : number of runs of each test
# Prints, for each test and each run after the first, the output of
# aediff.pl against the first run, and the time of each run (seconds).
# GLGRIB_BIN, if set, replaces TREE/bin/glgrib-egl (see wrap.sh).
# The tests run in WORK (symbolic links to TREE/share and TREE/scripts):
# nothing is written in TREE.

export MESA_SHADER_CACHE_DISABLE=true

tree=$1 work=$2 n=$3
shift 3
T=$(cd $(dirname $0) && pwd)

mkdir -p $work/run
cd $work/run || exit 1
ln -sfn $tree/share share
ln -sfn $tree/scripts scripts

for t in "$@"
  do
    for i in $(seq 1 $n)
      do
        rm -rf test.run/$t TEST*.png
        s=$(date +%s.%N)
        NAME=$t AUTO=1 NOMOVIE=1 GLGRIB_BIN=${GLGRIB_BIN:-$tree/bin/glgrib-egl} LD_LIBRARY_PATH=$tree/lib \
          timeout 300 perl scripts/runtest.pl < /dev/null > $work/$t.$i.log 2>&1
        e=$(date +%s.%N)
        mkdir -p $work/$t/$i/$t
        \cp -f test.run/$t/TEST_*.png $work/$t/$i/$t/ 2> /dev/null
        printf "time %-22s run %d %6.1f s\n" $t $i $(echo "$e - $s" | bc)
      done
    for i in $(seq 2 $n)
      do
        printf "run 1 vs %d: " $i
        perl $T/aediff.pl $work/$t/1 $work/$t/$i $t
      done
  done
rm -rf $work/run/test.run
