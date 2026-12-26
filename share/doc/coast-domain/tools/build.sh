#!/bin/bash
# Build lineread in $1 : the readers of the tree (libglGrib) and those of the tip of #50 lines-fixes
# 31b03abd (old : same output, no read-time skip; master 18049ab8 before the merge of #50);
# BASE=commit : the old readers of another commit
set -e
TOP=$(cd $(dirname $0)/../../../.. && pwd)
OUT=${1:-$TOP/../tmp-study/coast-domain/build}
BASE=${BASE:-31b03abd}
mkdir -p $OUT
cd $TOP
git show $BASE:src/glGrib/GSHHG.cc > $OUT/GSHHG_old.cc
git show $BASE:src/glGrib/ShapeLib.cc > $OUT/ShapeLib_old.cc
FLAGS="-O2 -std=c++17 -I$TOP/include -I$HOME/glgrib/usr/include"
# Readers of #50 : ShapeLib::read has a flag lines (seams of the polygons dropped)
grep -q "bool lines" $OUT/ShapeLib_old.cc && FLAGS="$FLAGS -DSHAPELIB_LINES"
g++ $FLAGS -DGSHHG=GSHHG_old -c $OUT/GSHHG_old.cc -o $OUT/GSHHG_old.o
g++ $FLAGS -DShapeLib=ShapeLib_old -c $OUT/ShapeLib_old.cc -o $OUT/ShapeLib_old.o
g++ $FLAGS $TOP/share/doc/coast-domain/tools/lineread.cc $OUT/GSHHG_old.o $OUT/ShapeLib_old.o \
  -L$TOP/lib -Wl,-rpath,$TOP/lib -lglGrib -lshp -lsqlite3 -o $OUT/lineread
