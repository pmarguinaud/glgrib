#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/opengl/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/opengl/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-opengl-check.$$
mkdir -p $W/p
ln -sfn $G/share $W/share

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# probe.cc : the cases of OPENGL.md; fixprobe.cc : cases of the fixes
for p in probe fixprobe
do
  g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/$p.cc -o $W/$p \
      -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -Wl,-rpath,$G/lib:$G/lib/glgrib/backends -lOpenGL || exit 1
done
g++ -std=c++11 -O1 -fPIC -shared $T/gltrace.cc -o $W/gltrace.so -ldl -lOpenGL || exit 1

GLGRIB="$G/bin/glgrib --render.backend egl --render.offscreen.on"

fail=0
count=0

check ()
{
  local what=$1 expected=$2 got=$3
  count=$((count+1))
  if [ "$got" == "$expected" ]
  then
    echo "ok     $what"
  else
    echo "FAIL   $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

trace ()
{
  # trace OUT glgrib options...
  local out=$1
  shift
  (cd $W && GLTRACE_OUT=$W/$out GLTRACE_SHADERS=$G/share/glgrib/shaders LD_PRELOAD=$W/gltrace.so "$@" > /dev/null 2>&1)
}

echo "## O1 : --render.opengl.version"
check "3.3, 4.1, 4.2, 4.6 parsed" "3.3 4.1 4.2 4.6" \
      "$($W/probe version | awk '$2 ~ /^(4.1|4.2|4.6|3.3)$/ { printf "%s%d.%d", (n++ ? " " : ""), $5, $7 }')"
for v in 4.1 4.2 4.6
do
  (cd $W && $GLGRIB --render.offscreen.format V_%N.png --render.opengl.version $v --field[0].path $D/t850.grb > v.txt 2>&1)
  check "--render.opengl.version $v runs" 0 $?
done
(cd $W && $GLGRIB --render.offscreen.format V_%N.png --render.opengl.version 9.9 --field[0].path $D/t850.grb > v.txt 2>&1)
check "--render.opengl.version 9.9 : the version is named" "Cannot create an OpenGL 9.9 context" \
      "$(grep -o 'Cannot create an OpenGL 9.9 context' $W/v.txt)"

echo "## O2 : GL objects deleted in their own context"
out=$(cd $W && ./probe clone p --grid.on --coast.on --render.width 200 --render.height 200 2>&1 | tail -1)
check "first window draws the same after deleting its clone" "10843 10843 10843" \
      "$(echo "$out" | sed 's/.*A before \([0-9]*\), clone \([0-9]*\), A after deleting the clone \([0-9]*\)/\1 \2 \3/')"
trace clone.trace $W/probe clone p --grid.on --coast.on --render.width 200 --render.height 200
check "no GL error in the trace of the clone case" 0 "$(grep -c '^ERROR' $W/clone.trace)"

echo "## O3 : contexts share with a root context"
out=$(cd $W && ./probe two p --grid.on --coast.on --render.width 200 --render.height 200 2>&1 | tail -1)
check "second Batch draws as the first" "10843 10843" \
      "$(echo "$out" | sed 's/.*first context \([0-9]*\), second context \([0-9]*\)/\1 \2/')"

echo "## O6 : pixel alignment"
for w in 300 301
do
  convert -size ${w}x150 xc:white -fill black -draw "rectangle 140,0 160,150" -type TrueColor PNG24:$W/stripe$w.png
  rm -f $W/S_*.png
  (cd $W && $GLGRIB --render.offscreen.format S_%N.png --landscape.on --landscape.path $W/stripe$w.png \
     --view.projection LATLON --render.width 400 --render.height 300 > /dev/null 2>&1)
  first=$(convert $W/S_0000.png -crop 400x1+0+5 txt:- | grep '#000000' | head -1 | cut -d, -f1)
  last=$(convert $W/S_0000.png -crop 400x1+0+294 txt:- | grep '#000000' | head -1 | cut -d, -f1)
  check "PNG landscape $w pixels wide : vertical stripe" "$first" "$last"
done
(cd $W && $GLGRIB --render.offscreen.format O_%N.png --field[0].path $D/t850.grb --render.width 301 --render.height 157 > /dev/null 2>&1)
check "snapshot of a 301 x 157 image : size" "301x157" "$(identify -format '%wx%h' $W/O_0000.png)"

echo "## O7 : BMP reader"
out=$(cd $W && ./probe bitmap p 2>&1)
for s in 4x2 3x2 5x2
do
  check "24-bit BMP $s" "0 wrong" "$(echo "$out" | grep "BMP $s 24 bits" | grep -o '[0-9]* wrong')"
done
check "32-bit BMP read as BGRX" "first pixel 200,0,0" "$(echo "$out" | grep -o 'BMP 4x2 32 bits.*' | grep -o 'first pixel.*')"
check "top-down BMP" "read as 4x2" "$(echo "$out" | grep 'top-down' | grep -o 'read as 4x2')"
check "BMP of 2 bytes : exception" "exception" "$(echo "$out" | grep 'BMP of 2 bytes' | grep -o exception)"
printf 'XX%052d' 0 > $W/p/notbmp.bmp
(cd $W && $GLGRIB --render.offscreen.format B_%N.png --scene.image.on --scene.image.path $W/p/notbmp.bmp > b.txt 2>&1)
check "--image.path of a file that is not a BMP : message" "Not a BMP file" "$(grep -o 'Not a BMP file' $W/b.txt | head -1)"

echo "## O8 : PNG reader and writer"
out=$(cd $W && ./probe png p 2>&1)
check "WritePng to /dev/full : exception" "exception" "$(echo "$out" | grep 'WritePng /dev/full' | grep -o exception)"
check "ReadPng of a truncated file : exception" "exception" "$(echo "$out" | grep 'ReadPng truncated' | grep -o exception)"
check "ReadPng GL_RED : exception" "exception" "$(echo "$out" | grep 'ReadPng GL_RED' | grep -o exception)"
check "no memory definitely lost (valgrind)" "" \
      "$(cd $W && valgrind --leak-check=full ./probe png p 2>&1 | grep 'definitely lost in')"

echo "## O9 : Program"
out=$(cd $W && ./probe failcache 2>&1)
check "failed load not cached : two exceptions" 2 "$(echo "$out" | grep -c 'exception')"
check "message names the stage" 2 "$(echo "$out" | grep -c 'the vertex shader of program NOSUCH')"
mkdir -p $W/bad/src/glGrib $W/bad/top
cp -r $G/src/glGrib/shaders $W/bad/src/glGrib/
printf 'float f ()\n{\n  return undefined_name;\n}\n' > $W/bad/src/glGrib/shaders/include/bad.h
printf '#include "version.h"\n#include "bad.h"\nvoid main () { gl_Position = vec4 (f ()); }\n' > $W/bad/src/glGrib/shaders/src/BAD.vs
printf '#include "version.h"\nout vec4 color;\nvoid main () { color = vec4 (1.0); }\n' > $W/bad/src/glGrib/shaders/src/BAD.fs
(cd $W/bad/src/glGrib && ./shaders/expand.pl ../../top)
out=$(cd $W && GLGRIB_PREFIX=$W/bad/top ./fixprobe badshader 2>&1)
check "compile error : stage named" 1 "$(echo "$out" | grep -c 'Error compiling the vertex shader of program BAD')"
check "compile error : line 3 of include/bad.h (source 2)" "2:3 source 2 : include/bad.h" \
      "$(echo "$out" | grep -o '^2:3' | head -1) $(echo "$out" | grep -o 'source 2 : include/bad.h')"

echo "## O10 : Container"
(cd $W && ./probe container p > c.txt 2>&1)
check "getNextExt on a file without GRIB message" 0 $?
(cd $W && $GLGRIB --render.offscreen.format R_%N.png --review.on --review.path p/notgrib.txt > /dev/null 2>&1)
check "--review.path of a file without GRIB message" 0 $?
check "iterator over a file without GRIB message" "messages 0, next '', prev ''" "$(cd $W && ./fixprobe container p 2>&1)"

echo "## O11 : expand.pl"
mkdir -p $W/exp/src/glGrib $W/exp/top
cp -r $G/src/glGrib/shaders $W/exp/src/glGrib/
(cd $W/exp/src/glGrib && ./shaders/expand.pl ../../top && \rm -f shaders/src/TEST.gs && touch -d '2000-01-01' ../../top/share/glgrib/shaders/* \
 && ./shaders/expand.pl ../../top)
check "stale TEST.gs removed" "TEST.fs TEST.vs" "$(cd $W/exp/top/share/glgrib/shaders && echo TEST.*)"
check "unchanged files not rewritten" 0 "$(find $W/exp/top/share/glgrib/shaders -type f -newermt '2001-01-01' | wc -l)"
check "every installed shader starts with its source table" 55 "$(cd $G/share/glgrib/shaders && for f in *; do head -1 $f; done | grep -c '^// source 0 : src/')"
printf '#include "cyc_b.h"\n' > $W/exp/src/glGrib/shaders/include/cyc_a.h
printf '#include "cyc_a.h"\n' > $W/exp/src/glGrib/shaders/include/cyc_b.h
printf '#include "version.h"\n#include "cyc_a.h"\nvoid main () {}\n' > $W/exp/src/glGrib/shaders/src/CYC.vs
(cd $W/exp/src/glGrib && ulimit -v 2000000 && timeout 20 ./shaders/expand.pl ../../top > cyc.txt 2>&1)
check "include cycle : error, not killed" "1" "$([ $? -ne 124 ] && grep -c 'Include cycle' $W/exp/src/glGrib/cyc.txt)"
check "all programs compile and link" "27 programs linked, 0 failed" "$(cd $W && ./probe programs 2>&1 | tail -1)"

echo "## O12, O13 : framebuffer kept, one glUseProgram per switch"
trace t850.trace $GLGRIB --render.offscreen.format F_%N.png --render.offscreen.frames 3 --field[0].path $D/t850.grb --coast.on --grid.on --colorbar.on
check "no texture created in frames 1 and 2" "0 0" "$(grep '^FRAME' $W/t850.trace | sed -n '2,3p' | grep -o 'genTex=[0-9]*' | cut -d= -f2 | tr '\n' ' ' | sed 's/ $//' | sed 's/^$/0 0/')"
check "no redundant glUseProgram" "0 0 0" "$(grep '^FRAME' $W/t850.trace | grep -o 'useProgramSame=[0-9]*' | cut -d= -f2 | tr '\n' ' ' | sed 's/ $//')"
check "objects deleted at exit" "delBuffers=18 delVA=6 delTex=3" "$(grep '^EXIT' $W/t850.trace | grep -o 'del[A-Za-z]*=[0-9]*' | tr '\n' ' ' | sed 's/ $//')"

echo "## O14 : GL errors"
(cd $W && $GLGRIB --render.offscreen.format C_%N.png --field[0].diff.on --field[0].type CONTOUR \
   --field[0].path $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 \
   --field[0].scale 1.01 --landscape.on --landscape.color white --field[0].user_pref.off --render.debug.on > d.txt 2>&1)
check "contour_diff with --render.debug.on : no GL error" "0 0" "$? $(grep -c 'ERROR\|OpenGL error' $W/d.txt)"
out=$(cd $W && ./fixprobe debug 2>&1)
check "GL error : debug message on stderr with the program" 1 "$(echo "$out" | grep -c 'ERROR .*| MONO .*GL_INVALID_VALUE in glDrawArraysInstanced')"
check "GL error : glCheck throws" 1 "$(echo "$out" | grep -c 'glCheck : exception OpenGL error INVALID_VALUE in fixprobe')"

echo "## O15 : uniform names"
(cd $W && $GLGRIB --render.offscreen.format U_%N.png --field[0].path $D/t850.grb --coast.on --grid.on --colorbar.on \
   --scene.title.on --render.debug.on > u.txt 2>&1)
check "field, coast, grid, colour bar, title : no warning" 0 "$(grep -c 'Warning : uniform' $W/u.txt)"
(cd $W && $GLGRIB --render.offscreen.format U_%N.png --field[0].path $D/discrete/SURFTEMPERATURE.grb \
   --field[0].scalar.points.on --render.debug.on > u.txt 2>&1)
check "scalar points : reliefLight reported (left as a decision)" 1 "$(grep -c 'Warning : uniform reliefLight is not active in program SCALAR_POINTS' $W/u.txt)"
check "no dead uniform declaration (valmin, Nz)" 0 \
      "$(cat $G/share/glgrib/shaders/POINTS.vs $G/share/glgrib/shaders/STREAM.fs | grep -c "^uniform float valmin;")"
check "VERTICAL.vs declares no Nz" 0 "$(grep -c 'Nz' $G/src/glGrib/shaders/src/VERTICAL.vs)"

echo "## O16 : GL_EXTENSIONS"
out=$(cd $W && $GLGRIB --render.offscreen.format X_%N.png --field[0].path $D/t850.grb --render.info.on 2>&1 | grep '^GL_EXTENSIONS')
check "extensions listed" "GL_ARB_compute_shader" "$(echo "$out" | grep -o 'GL_ARB_compute_shader')"

echo "## O17 : dead code (not the Test object)"
check "no if (0) in OpenGL.h" 0 "$(grep -c 'if (0)' $G/include/glGrib/OpenGL.h)"
check "Program not copyable" 1 "$(grep -c 'Program (const Program &) = delete' $G/include/glGrib/Program.h)"

rm -rf $W

echo
echo "$((count-fail)) ok, $fail failed"
exit $fail
