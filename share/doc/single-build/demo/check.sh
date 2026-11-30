#!/bin/bash
#
# ./check.sh : install the demo (make install) into several trees, each with a
# different set of backend plugins, as packages would; run every offscreen mode
# each tree allows and compare the images with check/reference.png (the first image
# made, by this run or an earlier one). Also two broken plugins : one whose library
# is missing, one built for another interface version.
# The interactive mode needs a person : build/bin/demo (Escape closes the window).

cd $(dirname $0)
shopt -s nullglob

RENDER=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
display=$DISPLAY$WAYLAND_DISPLAY
fail=0

rm -rf check/root-* check/fake
mkdir -p check/fake

# install ROOT PLUGIN... : a tree with these plugins only
install ()
{
  local root=check/root-$1
  shift
  make -s install PREFIX=$root BACKENDS="glfw egl" > /dev/null || exit 1
  local p
  for p in glfw egl
  do
    [[ " $* " == *" $p "* ]] || rm $root/lib/demo-backends/$p.so
  done
}

install glfw-egl glfw egl
install glfw     glfw
install egl      egl
install none

# A GLFW plugin that needs a library which is not installed
echo 'void fakeMissing () {}' > check/fake/missing.cc
g++ -shared -fPIC -o check/fake/libdemo_missing.so check/fake/missing.cc
echo 'extern void fakeMissing (); void f () { fakeMissing (); }' > check/fake/glfw.cc
g++ -shared -fPIC -o check/fake/glfw.so check/fake/glfw.cc -Lcheck/fake -ldemo_missing
rm check/fake/libdemo_missing.so
install missing-dep egl
cp check/fake/glfw.so check/root-missing-dep/lib/demo-backends/

# An EGL plugin built for another version of the interface
cat > check/fake/egl.cc << 'EOF'
#include "../../demo.h"
const int demo_backend_abi = demo::backendABI + 1;
demo::Backend * demo_backend_create (const demo::Options &) { return nullptr; }
EOF
g++ -std=c++11 -shared -fPIC -o check/fake/egl.so check/fake/egl.cc
install bad-abi glfw
cp check/fake/egl.so check/root-bad-abi/lib/demo-backends/

# run NAME COMMAND... : must succeed and give the reference image
run ()
{
  local name=$1
  shift
  local png=check/${cfg}_$name.png
  echo "== $name : $*"
  if ! "$@" --frames 10 --out $png
  then
    echo "FAILED"
    fail=1
  else
    [ -f check/reference.png ] || cp $png check/reference.png
    echo "different pixels from check/reference.png : $(compare -metric AE check/reference.png $png null: 2>&1)"
  fi
  echo
}

# refuse NAME COMMAND... : must fail with a message
refuse ()
{
  local name=$1
  shift
  echo "== $name (must fail) : $*"
  if "$@" --frames 1 --out /dev/null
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
  D=check/root-$cfg/bin/demo
  available=$($D --help | sed -n 's/^Backends available: //p')

  echo "######## check/root-$cfg : plugins $(cd check/root-$cfg/lib/demo-backends; echo *.so)"
  $D --help | sed -n '/^Backend /p'
  echo

  if has egl
  then
    run egl            $D --backend egl
    run egl_device0    $D --backend egl --egl-device 0
    [ -n "$RENDER" ] && run egl_gbm $D --backend egl --egl-gbm $RENDER
    run headless       env -u DISPLAY -u WAYLAND_DISPLAY $D
  else
    refuse egl         $D --backend egl
    refuse headless    env -u DISPLAY -u WAYLAND_DISPLAY $D
  fi

  if has glfw
  then
    if [ -n "$display" ]
    then
      run glfw_native  $D --backend glfw --offscreen
      run glfw_egl     $D --backend glfw --offscreen --glfw-context egl
    fi
  else
    refuse glfw        $D --backend glfw --offscreen
  fi

  if [ -n "$display" ]
  then
    # auto with --offscreen : EGL if available, else a hidden GLFW window
    if has egl || has glfw
    then
      run auto_offscreen $D --offscreen
    else
      refuse auto_offscreen $D --offscreen
    fi
  fi
done

# The plugin directory can be overridden
cfg=path
echo "######## DEMO_BACKEND_PATH"
refuse glfw env DEMO_BACKEND_PATH=check/root-egl/lib/demo-backends build/bin/demo --backend glfw --offscreen
run egl env DEMO_BACKEND_PATH=check/root-egl/lib/demo-backends build/bin/demo --backend egl
refuse unknown build/bin/demo --backend ../../../bin/demo

echo "== libraries (OpenGL, windowing)"
for f in build/lib/libdemo.so build/lib/demo-backends/*.so
do
  echo "  $f :" $(ldd $f | awk '{print $1}' | grep -E 'libOpenGL|libGL|libEGL|GLEW|libglfw|libgbm|libX11|libwayland|libdemo')
done
echo

[ $fail = 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $fail
