#!/bin/bash
# Build and run gridcheck (see gridcheck.cc) against the EGL library of this
# source tree, on the grids of the test data; arguments are passed to gridcheck

set -e

TOP=$(cd $(dirname $0)/../../../.. && pwd)
EXE=${GRIDCHECK:-$TOP/share/doc/projection/tools/gridcheck.x}

g++ -fopenmp -std=c++11 -Wall -O2 -DGLGRIB_USE_EGL -I$HOME/glgrib/usr/include -I$TOP/include \
    -o $EXE $TOP/share/doc/projection/tools/gridcheck.cc \
    -L$TOP/lib -lglGrib-egl -Wl,-rpath,$TOP/lib -lEGL -lGL -leccodes

T=$TOP/share/glgrib/testdata

cd $TOP
export GLGRIB_PREFIX=$TOP
$EXE "$@" \
  $T/z500.grb \
  $T/eurat01/pl_150_clwc.grib2 \
  $T/t1798/SURFNEBUL.BASSE.grb \
  $T/t1198c2.2/SURFNEBUL.BASSE.grb \
  $T/aro2.5/SURFIND.TERREMER.grb \
  $T/aro1.3/SURFTEMPERATURE.grb
