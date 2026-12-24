#!/bin/bash
# Reproduce the problems H1-H17 of share/doc/shell/SHELL.md on master.
# Run from the top of the tree (bin/glgrib, lib/libglGrib.so built):
#   share/doc/shell/tools/run.sh > share/doc/shell/tools/run.out 2>&1
# Needs: Xvfb and xdotool (GLFW tests on a private display), python3-dev,
# libperl-dev, ImageMagick, ecCodes tools (optional).
# Writes only in a new directory under $WORK (default: ${TMPDIR:-/tmp}).

set -u

TOP=$(pwd)
TOOLS=$TOP/share/doc/shell/tools
T=$TOP/share/glgrib/testdata
mkdir -p ${WORK:-${TMPDIR:-/tmp}}
WORK=$(mktemp -d ${WORK:-${TMPDIR:-/tmp}}/glgrib-shell.XXXXXX)
cd $WORK || exit 1
echo "Work directory: $WORK" | sed 's#/glgrib-shell\..*#/glgrib-shell.XXXXXX#'

export GLGRIB_PREFIX=$TOP MESA_SHADER_CACHE_DISABLE=true

# A private X display for the GLFW tests
XN=91
while [ -e /tmp/.X$XN-lock ]; do XN=$((XN+1)); done
Xvfb :$XN -screen 0 1280x1024x24 -nolisten tcp > /dev/null 2>&1 &
XPID=$!
trap "kill $XPID 2> /dev/null" EXIT
sleep 2
XD=:$XN

# glgrib with EGL, offscreen, no X display; glgrib with GLFW on Xvfb
egl  () { env -u DISPLAY timeout ${TMO:-60} $TOP/bin/glgrib --render.backend egl --render.offscreen.on "$@"; }
glfw () { env DISPLAY=$XD timeout ${TMO:-60} $TOP/bin/glgrib --render.backend glfw "$@"; }

status ()
{
  case $1 in
    0)   echo "exit status 0" ;;
    124) echo "exit status 124 (killed by timeout: hang)" ;;
    134) echo "exit status 134 (abort)" ;;
    139) echo "exit status 139 (segmentation fault)" ;;
    *)   echo "exit status $1" ;;
  esac
}

title () { echo; echo "=== $*"; }

# Feed commands to the shell; print the output without empty prompts
shell ()
{
  local cmds=$1; shift
  printf "$cmds" | "$@" 2>&1 | grep -v -e '^glGrib> $' -e libEGL
  status ${PIPESTATUS[1]}
}

# Bindings, built here from the sources of the tree
title "Build the Python and Perl bindings in the work directory"
mkdir -p py/glGrib pl/glGrib pl/auto/glGrib/glfw
g++ -shared -fPIC -std=c++11 -O1 $(python3-config --includes) -I$TOP/include -DGLGRIB_PREFIX="\"$TOP\"" \
  $TOP/src/python3/glfw/glfw.cc -o py/glGrib/glfw$(python3-config --extension-suffix) \
  -L$TOP/lib -lglGrib -Wl,-rpath,$TOP/lib && echo "Python glGrib.glfw built"
PA=$(perl -MConfig -e 'print $Config{archlibexp}')
PP=$(perl -MConfig -e 'print $Config{privlibexp}')
CF=$(perl -MConfig -e 'print $Config{ccflags}')
(cd $TOP/src/perl5/glfw && xsubpp -typemap $PP/ExtUtils/typemap -output $WORK/pl/glfw.cc glfw.xs 2> /dev/null)
g++ -shared -fPIC -std=c++11 -O1 $CF -I$TOP/src/perl5/glfw -I$PA/CORE -I$TOP/include -DGLGRIB_PREFIX="\"$TOP\"" \
  -DVERSION='"0.01"' -DXS_VERSION='"0.01"' pl/glfw.cc -o pl/auto/glGrib/glfw/glfw.so \
  -L$TOP/lib -lglGrib -Wl,-rpath,$TOP/lib 2> /dev/null && echo "Perl glGrib::glfw built"
cp $TOP/src/perl5/glfw/lib/glGrib/glfw.pm pl/glGrib/

# python3 code; DISPLAY set for GLFW tests only
py  () { env -u DISPLAY timeout ${TMO:-60} python3 -I -c "import sys, time; sys.path.insert (0, '$WORK/py'); import glGrib.glfw as g
$1" 2>&1 | grep -v libEGL; status ${PIPESTATUS[0]}; }
pyx () { env DISPLAY=$XD timeout ${TMO:-60} python3 -I -c "import sys, time, subprocess; sys.path.insert (0, '$WORK/py'); import glGrib.glfw as g
$1" 2>&1 | grep -v libEGL; status ${PIPESTATUS[0]}; }

Z=$T/t49/Z.grb
START="g.start ('--render.backend', 'egl', '--render.offscreen.on')"

title "H1: commands with missing or malformed arguments"
for c in 'sleep' 'sleep abc' 'goto abc' 'pick abc def'
  do
    echo "--- $c"
    shell "$c\n" egl --field[0].path $Z --shell.on
  done
echo "--- script that does not exist"
egl --shell.on --shell.script /nonexistent.in 2>&1 | grep -v libEGL; status ${PIPESTATUS[0]}

title "H2: goto"
echo "--- goto 99999999 (t49 has fewer points), timeout 10 s"
TMO=10 shell 'goto 99999999\n' egl --field[0].path $Z --shell.on
M=$T/atourx01miss/pl_1000_t.grib2
echo "--- goto max on a field with missing values"
shell 'goto max\nget --view.lat --view.lon\n' egl --field[0].path $M --shell.on
if which grib_get_data > /dev/null 2>&1
  then
    echo "ecCodes: maximum without missing values; value at 75.3N 100W"
    grib_get_data -m 9999 $M | awk 'NR > 1 && $3 != 9999 { if ((mx == "") || ($3 > mx)) { mx = $3; a = $1; b = $2 } }
                                    END { print "  max", mx, "at", a, b }'
    grib_get_data -m MISSING $M | awk 'NR > 1 && ($1 > 75.25) && ($1 < 75.35) && ($2 > -100.05) && ($2 < -99.95) { print " ", $0 }'
  fi

title "H3: Python bindings, offscreen: commands outside start/stop"
echo "--- set before start";           py "g.set ('--grid.on')"
echo "--- get before start";           py "print (g.get ('--grid.on'))"
echo "--- set after stop";             py "$START
g.stop ()
g.set ('--grid.on')"
echo "--- stop twice";                 py "$START
g.stop ()
g.stop ()"
echo "--- start twice";                py "$START
$START"
echo "--- sleep without argument";     py "$START
g.sleep ()"
echo "--- unknown option in start";    py "g.start ('--render.backend', 'egl', '--render.offscreen.on', '--foo')
print ('started anyway, window:', g.window ())
g.stop ()"

title "H4: Python bindings, GLFW: after the window is closed"
pyx "g.start ('--render.backend', 'glfw', '--grid.on')
time.sleep (2)
print ('before Escape: get --grid.on ->', g.get ('--grid.on'), ', window ->', g.window ())
w = subprocess.run (['xdotool', 'search', '--name', 'Window'], capture_output = True, text = True).stdout.split ()
subprocess.run (['xdotool', 'key', '--window', w[-1], 'Escape'])
time.sleep (2)
print ('after Escape: get --coast.on ->', g.get ('--coast.on'))
g.start ('--render.backend', 'glfw')
print ('after a new start: window ->', g.window ())
g.stop ()"
echo "--- GLFW, stop then start again"
pyx "g.start ('--render.backend', 'glfw')
time.sleep (1)
print ('window ->', g.window ())
g.stop ()
g.start ('--render.backend', 'glfw')
time.sleep (1)
print ('after restart: window ->', g.window ())
g.stop ()"
echo "--- GLFW, context cannot be created in the render thread"
pyx "g.start ('--render.backend', 'glfw', '--render.opengl.version', '9.9')
print ('not reached')"

title "H5: memory kept by each start/stop (Python, offscreen, t1798 field)"
py "def rss ():
  return int (open ('/proc/self/status').read ().split ('VmRSS:')[1].split ()[0]) // 1024
for i in range (9):
  g.start ('--render.backend', 'egl', '--render.offscreen.on', '--field[0].path', '$T/t1798/Z.grb')
  g.stop ()
  if i % 3 == 2:
    print ('start/stop cycles', i + 1, 'RSS', rss (), 'MiB')"

title "H6: glgrib does not exit when its last window is closed (stdin left open)"
echo "--- GLFW: close command"
(echo close; sleep 12) | TMO=8 glfw --field[0].path $Z --shell.on 2>&1 | grep -v '^glGrib> $'; status ${PIPESTATUS[1]}
echo "--- EGL: close command"
(echo close; sleep 12) | TMO=8 egl --field[0].path $Z --shell.on 2>&1 | grep -v -e '^glGrib> $' -e libEGL; status ${PIPESTATUS[1]}
echo "--- GLFW: offscreen window, closed after its 2 frames"
(sleep 12) | TMO=8 glfw --field[0].path $Z --render.offscreen.on --render.offscreen.frames 2 --shell.on 2>&1 | grep -v '^glGrib> $'; status ${PIPESTATUS[1]}
echo "--- GLFW: Escape in the window"
( (sleep 15) | TMO=10 glfw --field[0].path $Z --shell.on > esc.out 2>&1; echo $? > esc.status ) &
EPID=$!
sleep 5
W=$(DISPLAY=$XD xdotool search --name 'Window' 2> /dev/null | tail -1)
DISPLAY=$XD xdotool key --window $W Escape
sleep 1
echo "windows left on the display after Escape: $(DISPLAY=$XD xdotool search --name 'Window' 2> /dev/null | wc -l)"
wait $EPID
status $(cat esc.status)

title "H7: synchronous mode (EGL), snapshot without Scene::update"
mkdir -p h7 && cd h7
shell "set --colorbar.on --scene.title.on\nsnapshot\nset --field[0].path $T/t850.grb\nsnapshot\n" \
  egl --field[0].path $Z --render.width 600 --render.height 400 --shell.on
egl --field[0].path $Z --render.width 600 --render.height 400 --colorbar.on --scene.title.on \
  --render.offscreen.format ref_%N.png > /dev/null 2>&1
convert snapshot_0000.png -crop 600x16+0+0 +repage t1.png
convert ref_0000.png -crop 600x16+0+0 +repage t2.png
echo "pixels that differ, shell snapshot vs command line (same options): $(compare -metric AE snapshot_0000.png ref_0000.png null: 2>&1)"
echo "of which in the title band (rows 0-15): $(compare -metric AE t1.png t2.png null: 2>&1)"
cd $WORK

title "H8: snapshot ignores --render.offscreen.format"
mkdir -p h8 && cd h8
shell 'snapshot\n' egl --field[0].path $Z --render.offscreen.format TEST_%N.png --shell.on
echo "files written: $(ls)"
cd $WORK

title "H9: interactive mode, clone is done later by the main thread"
shell 'clone\nwindow 1\nset --grid.on\nwindow\nsleep 1\nwindow\n' \
  glfw --field[0].path $Z --render.width 200 --render.height 200 --shell.on
echo "--- window 5 (no such window), then window"
shell 'window 5\nwindow\n' egl --field[0].path $Z --shell.on
echo "--- bindings, offscreen: clone does nothing"
py "$START
g.clone ()
print ('window after clone ->', g.window ())
g.stop ()"

title "H11: set --field[0].path keeps the preferences of the previous field"
shell "get --field[0].palette.name --field[0].palette.min --field[0].palette.max\nset --field[0].path $T/t850.grb\nget --field[0].palette.name --field[0].palette.min --field[0].palette.max\n" \
  egl --field[0].path $Z --shell.on
echo "--- t850.grb given on the command line"
shell "get --field[0].palette.name --field[0].palette.min --field[0].palette.max\n" \
  egl --field[0].path $T/t850.grb --shell.on

title "H12: the tests of runtest.pl do not use the shell"
mkdir -p rt/scripts rt/share/glgrib && cp $TOP/scripts/runtest.pl rt/scripts/
ln -s $TOP/bin rt/bin; ln -s $T rt/share/glgrib/testdata
(cd rt && env -u DISPLAY AUTO=1 NAME=shell timeout 120 perl scripts/runtest.pl 2>&1 | grep -v libEGL | grep -e '^Running' -e 'glgrib ' | sed "s#$WORK/rt/scripts/../##")
(cd rt && env -u DISPLAY AUTO=1 NAME=shell_batch timeout 120 perl scripts/runtest.pl 2>&1 | grep -v libEGL | grep -e '^Running' -e 'glgrib ' | sed "s#$WORK/rt/scripts/../##")
echo "images kept by runtest.pl: $(cd rt && ls -d test.run/*)"
echo "PNG files written by shell_batch: $(cd rt && ls *.png 2> /dev/null | wc -l)"

title "H13: silent errors, undocumented commands"
shell 'foo bar\nhelp\nlist /nonexistent\n' egl --field[0].path $Z --shell.on
printf 'set --foo\nfoo\nset --field[0].path /nonexistent.grb\n' > bad.in
echo "--- script with errors"
egl --shell.on --shell.script bad.in 2>&1 | grep -v libEGL; status ${PIPESTATUS[0]}
echo "--- script without --shell.on"
printf 'get --grid.on\n' > get.in
egl --shell.script get.in --render.offscreen.format nosh_%N.png 2>&1 | grep -v libEGL; status ${PIPESTATUS[0]}
echo "files written: $(ls nosh_* 2> /dev/null)"
echo "--- shell commands in the man page"
echo "lines naming snapshot, goto or resolve: $(zcat $TOP/share/man/man1/glgrib.1.gz | grep -c -w -e snapshot -e goto -e resolve)"
echo "--- --shell.script in --help-long"
echo "lines: $($TOP/bin/glgrib --help-long 2>&1 | grep -c 'shell.script')"

title "H14: completion and history"
env -u DISPLAY timeout 60 python3 -I $TOOLS/pty_complete.py $TOP/bin/glgrib --render.backend egl --render.offscreen.on --shell.on 2>&1 | grep -v libEGL
echo "history file in the current directory: $(ls -a | grep glGribHistory), $(wc -l < .glGribHistory) lines"

title "H15: commands available in each front end"
echo "shell (Shell::execute): $(grep -o 'glGribShellIfCommand ([01], [a-z]*)' $TOP/src/glGrib/Shell.cc | sed 's/.*, //; s/)//' | tr '\n' ' ')"
echo "Python glGrib.glfw:     $(grep -o '^createCommand ([a-z]*' $TOP/src/python3/glfw/glfw.cc | sed 's/.*(//' | tr '\n' ' ')"
echo "Perl glGrib::glfw:      $(grep -o 'qw (start.*)' $TOP/src/perl5/glfw/lib/glGrib/glfw.pm | sed 's/qw (//; s/)//; s/ [01]//g')"
py "$START
print ('Python json () returns a', type (g.json ('--grid.on')).__name__, '; get () returns a', type (g.get ('--grid.on')).__name__)
g.stop ()"

title "H16: paths and packaging"
(cd $TOP/src/glGribTk && echo "tk.sh: $(grep -o '\-Mblib=[^ ]*' tk.sh), directory exists: $(test -d ../perl/glfw && echo yes || echo no)")
(cd $TOP/src/perl5/glfw/t && echo "Perl tests: GLGRIB_PREFIX=\$Bin/../.. contains share/glgrib: $(test -d ../../share/glgrib && echo yes || echo no)")
(cd $TOP/src/python3/glfw && echo "glGribField.py: ../../share/glgrib/testdata exists: $(test -d ../../share/glgrib/testdata && echo yes || echo no)")
echo "glGribTk $(grep -o "PREREQ_PM.*" $TOP/src/glGribTk/Makefile.PL)"
echo "files referring to src/perl5/egl.pl: $(grep -rl 'egl\.pl' $TOP/CMakeLists.txt $TOP/src $TOP/scripts 2> /dev/null | grep -v 'egl\.pl$' | wc -l)"

title "H17: Tk GUI, panels of the main window"
shell 'json +base --\n' egl --shell.on | grep '^\[\[' > base.json
perl -MJSON -e 'local $/; my $j = decode_json (<STDIN>); my (%s, @o);
  for (@$j) { (my $n = $_->[0]) =~ s/^--//; my ($t) = split (m/\./, $n); push (@o, $t) unless ($s{$t}++); }
  print scalar (@o), " panels: @o\n"' < base.json
