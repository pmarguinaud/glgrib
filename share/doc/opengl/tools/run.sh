#!/bin/bash
# Reproduce the findings of OPENGL.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/opengl/tools/run.sh > share/doc/opengl/tools/run.out 2>&1
# The trace of the 207 tests is made by alltests.sh (long : about 15 minutes with 6 jobs).

set -u

G=$(pwd)
T=$G/share/doc/opengl/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-opengl.$$
mkdir -p $W/p
ln -sfn $G/share $W/share

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# probe.cc uses Batch, which lives in the EGL backend plugin
g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends -lOpenGL || exit 1
g++ -std=c++11 -O1 -fPIC -shared $T/gltrace.cc -o $W/gltrace.so -ldl -lOpenGL || exit 1

GLGRIB="$G/bin/glgrib --render.backend egl --render.offscreen.on"

section ()
{
  echo
  echo "### $*"
}

trace ()
{
  # trace OUT glgrib options...
  local out=$1
  shift
  (cd $W && GLTRACE_OUT=$W/$out GLTRACE_SHADERS=$G/share/glgrib/shaders LD_PRELOAD=$W/gltrace.so "$@" > /dev/null 2>&1)
}

section "Context, limits, GL_EXTENSIONS (O5, O16)"
(cd $W && ./probe context 2>&1)

section "All programs compile and link (shader warnings are printed by Shader.cc)"
(cd $W && ./probe programs 2>&1)
(cd $W && time ./probe programs > /dev/null) 2>&1 | grep real

section "getOpenGLVersion (O1)"
(cd $W && ./probe version)
for v in 4.1 4.3 4.5 4.6
do
  (cd $W && $GLGRIB --render.offscreen.format V_%N.png --render.opengl.version $v --field[0].path $D/t850.grb > v.txt 2>&1)
  echo "--render.opengl.version $v : exit status $? $(grep -v '^backend' $W/v.txt | tail -1)"
done

section "GL_EXTENSIONS printed by --render.info.on (O16)"
(cd $W && $GLGRIB --render.offscreen.format V_%N.png --field[0].path $D/t850.grb --render.info.on 2>&1 | grep EXTENSIONS)

section "A program that failed to load stays in the cache (O9)"
(cd $W && ./probe failcache 2>&1)

section "Clone deleted while the first context is current (O2)"
(cd $W && ./probe clone p --grid.on --coast.on --render.width 200 --render.height 200 2>&1 | tail -1)
trace clone.trace $W/probe clone p --grid.on --coast.on --render.width 200 --render.height 200
grep '^ERROR' $W/clone.trace | sort | uniq -c

section "Two contexts that do not share their objects (O3)"
(cd $W && ./probe two p --grid.on --coast.on --render.width 200 --render.height 200 2>&1 | tail -1)

section "Field and landscape at the same scale : z-fighting (O4)"
k=0
for o in "--landscape.on" "" "--landscape.on --field[0].scale 1.001"
do
  k=$((k+1))
  rm -f $W/Z_*.png
  (cd $W && $GLGRIB --render.offscreen.format Z_%N.png --field[0].path $D/t850.grb $o --render.width 300 --render.height 300 > /dev/null 2>&1)
  mv $W/Z_0000.png $W/Z$k.png
done
echo "pixels that differ, field + landscape vs field alone : $(compare -metric AE $W/Z1.png $W/Z2.png null: 2>&1)"
echo "mean absolute error (0..1), field + landscape vs field alone : $(compare -metric MAE $W/Z1.png $W/Z2.png null: 2>&1)"
echo "pixels that differ, field (scale 1.001) + landscape vs field alone : $(compare -metric AE $W/Z3.png $W/Z2.png null: 2>&1)"
echo "mean absolute error (0..1), field (scale 1.001) + landscape vs field alone : $(compare -metric MAE $W/Z3.png $W/Z2.png null: 2>&1)"
echo "pixels of the globe (non-black) : $(convert $W/Z2.png -fill white +opaque black -format '%[fx:mean*w*h]' info:)"

section "RGB texture whose width is not a multiple of 4 (O6)"
for w in 300 301
do
  convert -size ${w}x150 xc:white -fill black -draw "rectangle 140,0 160,150" -type TrueColor PNG24:$W/stripe$w.png
  rm -f $W/S_*.png
  (cd $W && $GLGRIB --render.offscreen.format S_%N.png --landscape.on --landscape.path $W/stripe$w.png \
     --view.projection LATLON --render.width 400 --render.height 300 > /dev/null 2>&1)
  # Black pixels of the top and bottom rows : a vertical stripe stays at the same columns
  top=$(convert $W/S_0000.png -crop 400x1+0+5 txt:- | grep -c '#000000')
  first=$(convert $W/S_0000.png -crop 400x1+0+5 txt:- | grep '#000000' | head -1 | cut -d, -f1)
  last=$(convert $W/S_0000.png -crop 400x1+0+294 txt:- | grep '#000000' | head -1 | cut -d, -f1)
  echo "width $w : first black column at the top $first, at the bottom $last"
done

section "Bitmap (O7)"
(cd $W && ./probe bitmap p 2>&1)

section "Png (O8)"
(cd $W && ./probe png p 2>&1)
(cd $W && valgrind --leak-check=full ./probe png p 2>&1 | grep 'definitely lost in' | sed 's/^==[0-9]*== //')

section "Container : file without GRIB message (O10)"
(cd $W && ./probe container p 2>&1; echo "exit status $?")
(cd $W && $GLGRIB --render.offscreen.format R_%N.png --review.on --review.path p/notgrib.txt > /dev/null 2>&1; echo "glgrib --review.path notgrib.txt : exit status $?")

section "expand.pl : stale files, include cycle (O11)"
mkdir -p $W/exp/src/glGrib $W/exp/top/share/glgrib
cp -r $G/src/glGrib/shaders $W/exp/src/glGrib/
(cd $W/exp/src/glGrib && ./shaders/expand.pl ../../top && \rm -f shaders/src/TEST.gs && ./shaders/expand.pl ../../top \
  && echo "TEST.gs removed from the sources; installed : $(cd ../../top/share/glgrib/shaders && ls TEST.*)")
printf '#include "cyc_b.h"\n' > $W/exp/src/glGrib/shaders/include/cyc_a.h
printf '#include "cyc_a.h"\n' > $W/exp/src/glGrib/shaders/include/cyc_b.h
printf '#include "version.h"\n#include "cyc_a.h"\nvoid main () {}\n' > $W/exp/src/glGrib/shaders/src/CYC.vs
(cd $W/exp/src/glGrib && ulimit -v 2000000 && timeout 20 ./shaders/expand.pl ../../top > /dev/null 2>&1; echo "include cycle : exit status $? (124 : killed after 20 s)")

section "Calls per frame, objects per frame (O12, O13) : temperature + coast + grid + colour bar, 3 frames"
trace t850.trace $GLGRIB --render.offscreen.format F_%N.png --render.offscreen.frames 3 --field[0].path $D/t850.grb --coast.on --grid.on --colorbar.on
grep -E '^(FRAME|EXIT)' $W/t850.trace | tr '\t' ' ' | sed 's/ [a-zA-Z]*=0\b//g'

section "Debug output of glgrib (--render.debug.on) and of gltrace on contour_diff (O14)"
(cd $W && $GLGRIB --render.offscreen.format C_%N.png --field[0].diff.on --field[0].type CONTOUR \
   --field[0].path $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 \
   --field[0].scale 1.01 --landscape.on --landscape.color white --field[0].user_pref.off --render.debug.on 2>&1 | grep -v '^GL_\|^backend')

section "Uniforms (O15) : from the traces of alltests.sh, if present"
A=${ALLTESTS:-}
if [ -n "$A" ] && [ -d "$A" ]
then
  perl $T/uniforms.pl $G/share/glgrib/shaders $A/*/trace.out | sed -n '1,/^# Active/p'
  perl $T/uniforms.pl $G/share/glgrib/shaders $A/*/trace.out | sed -n '/^# Programs/,$p'
else
  echo "set ALLTESTS to the directory of alltests.sh"
fi

rm -rf $W
