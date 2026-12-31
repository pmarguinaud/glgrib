#!/bin/bash
# Smoke test of the GLFW backend on an X display (Xvfb): the interactive
# window driven by a shell script (snapshot, sleep, snapshot, close), with
# and without arrow keys sent by xdotool, the review mode (Page Up), and the
# GLFW offscreen backend.
# Usage: scripts/tests/window.sh DISPLAY [WORK]  (in a built source tree)
# If no X server answers on DISPLAY, Xvfb is started there and stopped at
# the end. Prints one line per check (ok / FAIL / skip) and exits with the
# number of failures. The images go to WORK (default: under $TMPDIR).

G=$(cd $(dirname $0)/../.. && pwd)
[ $# -ge 1 ] || { echo "Usage: $0 DISPLAY [WORK]"; exit 1; }
export DISPLAY=$1
W=${2:-$(mktemp -d ${TMPDIR:-/tmp}/glgrib-window.XXXXXX)}
mkdir -p $W
export LD_LIBRARY_PATH=$G/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=${MESA_SHADER_CACHE_DISABLE:-true}

xvfb=
if ! xdpyinfo > /dev/null 2>&1
  then
    Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp > $W/xvfb.log 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2> /dev/null' EXIT
    for i in $(seq 50)
      do
        xdpyinfo > /dev/null 2>&1 && break
        sleep 0.2
      done
  fi

opts="--field[0].path $G/share/glgrib/testdata/t49/Z.grb --field[0].scale 1.01 --landscape.on"

fail=0

check ()
{
  local what=$1 ok=$2 dir=$3
  if [ "$ok" == yes ]
    then
      echo "ok   $what"
    else
      echo "FAIL $what (see $dir)"
      fail=$((fail + 1))
    fi
}

# An image of 800x800 pixels with more than 1000 colours
image ()
{
  local s=$(identify -format '%wx%h %k' "$1" 2> /dev/null)
  [ "${s% *}" == 800x800 ] && [ "${s#* }" -gt 1000 ]
}

ae ()
{
  compare -metric AE "$1" "$2" null: 2>&1
}

# The window, driven by a script; with KEYS, xdotool sends them to the
# window after the first snapshot, during the sleep of the script; OPTIONS
# replace those of the field
window ()
{
  local dir=$1 keys=$2 options=${3:-$opts}
  mkdir -p $dir
  rm -f $dir/snapshot_*.png
  printf 'snapshot\nsleep 4\nsnapshot\nclose\n' > $dir/window.in
  (cd $dir && timeout 120 $G/bin/glgrib-glfw $options --shell.on --shell.script window.in > log 2>&1; echo $? > status) &
  local pid=$!
  if [ "$keys" != "" ]
    then
      for i in $(seq 300)
        do
          [ -f $dir/snapshot_0000.png ] && break
          sleep 0.2
        done
      # Visible windows only : the root context of the OpenGL fixes (#45) is a hidden window
      local win=$(xdotool search --onlyvisible --name . 2> /dev/null | head -1)
      [ "$win" != "" ] && xdotool windowfocus --sync $win key $keys
    fi
  wait $pid
}

# good DIR [no] : with no, do not count the colours (a field alone has 256 at most)
good ()
{
  local dir=$1 colours=${2:-yes}
  [ "$(cat $dir/status)" == 0 ] && [ -f $dir/snapshot_0000.png ] && [ -f $dir/snapshot_0001.png ] \
    && ! grep -q "Cannot load field" $dir/log \
    && { [ $colours == no ] || image $dir/snapshot_0000.png; }
}

window $W/still
ok=no; good $W/still && [ "$(ae $W/still/snapshot_0000.png $W/still/snapshot_0001.png)" == 0 ] && ok=yes
check "GLFW window: shell script, two identical snapshots" $ok $W/still

if type xdotool > /dev/null 2>&1
  then
    window $W/keys "Right Right Right"
    ok=no; good $W/keys && [ "$(ae $W/keys/snapshot_0000.png $W/keys/snapshot_0001.png)" -gt 1000 ] && ok=yes
    check "GLFW window: the arrow keys move the view" $ok $W/keys

    window $W/review "Prior" "--review.on --review.path $G/share/glgrib/testdata/uv200.grib --field[0].scale 1.01 --landscape.on"
    ok=no; good $W/review no && [ "$(ae $W/review/snapshot_0000.png $W/review/snapshot_0001.png)" -gt 1000 ] && ok=yes
    check "GLFW window: Page Up shows the next field of a review" $ok $W/review
  else
    echo "skip GLFW window: the arrow keys, Page Up (no xdotool)"
  fi

mkdir -p $W/offscreen
rm -f $W/offscreen/W_*.png
(cd $W/offscreen && timeout 120 $G/bin/glgrib $opts --render.backend glfw --render.offscreen.on --render.offscreen.format W_%N.png > log 2>&1)
status=$?
ok=no; [ $status == 0 ] && image $W/offscreen/W_0000.png && ok=yes
check "GLFW offscreen backend: one frame" $ok $W/offscreen

exit $fail
