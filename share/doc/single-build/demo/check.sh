#!/bin/bash
#
# Run the demo in every offscreen mode, with the same binary, and compare the images.
# The interactive mode needs a person : ./demo (Escape closes the window).

set -e

cd $(dirname $0)

RENDER=$(ls /dev/dri/renderD* 2>/dev/null | head -1)

run ()
{
  local name=$1
  shift
  echo "== $name : $*"
  "$@" --frames 10 --out check_$name.png
  echo
}

run egl            ./demo --backend egl
run egl_device0    ./demo --backend egl --egl-device 0
[ -n "$RENDER" ] && run egl_gbm ./demo --backend egl --egl-gbm $RENDER
run headless       env -u DISPLAY -u WAYLAND_DISPLAY ./demo
if [ -n "$DISPLAY$WAYLAND_DISPLAY" ]
then
  run glfw_native  ./demo --backend glfw --offscreen
  run glfw_egl     ./demo --backend glfw --offscreen --glfw-context egl
fi

echo "== images compared with check_egl.png (number of different pixels)"
for f in check_*.png
do
  printf "%-24s %s\n" $f $(compare -metric AE check_egl.png $f null: 2>&1)
done

echo
echo "== OpenGL libraries of libdemo.so"
ldd libdemo.so | grep -E 'libOpenGL|libGL|libEGL|GLEW|libglfw|libgbm' || true
