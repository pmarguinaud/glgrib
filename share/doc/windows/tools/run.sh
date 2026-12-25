#!/bin/bash
# Reproduce the problems W1-W14 of WINDOWS.md on master.
# Run from the top of the source tree, after a build:
#   bash share/doc/windows/tools/run.sh > share/doc/windows/tools/run.out 2>&1
# Interactive (GLFW) cases run in Xvfb (displays :157 1600x1000 and :158 2560x1080),
# driven by xdotool; offscreen cases use the EGL backend. Figures go to
# share/doc/windows/fig, scratch files to $WORK.

set -u

TOP=$(pwd)
G=$TOP/bin/glgrib
T=$TOP/share/doc/windows/tools
FIG=$TOP/share/doc/windows/fig
D=$TOP/share/glgrib/testdata
WORK=${WORK:-$HOME/glgrib/tmp-study/windows/run}

[ -x $G ] || { echo "Run from the top of a built source tree" ; exit 1 ; }

export GLGRIB_PREFIX=$TOP MESA_SHADER_CACHE_DISABLE=true
mkdir -p $WORK $FIG
cd $WORK

# Xvfb displays
XPIDS=""
for spec in ":157 1600x1000x24" ":158 2560x1080x24"
do
  set -- $spec
  if ! DISPLAY=$1 xdpyinfo > /dev/null 2>&1
  then
    Xvfb $1 -screen 0 $2 -nolisten tcp > /dev/null 2>&1 &
    XPIDS="$XPIDS $!"
    sleep 2
  fi
done
export DISPLAY=:157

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

# win NAME : the X id of the window named NAME (waits for it, 60 s at most)
win ()
{
  local w=""
  for i in $(seq 1 120)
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

# quit WIN : a long Escape (Window::run polls the key state)
quit ()
{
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

FRANCE="--view.lon 2 --view.lat 46.7 --view.fov 5"
WIND="--field[0].type VECTOR --field[0].path $D/aro2.5/S090WIND.U.PHYS.grb $D/aro2.5/S090WIND.V.PHYS.grb"

echo "==== W1 : OpenGL calls without a current context"

echo "-- W1a : colour bar, T, then the mouse moves"
glfw w1a.log --field[0].path $D/t1198c2.2/Z.grb --colorbar.on
w=$(win "Window #0")
xdotool mousemove --window $w 400 400 ; sleep 1
keys $w t
xdotool mousemove --window $w 500 300
echo "exit status : $(status w1a.log) (139 : segmentation fault)"
[ "$(cat w1a.log.status 2> /dev/null)" = "" ] && quit $w

echo "-- W1b : vector field, Alt-S (resample), then Ctrl-L (master)"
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
convert w1b-0.png w1b-1.png w1b-2.png +append -resize 1200x $FIG/w1-arrows.png
for f in w1b-0 w1b-1 w1b-2
do
  # Arrows are white : count the white pixels
  echo "$f : $(convert $f.png -fx 'r>0.95&&g>0.95&&b>0.95' -format '%[fx:mean*w*h]' info:) white pixels"
done

echo "==== W2 : diff mode, a field of the first file missing from the second"
D2=$D/t1198c2.2
cat $D2/Z.grb $D2/N.grb > zn.grb ; cp $D2/N.grb n.grb
cat $D2/N.grb $D2/I.grb $D2/Z.grb > niz.grb ; cat $D2/N.grb $D2/Z.grb > nz.grb

echo "-- W2a : first field of file 1 (orography) not in file 2"
TMO=20 glfw w2a.log --diff.on --diff.path zn.grb n.grb
sleep 21
echo "exit status : $(status w2a.log) (124 : killed by timeout, no window opened)"
echo "batch (EGL) : $(mkdir -p w2b && cd w2b && rm -f *.png && egl --diff.on --diff.path ../zn.grb ../n.grb && ls)"

echo "-- W2b : file 1 = N I Z, file 2 = N Z : Page Up, then a snapshot (D)"
mkdir -p w2c ; cd w2c ; rm -f *.png
glfw w2c.log --diff.on --diff.path ../niz.grb ../nz.grb --render.width 300
w=$(win "Window #0") ; sleep 3
keys $w Prior d ; sleep 1
keys $w Prior d ; sleep 1
quit $w ; w=$(win "Window #1") ; quit $w ; status w2c.log > /dev/null
for f in snapshot_*.png
do
  echo "$f : $(opts $f "field.0..path" | grep -o "parameterCategory=[^,]*,parameterNumber=[^,]*" | head -1)"
done
cd $WORK

echo "==== W3 : key bindings that do nothing"
mkdir -p w3 ; cd w3 ; rm -f *.png
glfw w3.log --field[0].path $D/z500.grb --scene.light.on --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w ctrl+Tab d ctrl+Up d Tab d
quit $w ; status w3.log > /dev/null
echo "Ctrl-TAB, D  : $(opts snapshot_0000.png 'light|view|rotate')"
echo "Ctrl-Up, D   : $(opts snapshot_0001.png 'light|view|rotate')"
echo "TAB, D       : $(opts snapshot_0002.png 'light|view|rotate')"
cd $WORK
echo "-- keys.pl : bindings tested after an identical one"
perl $T/keys.pl $TOP/src/glGrib/Window.cc | grep -E 'dead|bindings'

echo "==== W4 : Page Up rebuilds the field from the command-line options"
mkdir -p w4 ; cd w4 ; rm -f *.png
glfw w4.log --field[0].path $D/interp/01.grb $D/interp/36.grb $FRANCE
w=$(win "Window #0") ; sleep 2
keys $w g g g d Prior ; sleep 2
keys $w d
quit $w ; status w4.log > /dev/null
echo "G G G, D     : $(opts snapshot_0000.png 'scale|slot')"
echo "Page Up, D   : $(opts snapshot_0001.png 'scale|slot')"
cd $WORK

echo "==== W6 : diff mode windows (screen 2560x1080)"
mkdir -p w6 ; cd w6 ; rm -f *.png
DISPLAY=:158 glfw w6.log --diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002 --render.width 300 --render.height 300
w0=$(DISPLAY=:158 win "Window #0") ; w1=$(DISPLAY=:158 win "Window #1") ; sleep 3
for w in $w0 $w1
do
  DISPLAY=:158 xdotool getwindowname $w getwindowgeometry $w | tr '\n' ' ' ; echo
done
DISPLAY=:158 keys $w1 Up Up Up d ; sleep 1
echo "Up x3 in window #1, D in #1 : $(opts snapshot_0000.png 'view.lat' ) (empty : view.lat 0)"
DISPLAY=:158 keys $w0 Up Up Up ; sleep 1
DISPLAY=:158 keys $w1 d ; sleep 1
echo "Up x3 in window #0, D in #1 : $(opts snapshot_0001.png 'view.lat')"
DISPLAY=:158 quit $w0 ; DISPLAY=:158 quit $w1 ; status w6.log > /dev/null
cd $WORK
echo "-- identical fields in diff mode (batch, FA pair of the test data)"
mkdir -p w6b ; cd w6b ; rm -f *.png
egl --diff.on --diff.path $D/diff/ICMSHFCST+0001 $D/diff/ICMSHFCST+0002 --render.offscreen.format F_%N.png
for f in F_*.png
do
  echo "$f $(opts $f 'field.0..path' | sed -e 's/.*%//' -e 's/".*//') max=$(convert $f -format '%[fx:maxima]' info:)"
done
cd $WORK

echo "==== W7 : errors"
mkdir -p w7 ; cd w7 ; rm -f *.png
egl --diff.on --diff.path $D/z500.grb > e1.log 2>&1 ; echo "EGL diff, one path : status $?" ; head -2 e1.log
egl --review.on --review.path nonexistent.fa > e2.log 2>&1 ; echo "EGL review, missing file : status $?" ; head -2 e2.log
egl --review.on ; echo "EGL --review.on without path : status $? ; $(ls)"
TMO=20 glfw w7.log --review.on ; echo "GLFW --review.on without path : status $(status w7.log)" ; head -2 w7.log
TMO=20 glfw w7b.log --render.opengl.version 4.9 ; echo "GLFW OpenGL 4.9 : status $(status w7b.log)" ; head -2 w7b.log
cd $WORK

echo "==== W8 : offscreen review, GLFW (hidden window) versus EGL"
mkdir -p w8g w8e
(cd w8g ; rm -f *.png ; TMO=120 glfw w8.log --review.on --review.path $D/arpege.123.fa --render.offscreen.on --render.offscreen.format R_%N.png --render.offscreen.frames 2 ;
 sleep 3 ; echo "GLFW window : $(xdotool search --name 'Window' getwindowname %@ 2> /dev/null)" ; status w8.log > /dev/null ; echo "GLFW : $(ls R_*.png | wc -l) images")
(cd w8e ; rm -f *.png ; egl --review.on --review.path $D/arpege.123.fa --render.offscreen.format R_%N.png --render.offscreen.frames 2 ; echo "EGL  : $(ls R_*.png | wc -l) images")

echo "==== W9 : scroll, then a short Escape"
glfw w9a.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
xdotool windowfocus $w ; xdotool key Escape
echo "short Escape, no scroll : $(status w9a.log)"
glfw w9b.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
xdotool windowfocus $w ; xdotool mousemove --window $w 150 150 click 4 ; sleep 1 ; xdotool key Escape
echo "short Escape after a scroll : $(status w9b.log)"
quit $w ; echo "long Escape : $(status w9b.log)"
mkdir -p w9c ; cd w9c ; rm -f *.png
glfw w9c.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w d ; xdotool mousemove --window $w 150 150 click 6 ; sleep 1 ; keys $w d ; xdotool click 4 ; sleep 1 ; keys $w d
quit $w ; status w9c.log > /dev/null
echo "start : $(opts snapshot_0000.png fov) ; horizontal scroll : $(opts snapshot_0001.png fov) ; scroll up : $(opts snapshot_0002.png fov)"
cd $WORK

echo "==== W10 : view values not bounded"
mkdir -p w10 ; cd w10 ; rm -f *.png
glfw w10.log --field[0].path $D/interp/01.grb --coast.on --coast.lines.color red --view.lon 2 --view.lat 46.7 --view.fov 2 --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w d q q d q q d
quit $w ; status w10.log > /dev/null
for f in snapshot_000*.png ; do echo "$f : $(opts $f fov)" ; done
convert snapshot_0000.png snapshot_0001.png snapshot_0002.png +append $FIG/w10-fov.png
cd $WORK

echo "==== W11 : Ctrl-S"
mkdir -p w11 ; cd w11 ; rm -f *
cp $TOP/share/glgrib/glGrib.db .
echo "before : $(sqlite3 glGrib.db 'select * from GRIB2OPTIONS where discipline=0 and parameterCategory=6 and parameterNumber=1;')"
glfw w11.log --field[0].path $D/t1198c2.2/N.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w g ctrl+s
echo "after G, Ctrl-S : $(sqlite3 glGrib.db 'select * from GRIB2OPTIONS where discipline=0 and parameterCategory=6 and parameterNumber=1;')"
chmod 444 glGrib.db ; keys $w g ctrl+s
echo "read-only base, G, Ctrl-S : $(sqlite3 glGrib.db 'select * from GRIB2OPTIONS where discipline=0 and parameterCategory=6 and parameterNumber=1;') ; messages : $(cat w11.log | wc -l)"
quit $w ; status w11.log > /dev/null
cd $WORK

echo "==== W12 : help (Alt-H)"
glfw w12.log --field[0].path $D/z500.grb --render.width 300 --render.height 300
w=$(win "Window #0") ; sleep 2
keys $w alt+h
quit $w ; status w12.log > /dev/null
echo "$(wc -l < w12.log) lines ; Escape : $(grep -ci escape w12.log) ; mouse : $(grep -ci -e mouse -e click -e scroll w12.log)"
grep -E '^(6|EQUAL|G|CONTROL-G|CONTROL-UP|CONTROL-S)\.' w12.log

echo "==== W13 : clone (Ctrl-C), statistics"
glfw w13.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on
w=$(win "Window #0") ; sleep 2
keys $w ctrl+c
w1=$(win "Window #1") ; sleep 2
xdotool getwindowgeometry $w getwindowgeometry $w1 | grep Position
quit $w1 ; sleep 2 ; quit $w ; status w13.log > /dev/null
cat w13.log

echo "==== W14 : idle window"
glfw w14.log --field[0].path $D/z500.grb --render.width 300 --render.height 300 --render.statistics.on
w=$(win "Window #0") ; sleep 10
echo "CPU of glgrib, static scene : $(ps -o %cpu= -p $(pgrep -n -f 'bin/glgrib --render.backend glfw'))%"
quit $w ; status w14.log > /dev/null
cat w14.log

[ "$XPIDS" != "" ] && kill $XPIDS
echo "==== done"
