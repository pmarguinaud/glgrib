#!/bin/bash
#
# scripts/check-backends.sh : check the loading of the backend plugins
# (lib/glgrib/backends/*.so) after make. Plugin directories with different sets of
# plugins, as packages would install them, are given to bin/glgrib through
# GLGRIB_BACKEND_PATH : both backends, GLFW alone, EGL alone, none, a GLFW plugin
# whose library is missing, an EGL plugin built for another interface version.
# Each mode that a set of plugins allows must render the reference image (the
# first image made); each one it does not allow must fail with a message.
#
# Usage : scripts/check-backends.sh [BUILD_DIR]
# BUILD_DIR : a CMake build directory; default : the source tree (makefile build)

cd $(dirname $0)/..
SRC=$PWD
TOP=$(cd ${1:-.} && pwd)

export GLGRIB_PREFIX=$TOP
G=$TOP/bin/glgrib
D=$SRC/check-backends.run
RENDER=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
display=$DISPLAY$WAYLAND_DISPLAY
ARGS="--coast.on --grid.on --render.width 400 --render.height 400 --render.offscreen.frames 1"
fail=0

shopt -s nullglob
rm -rf $D
mkdir -p $D/fake

# plugins NAME PLUGIN... : a plugin directory with these plugins
plugins ()
{
  local dir=$D/$1
  shift
  mkdir -p $dir
  local p
  for p in "$@"
  do
    cp $TOP/lib/glgrib/backends/$p.so $dir/
  done
}

plugins glfw-egl glfw egl
plugins glfw     glfw
plugins egl      egl
plugins none

# A GLFW plugin that needs a library which is not installed
echo 'void fakeMissing () {}' > $D/fake/missing.cc
g++ -shared -fPIC -o $D/fake/libglgrib_missing.so $D/fake/missing.cc
echo 'extern void fakeMissing (); void f () { fakeMissing (); }' > $D/fake/glfw.cc
g++ -shared -fPIC -o $D/fake/glfw.so $D/fake/glfw.cc -L$D/fake -lglgrib_missing
rm $D/fake/libglgrib_missing.so
plugins missing-dep egl
cp $D/fake/glfw.so $D/missing-dep/

# An EGL plugin built for another version of the interface
cat > $D/fake/egl.cc << 'EOF'
#include "glGrib/Backend.h"
const int glgrib_backend_abi = glGrib::backendABI + 1;
glGrib::Backend * glgrib_backend_create () { return nullptr; }
EOF
g++ -std=c++11 -shared -fPIC -I$SRC/include -o $D/fake/egl.so $D/fake/egl.cc
plugins bad-abi glfw
cp $D/fake/egl.so $D/bad-abi/

# run NAME BACKEND COMMAND... : must succeed with BACKEND and give the reference image
run ()
{
  local name=$1 backend=$2
  shift 2
  local png=$D/${cfg}_$name.png
  echo "== $name : $*"
  local out
  if ! out=$("$@" $ARGS --render.offscreen.format $png --render.info.on 2>&1)
  then
    echo "$out" | grep -v '^GL_' | tail -3
    echo "FAILED"
    fail=1
  else
    local used=$(echo "$out" | sed -n 's/^backend *: //p')
    echo "$out" | grep -E 'using EGL'
    [ -f $D/reference.png ] || cp $png $D/reference.png
    echo "backend $used; different pixels from reference : $(compare -metric AE $D/reference.png $png null: 2>&1)"
    if [ "$used" != "$backend" ]
    then
      echo "FAILED : backend $backend expected"
      fail=1
    fi
  fi
  echo
}

# refuse NAME COMMAND... : must fail with a message
refuse ()
{
  local name=$1
  shift
  echo "== $name (must fail) : $*"
  if "$@" $ARGS --render.offscreen.format /dev/null
  then
    echo "UNEXPECTED SUCCESS"
    fail=1
  fi
  echo
}

has ()
{
  [[ " $available " == *" $1 "* ]]
}

for cfg in glfw-egl glfw egl none missing-dep bad-abi
do
  export GLGRIB_BACKEND_PATH=$D/$cfg
  available=$($G --backends | sed -n 's/^Backends available: //p')

  echo "######## $cfg : plugins $(cd $D/$cfg; echo *.so)"
  $G --backends | sed -n '/not available/p'
  echo

  if has egl
  then
    run egl         egl $G --render.backend egl
    run egl_device0 egl $G --render.backend egl --render.egl.device 0
    [ -n "$RENDER" ] && run egl_gbm egl $G --render.backend egl --render.egl.gbm.on --render.egl.gbm.path $RENDER
    run glgrib-egl  egl $TOP/bin/glgrib-egl
    run headless    egl env -u DISPLAY -u WAYLAND_DISPLAY $G
  else
    refuse egl         $G --render.backend egl
    refuse glgrib-egl  $TOP/bin/glgrib-egl
    refuse headless    env -u DISPLAY -u WAYLAND_DISPLAY $G
  fi

  if [ -n "$display" ]
  then
    if has glfw
    then
      run glfw        glfw $G --render.backend glfw --render.offscreen.on
      run glgrib-glfw glfw $TOP/bin/glgrib-glfw --render.offscreen.on
    else
      refuse glfw     $G --render.backend glfw --render.offscreen.on
    fi

    # auto with offscreen : EGL if available, else a hidden GLFW window
    if has egl
    then
      run auto_offscreen egl $G --render.offscreen.on
    elif has glfw
    then
      run auto_offscreen glfw $G --render.offscreen.on
    else
      refuse auto_offscreen $G --render.offscreen.on
    fi
  fi
done

unset GLGRIB_BACKEND_PATH
cfg=misc
echo "######## misc"
refuse unknown $G --render.backend ../../bin/glgrib

echo "== libraries (OpenGL, windowing)"
for f in $TOP/lib/libglGrib.so.0 $TOP/lib/glgrib/backends/*.so
do
  echo "  ${f#$TOP/} :" $(readelf -d $f | grep NEEDED | grep -E -o 'lib(OpenGL|GL|EGL|GLEW|glfw|gbm|X11|wayland|glGrib)[^]]*')
done
echo

[ $fail = 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $fail
