#!/bin/bash
# Reproduce the findings of PALETTE.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/palette/tools/run.sh

set -u

G=$(pwd)
T=$G/share/doc/palette/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-palette.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# probe.cc uses Batch, which lives in the EGL backend plugin
g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

section ()
{
  echo
  echo "### $*"
}

section "Palettes : colours of some values (CPU and shader)"
for c in cold_hot cold_hot_temp cloud gradient discrete discrete_more_values fixed_no_values \
         fixed_more_values ncolors rainbow rainbow2 short roundtrunc equal
do
  $W/probe $c 2>&1
  status=$?
  [ $status -ne 0 ] && echo "   exit status $status"
done

section "Colour bar : format of the labels"
for f in "%6.4g" "%s" "%40.30f" "%d"
do
  (cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png \
           --field[0].path $D/t850.grb --colorbar.on --colorbar.format "$f" > out.txt 2>&1)
  echo "format '$f' : exit status $? $(tail -1 $W/out.txt)"
done

rm -rf $W
