#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/windows/tools/check.sh
# GLFW cases run in two Xvfb screens started here (displays $XD1 and $XD2, default :357 and :358,
# 1600x1000 and 2560x1080), driven by xdotool; batch cases use EGL.
# Exit status : number of failures

set -u

TOP=$(pwd)
G=$TOP/bin/glgrib
T=$TOP/share/doc/windows/tools
D=$TOP/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-windows-check.$$
XD1=${XD1:-:357}
XD2=${XD2:-:358}

[ -x $G ] || { echo "Run from the top of a built source tree" ; exit 1 ; }

export GLGRIB_PREFIX=$TOP MESA_SHADER_CACHE_DISABLE=true
mkdir -p $W
cd $W

XPIDS=""
for spec in "$XD1 1600x1000x24" "$XD2 2560x1080x24"
do
  set -- $spec
  Xvfb $1 -screen 0 $2 -nolisten tcp > /dev/null 2>&1 &
  XPIDS="$XPIDS $!"
done
sleep 2
export DISPLAY=$XD1
trap 'kill $XPIDS 2> /dev/null' EXIT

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
    echo "FAILED $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

# glfw LOG ARGS... : glgrib in a window, in background; exit status in LOG.status
glfw ()
{
  local log=$1; shift
  rm -f $log $log.status
  ( timeout ${TMO:-60} $G --render.backend glfw "$@" > $log 2>&1 ; echo $? > $log.status ) &
}

# egl ARGS... : glgrib offscreen
egl ()
{
  env -u DISPLAY -u WAYLAND_DISPLAY $G --render.backend egl "$@"
}

# win NAME : the X id of the window named NAME (waits for it, 30 s at most)
win ()
{
  local w=""
  for i in $(seq 1 60)
  do
    w=$(xdotool search --name "^$1\$" 2> /dev/null | head -1)
    [ "$w" != "" ] && break
    sleep 0.5
  done
  echo $w
}

# keys WIN KEY... : focus WIN and type the keys, one per second
keys ()
{
  local w=$1; shift
  xdotool windowfocus $w
  for k in "$@"
  do
    xdotool key $k
    sleep 1
  done
}

# quit WIN : a long Escape
quit ()
{
  [ "$1" == "" ] && return
  xdotool windowfocus $1
  xdotool keydown Escape ; sleep 0.5 ; xdotool keyup Escape
}

# status LOG : exit status of a glfw run, after at most 20 s
status ()
{
  for i in $(seq 1 40)
  do
    [ -f $1.status ] && break
    sleep 0.5
  done
  cat $1.status 2> /dev/null || echo "still running"
}

opts ()
{
  perl $T/pngopts.pl "$@"
}

white ()
{
  convert $1 -fx 'r>0.95&&g>0.95&&b>0.95' -format '%[fx:mean*w*h]' info:
}

FRANCE="--view.lon 2 --view.lat 46.7 --view.fov 5"
WIND="--field[0].type VECTOR --field[0].path $D/aro2.5/S090WIND.U.PHYS.grb $D/aro2.5/S090WIND.V.PHYS.grb"
D2=$D/t1198c2.2
cat $D2/Z.grb $D2/N.grb > zn.grb ; \cp -f $D2/N.grb n.grb
cat $D2/N.grb $D2/I.grb $D2/Z.grb > niz.grb ; cat $D2/N.grb $D2/Z.grb > nz.grb

echo "## W1 : OpenGL calls without a current context"
glfw w1a.log --field[0].path $D2/Z.grb --colorbar.on
w=$(win "Window #0")
xdotool mousemove --window $w 400 400 ; sleep 1
keys $w t
xdotool mousemove --window $w 500 300 ; sleep 1
xdotool mousemove --window $w 450 350 ; sleep 1
quit $w
check "T then a mouse move with the colour bar : exit status" 0 "$(status w1a.log)"
glfw w1b.log $WIND $FRANCE
w=$(win "Window #0") ; sleep 3
import -window $w w1b-0.png
keys $w alt+s ; sleep 2
import -window $w w1b-1.png
quit $w ; status w1b.log > /dev/null
glfw w1c.log $WIND $FRANCE
w=$(win "Window #0") ; sleep 3
keys $w ctrl+l ; sleep 2
import -window $w w1b-2.png
quit $w ; status w1c.log > /dev/null
n0=$(white w1b-0.png)
check "arrows drawn at start (white pixels > 1000)" yes "$([ $n0 -gt 1000 ] && echo yes)"
check "arrows kept after Alt-S" yes "$([ $(white w1b-1.png) -gt $((n0/2)) ] && echo yes)"
check "arrows kept after Ctrl-L" yes "$([ $(white w1b-2.png) -gt $((n0/2)) ] && echo yes)"

echo "## W2 : diff navigation"
TMO=30 glfw w2a.log --diff.on --diff.path zn.grb n.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; w1=$(win "Window #1")
check "first field missing from file 2 : windows open" yes "$([ "$w" != "" ] && [ "$w1" != "" ] && echo yes)"
quit $w ; quit $w1 ; status w2a.log > /dev/null
mkdir -p w2c ; cd w2c ; rm -f *.png
glfw w2c.log --diff.on --diff.path ../niz.grb ../nz.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 3
keys $w d Prior d ; sleep 1
quit $w ; w1=$(win "Window #1") ; quit $w1 ; status w2c.log > /dev/null
check "N I Z / N Z, start : cloud cover" "parameterNumber=\\\"1\\\"" \
      "$(opts snapshot_0000.png 'field.0..path' | grep -o 'parameterNumber=[^,]*' | head -1)"
check "N I Z / N Z, Page Up : orography (parameterCategory 3)" "parameterCategory=\\\"3\\\"" \
      "$(opts snapshot_0001.png 'field.0..path' | grep -o 'parameterCategory=[^,]*' | head -1)"
cd $W
mkdir -p w2b ; (cd w2b ; egl --diff.on --diff.path ../niz.grb ../nz.grb > /dev/null 2>&1)
check "batch diff N I Z / N Z : 2 images" 2 "$(ls w2b/*.png | wc -l)"

echo "## W7 : errors"
egl --diff.on --diff.path $D/z500.grb > e1.log 2>&1
check "EGL diff, one path : status 1" 1 $?
check "EGL diff, one path : message" 1 "$(grep -c 'requires two arguments' e1.log)"
egl --review.on --review.path nonexistent.fa > e2.log 2>&1
check "EGL review, missing file : status 1" 1 $?
mkdir -p w7 ; (cd w7 ; egl --review.on > ../e3.log 2>&1)
check "EGL --review.on without path : status 1" 1 $?
check "EGL --review.on without path : no image" 0 "$(ls w7 | wc -l)"
TMO=20 glfw e4.log --review.on
check "GLFW --review.on without path : status 1" 1 "$(status e4.log)"
TMO=20 glfw e5.log --render.opengl.version 4.9
check "GLFW OpenGL 4.9 : status 1" 1 "$(status e5.log)"
check "GLFW OpenGL 4.9 : message" 1 "$(grep -c 'Failed to open GLFW window' e5.log)"
egl --field[0].path nonexistent.grb --field[0].fatal.on > e6.log 2>&1
check "--field[0].fatal.on, missing file : status 1 (not 134)" 1 $?
mkdir -p w7b ; (cd w7b ; egl --diff.on --diff.path $D/z500.grb $D2/N.grb > ../e7.log 2>&1)
check "EGL diff without common field : status 0, no image" "0 0" "$? $(ls w7b | wc -l)"
TMO=20 glfw e8.log --diff.on --diff.path $D/z500.grb $D2/N.grb
check "GLFW diff without common field : status 1" 1 "$(status e8.log)"

echo "## W3, W12 : key bindings and help"
$G --help-keys > keys.txt 2>&1
check "glgrib --help-keys : status 0" 0 $?
check "each key listed once" "" "$(awk -F'  +' '{print $1}' keys.txt | sort | uniq -d | tr '\n' ' ')"
check "Ctrl-Up : camera only" 1 "$(grep -c '^Ctrl-Up ' keys.txt)"
check "6 : camera distance" 1 "$(grep -c '^6 .*Move camera away' keys.txt)"
check "Escape, mouse and scroll listed" 4 "$(grep -c -e '^Escape' -e '^Left click' -e '^Scroll' -e '^Ctrl-Scroll' keys.txt)"
check "spaces kept (no dots)" 0 "$(grep -c '\.\.\.' keys.txt)"
glfw w12.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w alt+h
quit $w ; status w12.log > /dev/null
check "Alt-H prints the same help" "$(wc -l < keys.txt)" "$(grep -c . w12.log)"
mkdir -p w12 ; cd w12 ; rm -f *.png
glfw w12b.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
xdotool windowfocus $w ; xdotool keydown d ; sleep 2 ; xdotool keyup d ; sleep 1
quit $w ; status w12b.log > /dev/null
check "D held 2 s (auto-repeat) : one snapshot" 1 "$(ls snapshot_*.png 2> /dev/null | wc -l)"
cd $W

echo "## W4 : Page Up keeps the current options"
mkdir -p w4 ; cd w4 ; rm -f *.png
glfw w4.log --field[0].path $D/interp/01.grb $D/interp/36.grb $FRANCE
w=$(win "Window #0") ; sleep 2
keys $w g g g d Prior ; sleep 2
keys $w d
quit $w ; status w4.log > /dev/null
check "G G G, D : scale 1.03" '--field[0].scale "1.03"' "$(opts snapshot_0000.png 'scale')"
check "Page Up, D : scale kept, slot 1" '--field[0].scale "1.03" --field[0].slot "1"' "$(opts snapshot_0001.png 'scale|slot')"
cd $W

echo "## W5 : shell thread"
mkdir -p w5 ; cd w5 ; rm -f *.png
printf 'set --render.width 400 --render.height 200\nsleep 2\nsnapshot\nset --view.lat 30\nsleep 1\nsnapshot\n' > script.txt
TMO=60 glfw w5.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --shell.on --shell.script script.txt
w=$(win "Window #0") ; sleep 1
for i in $(seq 1 20) ; do xdotool mousemove --window $w $((100+i*5)) 150 ; xdotool key Up ; done
status w5.log > /dev/null
check "set --render.width/height from the shell : window resized" "400x200" "$(identify -format '%wx%h' snapshot_0000.png 2> /dev/null)"
check "shell and keys at the same time : status 0" 0 "$(cat w5.log.status)"
check "set --view.lat after keys" '--view.lat "30"' "$(opts snapshot_0001.png 'view.lat')"
cd $W

echo "## W6 : diff mode windows (screen 2560x1080)"
mkdir -p w6 ; cd w6 ; rm -f *.png
DISPLAY=$XD2 glfw w6.log --diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002
w0=$(DISPLAY=$XD2 win "Window #0") ; w1=$(DISPLAY=$XD2 win "Window #1") ; sleep 3
check "window #0 within the screen" "Geometry: 1280x1080" "$(DISPLAY=$XD2 xdotool getwindowgeometry $w0 | grep -o 'Geometry: .*')"
check "window #1 within the screen" "Position: 1280,0 (screen: 0) Geometry: 1280x1080" \
      "$(DISPLAY=$XD2 xdotool getwindowgeometry $w1 | grep -o -e 'Position: .*' -e 'Geometry: .*' | tr '\n' ' ' | sed 's/ $//')"
DISPLAY=$XD2 keys $w1 ctrl+l Up Up Up ; sleep 1
DISPLAY=$XD2 keys $w0 d ; sleep 1
check "Ctrl-L in window #1 : the last master wins, #0 follows #1" '--view.lat "15"' "$(opts snapshot_0000.png 'view.lat')"
DISPLAY=$XD2 quit $w0 ; DISPLAY=$XD2 quit $w1 ; status w6.log > /dev/null
DISPLAY=$XD2 glfw w6b.log --diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002 --render.width 300 --render.height 300
w0=$(DISPLAY=$XD2 win "Window #0") ; w1=$(DISPLAY=$XD2 win "Window #1") ; sleep 2
check "--render.width/height kept" "Geometry: 300x300 Geometry: 300x300" \
      "$(DISPLAY=$XD2 xdotool getwindowgeometry $w0 getwindowgeometry $w1 | grep -o 'Geometry: .*' | tr '\n' ' ' | sed 's/ $//')"
DISPLAY=$XD2 quit $w0 ; DISPLAY=$XD2 quit $w1 ; status w6b.log > /dev/null
cd $W

echo "## W9 : scroll"
glfw w9b.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
xdotool windowfocus $w ; xdotool mousemove --window $w 150 150 click 4 ; sleep 1 ; xdotool key Escape
check "short Escape after a scroll closes the window" 0 "$(status w9b.log)"
[ "$(cat w9b.log.status 2> /dev/null)" == "" ] && quit $w
mkdir -p w9c ; cd w9c ; rm -f *.png
glfw w9c.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w d ; xdotool mousemove --window $w 150 150 click 6 ; sleep 1 ; keys $w d
xdotool keydown Control_R ; sleep 0.5 ; xdotool click 4 ; sleep 0.5 ; xdotool keyup Control_R ; sleep 1 ; keys $w d
quit $w ; status w9c.log > /dev/null
check "horizontal scroll : field of view unchanged" "" "$(opts snapshot_0001.png fov)"
check "right Ctrl + scroll : Schmidt zoom" "on" "$(opts snapshot_0002.png 'zoom' | grep -o 'zoom.on' | sed 's/zoom.//')"
cd $W

echo "## W10 : bounded view"
mkdir -p w10 ; cd w10 ; rm -f *.png
glfw w10.log --field[0].path $D/z500.grb --view.fov 2 --view.distance 0.3 --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w q q q q equal equal equal equal d
xdotool windowfocus $w ; xdotool keydown q ; sleep 8 ; xdotool keyup q ; keys $w d
quit $w ; status w10.log > /dev/null
check "4 Q from 2 degrees : 2/1.05^4" '--view.fov "1.6454053"' "$(opts snapshot_0000.png fov)"
fov=$(opts snapshot_0001.png fov | grep -o '[0-9.e-]*' | tail -1)
check "Q held : field of view in [0.01, 0.1]" yes "$(awk -v f=$fov 'BEGIN { if ((f >= 0.01) && (f < 0.1)) print "yes" }')"
check "= from distance 0.3 : 0.1 at least" '--view.distance "0.1"' "$(opts snapshot_0000.png distance)"
cd $W

echo "## W13 : window life cycle"
glfw w13.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on --render.position.x 100 --render.position.y 100
w=$(win "Window #0") ; sleep 2
keys $w ctrl+c
w1=$(win "Window #1") ; sleep 3
p0=$(xdotool getwindowgeometry $w | grep -o 'Position: [0-9,]*')
p1=$(xdotool getwindowgeometry $w1 | grep -o 'Position: [0-9,]*')
quit $w1 ; sleep 2 ; quit $w ; status w13.log > /dev/null
check "clone : not on top of its original" yes "$([ "$p0" != "$p1" ] && echo yes)"
check "clone : frames/sec > 0" 1 "$(grep 'Window #1 rendered' w13.log | grep -vc 'rendered 0.000000')"
mkdir -p w13b ; cd w13b ; rm -f *.png
TMO=60 glfw w13b.log --field[0].path $D/z500.grb --render.offscreen.on --render.statistics.on
status w13b.log > /dev/null
check "hidden window : Window #0" 1 "$(grep -c 'Window #0 rendered' w13b.log)"
cd $W

echo
echo "$((count-fail)) ok, $fail failed"
rm -rf $W
exit $fail
