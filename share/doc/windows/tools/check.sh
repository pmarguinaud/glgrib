#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/windows/tools/check.sh
# GLFW cases run in two Xvfb screens started here (displays $XD1 and $XD2, default :357 and :358,
# 1600x1000 and 2560x1080), driven by xdotool; batch cases use EGL.
# NEW_ONLY=1 : only the checks of the decisions X3, WP13, WP14, WP15, WP17
# LEFT_ONLY=1 : only the checks of the items left (W13 shared objects, W14 snapshots)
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

# waitfile FILE : wait for FILE, 20 s at most
waitfile ()
{
  for i in $(seq 1 40)
  do
    [ -f $1 ] && break
    sleep 0.5
  done
}

# frames LOG : frames drawn by window #N (default 0), from --render.statistics.on
frames ()
{
  grep -o "Window #${2:-0} rendered .* (\([0-9]*\) frames)" $1 | grep -o '([0-9]*' | tr -d '('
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

if [ "${LEFT_ONLY:-}" == "" ]
then

if [ "${NEW_ONLY:-}" == "" ]
then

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
# Each key after the previous snapshot is written (the field is loaded during the pass that
# follows Page Up), not after a fixed delay
keys $w d ; waitfile snapshot_0000.png ; sleep 1
keys $w Prior ; sleep 2
keys $w d ; waitfile snapshot_0001.png ; sleep 1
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
# The default field scale is 1.001 since opengl-fixes (#45) : 1.031 after G G G
check "G G G, D : scale 1.031" '--field[0].scale "1.031"' "$(opts snapshot_0000.png 'scale')"
check "Page Up, D : scale kept, slot 1" '--field[0].scale "1.031" --field[0].slot "1"' "$(opts snapshot_0001.png 'scale|slot')"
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

fi

echo "## X3 : light on Alt-arrows, no render.fixlandscape"
$G --help-keys > keys2.txt 2>&1
check "--help-keys : Alt-arrows move the light" 4 "$(grep -c -E '^Alt-(Up|Down|Left|Right) .*Move light' keys2.txt)"
check "--help-keys : Ctrl-arrows rotate the camera" 4 "$(grep -c -E '^Ctrl-(Up|Down|Left|Right) .*Rotate camera' keys2.txt)"
check "--help-keys : no landscape key" 0 "$(grep -c -E '(Move|Stretch|Shrink) landscape' keys2.txt)"
egl --render.offscreen.on --render.fixlandscape.on > x3.log 2>&1
check "--render.fixlandscape.on : unknown option" 1 "$(grep -c 'Unknown option --render.fixlandscape.on' x3.log)"
mkdir -p x3 ; cd x3 ; rm -f *.png
glfw x3.log --field[0].path $D/z500.grb --scene.light.on --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w alt+Up alt+Up alt+Left d ; waitfile snapshot_0000.png
keys $w ctrl+Up d ; waitfile snapshot_0001.png
quit $w ; status x3.log > /dev/null
check "Alt-Up Alt-Up Alt-Left : light at 10N 5W, view unchanged" \
      '--scene.light.on --scene.light.lon "-5" --scene.light.lat "10"' "$(opts snapshot_0000.png 'light|view')"
# Order of the options in the merged tree : view before scene
check "Ctrl-Up : camera pitch 1, light unchanged" \
      '--view.pitch "1" --scene.light.on --scene.light.lon "-5" --scene.light.lat "10"' "$(opts snapshot_0001.png 'light|view')"
cd $W

echo "## WP15 : scroll up zooms in"
mkdir -p wp15 ; cd wp15 ; rm -f *.png
glfw wp15.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
xdotool windowfocus $w ; xdotool mousemove --window $w 150 150 click 4 ; sleep 1 ; keys $w d ; waitfile snapshot_0000.png
xdotool click 5 ; sleep 0.5 ; xdotool click 5 ; sleep 1 ; keys $w d ; waitfile snapshot_0001.png
quit $w ; status wp15.log > /dev/null
check "scroll up : field of view 20/1.05" '--view.fov "19.04762"' "$(opts snapshot_0000.png fov)"
check "scroll down twice : 20*1.05" '--view.fov "21"' "$(opts snapshot_0001.png fov)"
check "help : scroll up zooms in" 2 "$(grep -c -E '^(Ctrl-)?Scroll .*scroll up : zoom in' $W/keys2.txt)"
cd $W

echo "## WP13 : diff mode, the window with the last input steers"
mkdir -p wp13 ; cd wp13 ; rm -f *.png
DISPLAY=$XD2 glfw wp13.log --diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002 --render.width 300 --render.height 300 --render.statistics.on
w0=$(DISPLAY=$XD2 win "Window #0") ; w1=$(DISPLAY=$XD2 win "Window #1") ; sleep 3
# Idle diff windows : no copy of the view, no frame at each pass
sleep 4
DISPLAY=$XD2 keys $w1 Up Up Up ; sleep 1
DISPLAY=$XD2 keys $w0 d ; waitfile snapshot_0000.png
DISPLAY=$XD2 keys $w0 Up ; sleep 1
DISPLAY=$XD2 keys $w1 d ; waitfile snapshot_0001.png
DISPLAY=$XD2 keys $w1 Right ; sleep 1
DISPLAY=$XD2 keys $w0 d ; waitfile snapshot_0002.png
DISPLAY=$XD2 quit $w0 ; DISPLAY=$XD2 quit $w1 ; status wp13.log > /dev/null
check "3 Up in window #1 (no Ctrl-L) : window #0 follows" '--view.lat "15"' "$(opts snapshot_0000.png 'view.lat')"
check "then Up in window #0 : window #1 follows" '--view.lat "20"' "$(opts snapshot_0001.png 'view.lat')"
check "then Right in window #1 : window #0 follows" '--view.lon "5" --view.lat "20"' "$(opts snapshot_0002.png 'view.lon|view.lat')"
n0=$(frames wp13.log 0) ; n1=$(frames wp13.log 1)
check "diff windows idle 4 s, 7 keys : few frames (#0 $n0, #1 $n1 < 60)" yes "$([ "$n0" != "" ] && [ $n0 -lt 60 ] && [ $n1 -lt 60 ] && echo yes)"
cd $W

echo "## WP14 : offscreen review and diff, GLFW as EGL"
for m in review diff
do
  case $m in
    review) args="--review.on --review.path $D/arpege.123.fa" ;;
    diff)   args="--diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002" ;;
  esac
  mkdir -p wp14-$m-egl wp14-$m-glfw
  (cd wp14-$m-egl ; rm -f *.png ; egl --render.offscreen.on --render.width 200 --render.height 200 $args > log 2>&1)
  (cd wp14-$m-glfw ; rm -f *.png ; timeout 300 $G --render.backend glfw --render.offscreen.on --render.width 200 --render.height 200 $args > log 2>&1)
  ne=$(ls wp14-$m-egl/*.png | wc -l) ; ng=$(ls wp14-$m-glfw/*.png 2> /dev/null | wc -l)
  check "offscreen $m : GLFW writes as many images as EGL ($ne)" $ne $ng
  bad=0
  for f in wp14-$m-egl/*.png
  do
    b=$(basename $f)
    [ "$(opts $f 'field.0..path')" == "$(opts wp14-$m-glfw/$b 'field.0..path' 2> /dev/null)" ] || bad=$((bad+1))
  done
  check "offscreen $m : same field in each image" 0 $bad
done

echo "## WP17 : swap interval, render on demand"
cat > swap.c << 'CEOF'
#include <stdio.h>
#include <dlfcn.h>
void glfwSwapInterval (int interval)
{
  /* libglfw is loaded by the glfw plugin, not in the global scope */
  void * h = dlopen ("libglfw.so.3", RTLD_LAZY | RTLD_NOLOAD);
  void (* f) (int) = (void (*) (int)) dlsym (h ? h : RTLD_NEXT, "glfwSwapInterval");
  fprintf (stderr, "glfwSwapInterval (%d)\n", interval);
  f (interval);
}
CEOF
gcc -shared -fPIC -o swap.so swap.c -ldl
LD_PRELOAD=$W/swap.so glfw wp17a.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2 ; quit $w ; status wp17a.log > /dev/null
check "glfwSwapInterval (1) called" 1 "$(grep -c 'glfwSwapInterval (1)' wp17a.log)"

# Idle : a few frames at start, then none
glfw wp17b.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on
w=$(win "Window #0") ; sleep 2
pid=$(xdotool getwindowpid $w)
c0=$(awk '{print $14+$15}' /proc/$pid/stat) ; sleep 2 ; c1=$(awk '{print $14+$15}' /proc/$pid/stat)
sleep 1 ; quit $w ; status wp17b.log > /dev/null
idle=$(frames wp17b.log)
check "idle window, 5 s : at most 10 frames ($idle)" yes "$([ "$idle" != "" ] && [ $idle -le 10 ] && echo yes)"
check "idle window : CPU time over 2 s below 0.2 s ($((c1-c0)) ticks)" yes "$([ $((c1-c0)) -lt 20 ] && echo yes)"

# A key : redrawn
glfw wp17c.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on
w=$(win "Window #0") ; sleep 3
import -window $w wp17c-0.png
keys $w Up ; sleep 1
import -window $w wp17c-1.png
quit $w ; status wp17c.log > /dev/null
check "a key : window redrawn" yes "$([ "$(compare -metric AE wp17c-0.png wp17c-1.png null: 2>&1)" != "0" ] && echo yes)"

# A shell command : redrawn
printf 'sleep 3\nset --view.lat 40\nsleep 3\n' > wp17d.txt
glfw wp17d.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --shell.on --shell.script wp17d.txt
w=$(win "Window #0") ; sleep 1.5
import -window $w wp17d-0.png ; sleep 3
import -window $w wp17d-1.png
status wp17d.log > /dev/null
check "a shell command : window redrawn" yes "$([ "$(compare -metric AE wp17d-0.png wp17d-1.png null: 2>&1)" != "0" ] && echo yes)"

# A resize : redrawn at the new size
glfw wp17e.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on
w=$(win "Window #0") ; sleep 3
xdotool windowsize $w 400 200 ; sleep 2
import -window $w wp17e.png
quit $w ; status wp17e.log > /dev/null
# Drawn again : the globe, 200 pixels high, in the middle (nothing in the 80 columns on the left)
lit=$(convert wp17e.png -fx 'r>0.5' -format '%[fx:round(mean*w*h)]' info:)
left=$(convert wp17e.png -crop 80x200+0+0 -fx 'r>0.5' -format '%[fx:round(mean*w*h)]' info:)
check "a resize : 400x200, globe drawn again in the middle" "400x200 yes 0" \
      "$(identify -format '%wx%h' wp17e.png) $([ $lit -gt 5000 ] && echo yes) $left"
check "a resize : frames drawn after it ($(frames wp17e.log) > $idle)" yes "$([ $(frames wp17e.log) -gt $idle ] && echo yes)"

# Animations : continuous
Z500="--field[0].path $D/z500.grb"
for a in "--scene.rotate_earth.on $Z500" "--scene.light.on --scene.light.rotate.on $Z500" \
         "--field[0].type STREAM --field[0].stream.motion.on --field[0].path $D/aro2.5/S090WIND.U.PHYS.grb $D/aro2.5/S090WIND.V.PHYS.grb"
do
  glfw wp17f.log --render.width 300 --render.height 300 --render.statistics.on $a
  w=$(win "Window #0") ; sleep 5 ; quit $w ; status wp17f.log > /dev/null
  n=$(frames wp17f.log)
  check "animation $(echo $a | cut -d' ' -f1-3) : more frames than idle ($n > $((idle+10)))" yes "$([ "$n" != "" ] && [ $n -gt $((idle+10)) ] && echo yes)"
done

# A travelling : frames while it moves, none once at its end (Scene::isAnimated)
glfw wp17g.log --render.width 300 --render.height 300 --render.statistics.on $Z500 \
  --scene.travelling.on --scene.travelling.frames 10 --scene.travelling.pos2.lon 90
w=$(win "Window #0") ; sleep 5 ; quit $w ; status wp17g.log > /dev/null
n=$(frames wp17g.log)
check "travelling of 10 frames, 5 s : then idle ($n frames <= $((idle+20)))" yes "$([ "$n" != "" ] && [ $n -le $((idle+20)) ] && echo yes)"

fi # LEFT_ONLY

# LD_PRELOAD library : OpenGL calls without a current context, objects created and deleted
g++ -std=c++11 -O1 -fPIC -shared $T/glnoctx.cc -o glnoctx.so -ldl

# noctx OUT : OpenGL calls without a context, from glnoctx.so ("none" if there are none)
noctx ()
{
  [ -f $1 ] || { echo "no report" ; return ; }
  local n=$(awk '$1 == "NOCTX" { s = s $2 "=" $3 " " } END { print s }' $1)
  echo ${n:-none}
}

# live OUT TYPE : objects of TYPE created and deleted
live ()
{
  awk -v t=$2 '($1 == "LIVE") && ($2 == t) { print $3, $4 }' $1
}

# gl OUT ARGS... : glfw run with glnoctx.so, its report in OUT
gl ()
{
  local out=$1; shift
  rm -f $out
  GLNOCTX_OUT=$PWD/$out LD_PRELOAD=$W/glnoctx.so glfw "$@"
}

echo "## W13 : shared objects deleted with the last context"
mkdir -p l13 ; cd l13 ; rm -f *.png
Z="--field[0].path $D2/Z.grb --coast.on --colorbar.on --grid.on --render.width 300 --render.height 300"
# Window closed by Escape
gl l1.out l1.log $Z
w=$(win "Window #0") ; sleep 2 ; quit $w ; status l1.log > /dev/null
check "window closed : no OpenGL call without a context" none "$(noctx l1.out)"
check "window closed : programs created and deleted" yes "$(set -- $(live l1.out program) ; [ $1 -gt 0 ] && [ $1 == $2 ] && echo yes)"
check "window closed : buffers created and deleted" yes "$(set -- $(live l1.out buffer) ; [ $1 -gt 0 ] && [ $1 == $2 ] && echo yes)"
# Clone closed first : the original still draws (shared objects alive), then closed
gl l2.out l2.log $Z
w=$(win "Window #0") ; keys $w ctrl+c
w1=$(win "Window #1") ; sleep 1 ; quit $w1 ; sleep 2
keys $w d ; waitfile snapshot_0000.png ; quit $w ; status l2.log > /dev/null
check "clone closed, then the original : no OpenGL call without a context" none "$(noctx l2.out)"
check "clone closed : the original still draws" yes "$([ $(convert snapshot_0000.png -format '%[fx:round(mean*w*h)]' info: 2> /dev/null || echo 0) -gt 1000 ] && echo yes)"
# Shell : snapshot, clone, clear, snapshot, end of the script
printf 'snapshot\nclone\nsleep 2\nclear\nsleep 1\nsnapshot\nsleep 1\n' > l3.txt
TMO=60 gl l3.out l3.log $Z --shell.on --shell.script l3.txt
status l3.log > /dev/null
check "shell snapshot, clone, clear : no OpenGL call without a context" none "$(noctx l3.out)"
# Errors : window created, scene setup fails. Since the merge with the other fix PRs the field
# error comes before any OpenGL object is created : glnoctx writes no report (no OpenGL call)
noctx0 ()
{
  local r=$(noctx $1)
  [ "$r" == "no report" ] && r=none
  echo $r
}
gl l4.out l4.log --coast.on --field[0].path nonexistent.grb --field[0].fatal.on
check "GLFW window, field error : status 1, no OpenGL call without a context" "1 none" "$(status l4.log) $(noctx0 l4.out)"
gl l5.out l5.log --render.offscreen.on --coast.on --field[0].path nonexistent.grb --field[0].fatal.on
check "GLFW offscreen, field error : status 1, no OpenGL call without a context" "1 none" "$(status l5.log) $(noctx0 l5.out)"
GLNOCTX_OUT=$PWD/l6.out LD_PRELOAD=$W/glnoctx.so egl --render.offscreen.on --coast.on --field[0].path nonexistent.grb --field[0].fatal.on > l6.log 2>&1
st=$?
check "EGL, field error : status 1, no OpenGL call without a context" "1 none" "$st $(noctx0 l6.out)"
# EGL : the context is released before it is destroyed
GLNOCTX_OUT=$PWD/l7.out LD_PRELOAD=$W/glnoctx.so egl --render.offscreen.on --render.offscreen.frames 3 $Z > l7.log 2>&1
check "EGL, 3 frames : no OpenGL call without a context, programs deleted" "none yes" \
      "$(noctx l7.out) $(set -- $(live l7.out program) ; [ $1 -gt 0 ] && [ $1 == $2 ] && echo yes)"
cd $W

echo "## W14 : S reads the frame drawn; framebuffer objects created once"
mkdir -p l14 ; cd l14 ; rm -f *.png
# Without antialiasing : the window of Xvfb has no multisampling, the framebuffer of D has
ZA="--field[0].path $D2/Z.grb --coast.on --colorbar.on --grid.on --render.width 400 --render.height 300 --render.antialiasing.off"
gl s1.out s1.log $ZA
w=$(win "Window #0") ; sleep 2
keys $w s ; waitfile snapshot_0000.png
keys $w d ; waitfile snapshot_0001.png
keys $w Up s ; waitfile snapshot_0002.png
quit $w ; status s1.log > /dev/null
# The depth buffer of the window (24 bits) and of the framebuffer (32 bits, float) : a few
# pixels of the coasts and the grid differ
ae=$(compare -metric AE snapshot_0000.png snapshot_0001.png null: 2>&1)
check "S = D, same view ($ae pixels of 120000 differ, depth precision)" yes "$([ "$ae" -lt 100 ] && echo yes)"
mkdir -p off ; (cd off ; rm -f *.png ; glfw ../off.log --render.offscreen.on $ZA ; status ../off.log > /dev/null)
check "D = GLFW offscreen render of the same view" 0 "$(compare -metric AE snapshot_0001.png off/snapshot_0000.png null: 2>&1)"
ae=$(compare -metric AE snapshot_0000.png off/snapshot_0000.png null: 2>&1)
check "S = GLFW offscreen render of the same view ($ae pixels differ, depth precision)" yes "$([ "$ae" -lt 100 ] && echo yes)"
check "S after Up : the new view" yes "$([ "$(compare -metric AE snapshot_0000.png snapshot_0002.png null: 2>&1)" -gt 1000 ] && echo yes)"
check "S : one glReadPixels per snapshot" "READ 3" "$(grep READ s1.out | tr '\t' ' ')"
# Many snapshots by D, with and without antialiasing : framebuffer objects created once
rm -f *.png
gl s2.out s2.log $Z
w=$(win "Window #0") ; sleep 2
keys $w d d d d d d d d d d ; waitfile snapshot_0009.png
quit $w ; status s2.log > /dev/null
# Textures : 2 for the framebuffers, 1 for the font of the colour bar
check "10 x D, antialiasing : 10 images, 2 framebuffers, 3 textures, 1 renderbuffer created and deleted" "10 2 2 3 3 1 1" \
      "$(ls snapshot_*.png | wc -l) $(live s2.out framebuffer) $(live s2.out texture) $(live s2.out renderbuffer)"
GLNOCTX_OUT=$PWD/s3.out LD_PRELOAD=$W/glnoctx.so egl --render.offscreen.on --render.offscreen.frames 50 --render.antialiasing.off \
  --field[0].path $D2/Z.grb --render.width 200 --render.height 200 > s3.log 2>&1
check "EGL, 50 frames : 1 framebuffer, 1 texture, 1 renderbuffer created and deleted" "1 1 1 1 1 1" \
      "$(live s3.out framebuffer) $(live s3.out texture) $(live s3.out renderbuffer)"
# Resize between two snapshots : new objects at the new size
printf 'snapshot\nset --render.width 200 --render.height 100\nsleep 2\nsnapshot\nsleep 1\n' > s4.txt
rm -f snapshot_*.png
TMO=60 gl s4.out s4.log $ZA --shell.on --shell.script s4.txt
status s4.log > /dev/null
check "shell snapshot, resize, snapshot : 400x300 200x100, framebuffers 2 2" "400x300 200x100 2 2" \
      "$(identify -format '%wx%h ' snapshot_0000.png snapshot_0001.png 2> /dev/null)$(live s4.out framebuffer)"
cd $W

echo
echo "$((count-fail)) ok, $fail failed"
rm -rf $W
exit $fail
