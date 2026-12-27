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
g++ -std=c++11 -O1 -fPIC -shared $T/gllimit.cc -o $W/gllimit.so -ldl || exit 1

# EGL runs : without DISPLAY (with it, EGL goes through X and prints DRI3 warnings on Xvfb); the GLFW
# cases below use DISPLAY when it is set
GLGRIB="env -u DISPLAY $G/bin/glgrib --render.backend egl --render.offscreen.on"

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
# The same count three times (10843 on opengl-fixes alone; the grid and coastlines of the other fix PRs change it)
check "first window draws the same after deleting its clone" "same" \
      "$(echo "$out" | sed 's/.*A before \([0-9]*\), clone \([0-9]*\), A after deleting the clone \([0-9]*\)/\1 \2 \3/' \
         | awk '{print (($1 > 5000) && ($1 == $2) && ($2 == $3)) ? "same" : $0}')"
trace clone.trace $W/probe clone p --grid.on --coast.on --render.width 200 --render.height 200
check "no GL error in the trace of the clone case" 0 "$(grep -c '^ERROR' $W/clone.trace)"

echo "## O3 : contexts share with a root context"
out=$(cd $W && ./probe two p --grid.on --coast.on --render.width 200 --render.height 200 2>&1 | tail -1)
check "second Batch draws as the first" "same" \
      "$(echo "$out" | sed 's/.*first context \([0-9]*\), second context \([0-9]*\)/\1 \2/' \
         | awk '{print (($1 > 5000) && ($1 == $2)) ? "same" : $0}')"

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
check "size and getExt (getNextExt before #46) on a file without GRIB message" 0 $?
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
# Merged tree : 20 buffers since the other fix PRs (18 on opengl-fixes alone); every object created is deleted
check "objects deleted at exit" "liveBuffers=0 liveVA=0 liveTex=0" "$(grep '^EXIT' $W/t850.trace | grep -o 'live\(Buffers\|VA\|Tex\)=[0-9]*' | tr '\n' ' ' | sed 's/ $//')"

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
check "scalar points : no warning (reliefLight used by SCALAR_POINTS)" 0 "$(grep -c 'Warning : uniform' $W/u.txt)"
check "no dead uniform declaration (valmin, Nz)" 0 \
      "$(cat $G/share/glgrib/shaders/POINTS.vs $G/share/glgrib/shaders/STREAM.fs | grep -c "^uniform float valmin;")"
check "VERTICAL.vs declares no Nz" 0 "$(grep -c 'Nz' $G/src/glGrib/shaders/src/VERTICAL.vs)"

echo "## O16 : GL_EXTENSIONS"
out=$(cd $W && $GLGRIB --render.offscreen.format X_%N.png --field[0].path $D/t850.grb --render.info.on 2>&1 | grep '^GL_EXTENSIONS')
check "extensions listed" "GL_ARB_compute_shader" "$(echo "$out" | grep -o 'GL_ARB_compute_shader')"

echo "## O17 : dead code"
check "no if (0) in OpenGL.h" 0 "$(grep -c 'if (0)' $G/include/glGrib/OpenGL.h)"
check "Program not copyable" 1 "$(grep -c 'Program (const Program &) = delete' $G/include/glGrib/Program.h)"

echo "## X2 : metadata of the snapshots (--render.offscreen.metadata.on)"
pngkeys ()
{
  python3 -c '
import struct, sys
d = open (sys.argv[1], "rb").read (); i = 8; k = []
while i < len (d):
  n, = struct.unpack (">I", d[i:i+4])
  if d[i+4:i+8] == b"tEXt":
    k.append (d[i+8:i+8+n].split (b"\0")[0].decode ())
  i += 12 + n
print (" ".join (k))' $1
}
mkdir -p $W/m1 $W/m2
(cd $W/m1 && $GLGRIB --render.offscreen.format M.png --coast.on --render.width 200 --render.height 200 > /dev/null 2>&1)
check "default : Author, Creator, Options, Time" "Author Creator Options Time" "$(pngkeys $W/m1/M.png)"
(cd $W/m1 && $GLGRIB --render.offscreen.format M.png --coast.on --render.width 200 --render.height 200 --render.offscreen.metadata.off > /dev/null 2>&1)
sleep 1
(cd $W/m2 && $GLGRIB --render.offscreen.format M.png --coast.on --render.width 200 --render.height 200 --render.offscreen.metadata.off > /dev/null 2>&1)
check "metadata.off : Creator, Options" "Creator Options" "$(pngkeys $W/m1/M.png)"
check "metadata.off : two runs give the same bytes" 0 "$(cmp -s $W/m1/M.png $W/m2/M.png; echo $?)"

echo "## OP13 : OpenGL 4.5 core, limits, binding points"
check "default --render.opengl.version is 4.5" "4.5" \
      "$(sed -n 's/^ *float version = \([0-9.]*\);/\1/p' $G/include/glGrib/Options.h)"
LIM="--render.offscreen.format L.png --field[0].path $D/t850.grb --render.width 200 --render.height 200"
out=$(cd $W && GLLIMIT_PNAME=0x821C GLLIMIT_VALUE=3 LD_PRELOAD=$W/gllimit.so $GLGRIB $LIM --render.opengl.version 4.3 2>&1); st=$?
check "context 4.3 : message" "glgrib needs OpenGL 4.5 core profile, the context has version 4.3" "$out"
check "context 4.3 : exit status 1" 1 $st
out=$(cd $W && GLLIMIT_PNAME=0x90DD GLLIMIT_VALUE=8 LD_PRELOAD=$W/gllimit.so $GLGRIB $LIM 2>&1); st=$?
check "8 binding points : message" \
      "The OpenGL driver is too old or too limited : GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS is 8, glgrib needs 14" "$out"
check "8 binding points : exit status 1" 1 $st
out=$(cd $W && GLLIMIT_PNAME=0x90D6 GLLIMIT_VALUE=0 LD_PRELOAD=$W/gllimit.so $GLGRIB $LIM 2>&1); st=$?
check "no vertex storage block : message" \
      "The OpenGL driver is too old or too limited : GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS is 0, glgrib needs 3" "$out"
check "no vertex storage block : exit status 1" 1 $st
out=$(cd $W && GLLIMIT_PNAME=0x90DD GLLIMIT_VALUE=8 LD_PRELOAD=$W/gllimit.so $G/bin/glgrib --render.backend glfw --render.offscreen.on $LIM 2>&1); st=$?
if [ -n "${DISPLAY:-}" ]
then
  check "GLFW, 8 binding points : message, exit status 1" "GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS is 8 1" \
        "$(echo "$out" | grep -o 'GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS is 8') $st"
fi
check "highest binding point 13 (below 16)" 13 \
      "$(cat $G/src/glGrib/shaders/include/*/buffer_index.h $G/src/glGrib/shaders/include/vertical.h | sed -n 's/.*_idx = \([0-9]*\);.*/\1/p' | sort -n | tail -1)"

echo "## OP14 : stable draw order, GL_LEQUAL, field scale 1.001"
OB="--render.width 400 --render.height 400 --view.lon 0 --view.lat 30"
pix ()
{
  compare -metric AE $W/$1 $W/$2 null: 2>&1 | cut -d' ' -f1
}
(cd $W && $GLGRIB --render.offscreen.format Z1.png $OB --field[0].path $D/t850.grb > /dev/null 2>&1)
(cd $W && $GLGRIB --render.offscreen.format Z2.png $OB --field[0].path $D/t850.grb --landscape.on > /dev/null 2>&1)
n=$(pix Z1.png Z2.png)
check "field (default scale 1.001) over the landscape : as the field alone, but near the limb (fewer than 1000 pixels, $n)" 1 \
      "$([ $n -lt 1000 ] && echo 1)"
(cd $W && $GLGRIB --render.offscreen.format Z5.png $OB --field[0].path $D/t850.grb --field[0].palette.name cold_hot \
   --field[1].path $D/t850.grb --field[1].palette.name summer > /dev/null 2>&1)
(cd $W && $GLGRIB --render.offscreen.format Z6.png $OB --field[0].path $D/t850.grb --field[0].palette.name summer > /dev/null 2>&1)
check "two fields at the same scale : the second one wins" 0 "$(pix Z5.png Z6.png)"
check "default field scale 1.001" 1 "$(grep -c 'OptionScale scale = 1.001f;  // Above the landscape' $G/include/glGrib/Options.h)"
check "depth test GL_LEQUAL" 1 "$(grep -c 'glDepthFunc (GL_LEQUAL)' $G/src/glGrib/OpenGL.cc)"
check "Scene::render uses std::stable_sort" 1 "$(grep -c 'std::stable_sort (obj_list' $G/src/glGrib/Scene.cc)"

echo "## OP15 : Test object behind --scene.test.on"
TB="--render.width 400 --render.height 400 --view.lon 45 --view.lat 30 --grid.on"
(cd $W && $GLGRIB --render.offscreen.format T1.png $TB > /dev/null 2>&1)
(cd $W && $GLGRIB --render.offscreen.format T2.png $TB --scene.test.off > /dev/null 2>&1)
(cd $W && $GLGRIB --render.offscreen.format T3.png $TB --scene.test.on --render.debug.on > $W/t3.txt 2>&1)
check "--scene.test.off : no change" 0 "$(pix T1.png T2.png)"
n=$(convert $W/T3.png -fx '(r>0.9)&&(g<0.1)&&(b<0.1)' -format '%[fx:round(mean*w*h)]' info:)
check "--scene.test.on : red triangle drawn (more than 5000 red pixels, $n)" 1 "$([ $n -gt 5000 ] && echo 1)"
check "--scene.test.on : no GL error" 0 "$(grep -c 'ERROR\|OpenGL error' $W/t3.txt)"
check "no early return in Test.cc" 0 "$(grep -c '^  return;' $G/src/glGrib/Test.cc)"

echo "## O15 : relief light for scalar points"
# Height scale 28 : an exaggeration factor of heights in metres since landscape-fixes (#51, GP11), as in
# the test reliefshading (0.03 before)
RL="--render.width 400 --render.height 400 --field[0].path $D/t1798/Z.grb --field[0].user_pref.off --field[0].palette.name topo
    --field[0].geometry.height.on --field[0].geometry.height.scale 28 --view.lat 30 --view.lon 8 --view.fov 9
    --scene.light.on --scene.light.lon -60 --scene.light.lat 20"
(cd $W && $GLGRIB --render.offscreen.format R1.png $RL > /dev/null 2>&1)
(cd $W && $GLGRIB --render.offscreen.format R2.png $RL --field[0].scalar.points.on --field[0].scalar.points.size.value 0.5 \
   --render.debug.on > $W/r2.txt 2>&1)
(cd $W && $GLGRIB --render.offscreen.format R3.png $RL --field[0].scalar.points.on --field[0].scalar.points.size.value 0.5 \
   --field[0].geometry.height.scale 0 > /dev/null 2>&1)
check "points, height, light : no warning, no GL error" 0 "$(grep -c 'Warning : uniform\|ERROR\|OpenGL error' $W/r2.txt)"
n=$(compare -metric AE -fuzz 3% $W/R2.png $W/R3.png null: 2>&1 | cut -d' ' -f1)
check "points lit by the relief : differ from the sphere normal (height scale 0) (more than 20000 pixels, $n)" 1 \
      "$([ $n -gt 20000 ] && echo 1)"
# Detail of the shading (image minus its blur, in grey) : correlation with the lit triangles
for r in R1 R2 R3
do
  convert $W/$r.png -colorspace gray \( +clone -blur 0x4 \) -compose minus -composite -normalize $W/H$r.png
done
c2=$(compare -metric NCC $W/HR2.png $W/HR1.png null: 2>&1 | cut -d' ' -f1)
c3=$(compare -metric NCC $W/HR3.png $W/HR1.png null: 2>&1 | cut -d' ' -f1)
check "points lit by the relief : shading detail nearer to the lit triangles than with the sphere normal ($c2 > $c3)" 1 \
      "$(awk -v a=$c2 -v b=$c3 'BEGIN { print (a > b + 0.05) ? 1 : 0 }')"

echo "## OP10 : an element buffer in each vertex array"
check "no free drawElements, no element buffer map" 0 \
      "$(cat $G/src/glGrib/*.cc $G/include/glGrib/*.h | grep -c 'indexBuffers\|[^.]drawElements\(Instanced\)\? (\|GL_ELEMENT_ARRAY_BUFFER_BINDING')"
trace pts.trace $GLGRIB --render.offscreen.format P_%N.png --render.offscreen.frames 3 --field[0].path $D/t850.grb \
      --field[0].scalar.points.on --grid.on --grid.labels.on --colorbar.on
check "points, grid labels : no glGetIntegerv in frames 2 and 3" "0 0" \
      "$(grep '^FRAME' $W/pts.trace | sed -n '2,3p' | grep -o 'getIntegerv=[0-9]*' | cut -d= -f2 | tr '\n' ' ' | sed 's/ $//')"
check "points, grid labels : no buffer left at exit" "liveBuffers=0" "$(grep '^EXIT' $W/pts.trace | grep -o 'liveBuffers=[0-9]*')"
n=0
for o in "--field[0].scalar.points.on" "--field[0].path $D/t850.grb --field[0].scalar.points.on --field[0].geometry.height.on --scene.light.on" \
         "--grid.on --ticks.lines.on --ticks.lines.width 0.03 --ticks.frame.on --ticks.labels.on --view.projection LATLON" "--field[0].type VECTOR --field[0].path $D/wind+temp/t0224/S105WIND.U.PHYS.grb $D/wind+temp/t0224/S105WIND.V.PHYS.grb --field[0].vector.arrow.kind 1 --field[0].vector.arrow.fill.on"
do
  [ "$o" == "--field[0].scalar.points.on" ] && o="--field[0].path $D/t850.grb $o"
  out=$(cd $W && $GLGRIB --render.offscreen.format E.png $o --render.debug.on 2>&1 | grep -c 'ERROR\|OpenGL error\|terminate')
  n=$((n+out))
done
check "points, points with relief light, ticks, filled arrows : no GL error" 0 $n

rm -rf $W

echo
echo "$((count-fail)) ok, $fail failed"
exit $fail
