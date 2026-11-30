#!/bin/bash
#
# ./check.sh BUILD_DIR : run the demo of BUILD_DIR (eg build/egl-glfw) in every
# offscreen mode its backends allow, and compare the images with check/reference.png
# (the first image made, by this run or an earlier one).
# The interactive mode needs a person : BUILD_DIR/demo (Escape closes the window).

cd $(dirname $0)

B=${1:-build/egl-glfw}
D=$B/demo
cfg=$(basename $B)
compiled=$($D --help | sed -n 's/^Backends compiled in: //p')
RENDER=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
display=$DISPLAY$WAYLAND_DISPLAY

mkdir -p check
fail=0

echo "######## $B : backends compiled in : $compiled"
echo

has ()
{
  [[ " $compiled " == *" $1 "* ]]
}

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
    # auto with --offscreen : EGL if compiled in, else hidden GLFW window
    run auto_offscreen $D --offscreen
  fi
else
  refuse glfw        $D --backend glfw --offscreen
  [ -n "$display" ] && run auto_offscreen $D --offscreen
fi

echo "== libraries of $B/libdemo.so (OpenGL, windowing)"
ldd $B/libdemo.so | grep -E 'libOpenGL|libGL|libEGL|GLEW|libglfw|libgbm|libX11|libwayland' | awk '{print "  " $1}'
echo

exit $fail
