#!/bin/bash
# Run every test of scripts/runtest.pl with the gltrace.so library preloaded;
# one directory per test in $W, trace in $W/<test>/trace.out.
# Usage (from the top of the source tree) : share/doc/opengl/tools/alltests.sh [W] [JOBS]
# Then : share/doc/opengl/tools/uniforms.pl $W/*/trace.out

set -u

G=$(pwd)
T=$G/share/doc/opengl/tools
W=${1:-${TMPDIR:-/tmp}/glgrib-opengl}
J=${2:-6}
mkdir -p $W

g++ -std=c++11 -O1 -fPIC -shared $T/gltrace.cc -o $W/gltrace.so -ldl -lOpenGL || exit 1

export G W

one ()
{
  name=$1
  mkdir -p $W/$name
  cd $W/$name
  ln -sfn $G/share share
  GLTRACE_OUT=$W/$name/trace.out GLTRACE_SHADERS=$G/share/glgrib/shaders \
  LD_PRELOAD=$W/gltrace.so GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true \
  NAME=$name AUTO=1 NOMOVIE=1 \
    timeout 600 perl $G/scripts/runtest.pl > out.txt 2>&1
  echo "$name $?"
}
export -f one

HELP=1 perl scripts/runtest.pl 2>&1 | sed -n 's/^\* //p' | xargs -P $J -I{} bash -c 'one {}' > $W/status.txt
