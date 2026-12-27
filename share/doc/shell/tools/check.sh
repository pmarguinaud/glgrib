#!/bin/bash
# Check the fixes of share/doc/shell/FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/shell/tools/check.sh
# Needs : Xvfb and xdotool (GLFW cases on a private display), ImageMagick, and the bindings
# built in the tree (KD2, #54) : make in src/perl5/glfw and in src/python3/glfw.
# Exit status : number of failures

set -u

G=$(pwd)
TOOLS=$G/share/doc/shell/tools
D=$G/share/glgrib/testdata
W=$(mktemp -d ${TMPDIR:-/tmp}/glgrib-shell-check.XXXXXX)
cd $W || exit 1

export GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true
# History of the shell : in $W, not in the home directory of the user
export HOME=$W

XN=91
while [ -e /tmp/.X$XN-lock ]; do XN=$((XN+1)); done
Xvfb :$XN -screen 0 1280x1024x24 -nolisten tcp > /dev/null 2>&1 &
XPID=$!
trap "kill $XPID 2> /dev/null" EXIT
sleep 2
XD=:$XN

egl  () { env -u DISPLAY timeout ${TMO:-60} $G/bin/glgrib --render.backend egl --render.offscreen.on "$@"; }
glfw () { env DISPLAY=$XD timeout ${TMO:-60} $G/bin/glgrib --render.backend glfw "$@"; }

fail=0

check ()
{
  local what=$1 expected=$2 got=$3
  if [ "$got" == "$expected" ]
  then
    echo "ok     $what"
  else
    echo "FAILED $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

# Output of the shell fed with commands, without the prompts; last line : exit status
shell ()
{
  local cmds=$1; shift
  printf "$cmds" | "$@" 2>&1 | grep -v -e '^glGrib> $' -e libEGL
  echo "status ${PIPESTATUS[1]}"
}

# Bindings (glGrib::shell, glGrib.shell, KD2) : those built in the tree
PLDIR=$G/src/perl5/glfw
PYDIR=$(ls -d $G/src/python3/glfw/build/lib.* 2> /dev/null | head -1)
if [ ! -f $PLDIR/blib/lib/glGrib/shell.pm ] || [ "$PYDIR" == "" ]
then
  echo "Build the bindings first : make in src/perl5/glfw and in src/python3/glfw"
  exit 1
fi
# The Python extension has no rpath to libglGrib
export LD_LIBRARY_PATH=$G/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}

py  () { env -u DISPLAY timeout ${TMO:-60} python3 -I -c "import sys, time; sys.path.insert (0, '$PYDIR'); import glGrib.shell as g
$1" 2>&1 | grep -v libEGL; echo "status ${PIPESTATUS[0]}"; }
pyx () { env DISPLAY=$XD timeout ${TMO:-60} python3 -I -c "import sys, time, subprocess; sys.path.insert (0, '$PYDIR'); import glGrib.shell as g
$1" 2>&1 | grep -v libEGL; echo "status ${PIPESTATUS[0]}"; }
pl  () { env -u DISPLAY timeout ${TMO:-60} perl -I$PLDIR/blib/lib -I$PLDIR/blib/arch -MglGrib::shell -e "$1" 2>&1 | grep -v libEGL; echo "status ${PIPESTATUS[0]}"; }

Z=$D/t49/Z.grb
START="g.start ('--render.backend', 'egl', '--render.offscreen.on')"

echo "## H1 : malformed arguments"
for c in 'sleep' 'sleep abc' 'sleep -1' 'goto abc' 'goto' 'pick abc def' 'pick 1' 'window abc' 'clone 1'
do
  out=$(shell "$c\nget --grid.on\n" egl --field[0].path $Z --shell.on)
  check "'$c' : error, next command runs, status 1 (HD3)" "1 1 status 1" \
        "$(echo "$out" | grep -c "^Error: ${c%% *}: ") $(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | tail -1)"
done
out=$(egl --shell.on --shell.script /nonexistent.in 2>&1)
check "missing script : message (status 1 with windows-fixes W7)" 1 "$(echo "$out" | grep -c 'Cannot open script /nonexistent.in')"

echo "## H2 : goto"
out=$(TMO=10 shell 'goto 99999999\ngoto -1\n' egl --field[0].path $Z --shell.on)
check "goto past the last point : error, no hang, status 1" "2 status 1" "$(echo "$out" | grep -c 'out of range (0 to 4095)') $(echo "$out" | tail -1)"
out=$(shell 'goto 4095\nget --view.lat\n' egl --field[0].path $Z --shell.on)
check "goto last point" "--view.lat -87.27" "$(echo "$out" | grep -o -- '--view.lat -*[0-9]*\.[0-9][0-9]')"
out=$(shell 'goto max\nget --view.lat --view.lon\n' egl --field[0].type VECTOR --field[0].path $D/aro_small/S041WIND.U.PHYS.grb $D/aro_small/S041WIND.V.PHYS.grb --shell.on)
check "goto max on a vector field moves the view" 0 "$(echo "$out" | grep -c -- '--view.lat 0 --view.lon 0')"
check "goto max on a vector field : no error" 0 "$(echo "$out" | grep -c '^Error')"

echo "## H3 : bindings outside start and stop"
check "Python set before start : RuntimeError" 1 "$(py "g.set ('--grid.on')" | grep -c 'RuntimeError: set: not started')"
check "Python get before start : RuntimeError" 1 "$(py "g.get ('--grid.on')" | grep -c 'RuntimeError: get: not started')"
check "Python set after stop : RuntimeError" 1 "$(py "$START
g.stop ()
g.set ('--grid.on')" | grep -c 'RuntimeError: set: not started')"
check "Python stop twice : nothing" "status 0" "$(py "$START
g.stop ()
g.stop ()")"
check "Python start twice : RuntimeError" 1 "$(py "$START
$START" | grep -c 'RuntimeError: start: already started')"
check "Python unknown option in start : RuntimeError" 1 "$(py "g.start ('--render.backend', 'egl', '--render.offscreen.on', '--foo')" | grep -c 'RuntimeError: start: wrong options')"
check "Python sleep () : RuntimeError" 1 "$(py "$START
g.sleep ()" | grep -c 'RuntimeError: sleep: wrong number')"
check "Python error caught, start again works" "['0'] status 0" "$(py "try:
  g.set ('--grid.on')
except RuntimeError:
  pass
$START
print (g.window ())
g.stop ()" | tr '\n' ' ' | sed 's/ $//')"
check "Perl set before start : dies" "set: not started (call start first) status 0" \
      "$(pl "eval { 'glGrib::shell'->set ('--grid.on') }; print \$@" | tr '\n' ' ' | sed 's/ $//')"
check "Perl start, get, stop" "--grid.off status 0" \
      "$(pl "'glGrib::shell'->start ('--render.backend', 'egl', '--render.offscreen.on'); print 'glGrib::shell'->get ('--grid.on'), qq(\n); 'glGrib::shell'->stop ()" | tr '\n' ' ' | sed 's/ $//')"
check "Perl deprecated name glGrib::glfw still loads and runs" "--grid.off" \
      "$(env -u DISPLAY timeout 60 perl -I$PLDIR/blib/lib -I$PLDIR/blib/arch -MglGrib::glfw -e "'glGrib::glfw'->start ('--render.backend', 'egl', '--render.offscreen.on'); print 'glGrib::glfw'->get ('--grid.on'), qq(\n); 'glGrib::glfw'->stop ()" 2>&1 | grep -v -e libEGL -e deprecated | tr -d '\n')"

echo "## H4 : bindings with GLFW, after the window is closed"
out=$(pyx "g.start ('--render.backend', 'glfw', '--grid.on')
time.sleep (2)
w = subprocess.run (['xdotool', 'search', '--name', 'Window'], capture_output = True, text = True).stdout.split ()
subprocess.run (['xdotool', 'key', '--window', w[-1], 'Escape'])
time.sleep (2)
print ('after Escape:', g.get ('--coast.on'))
g.start ('--render.backend', 'glfw', '--coast.on')
time.sleep (1)
print ('new start:', g.get ('--coast.on'))
g.stop ()
g.start ('--render.backend', 'glfw')
time.sleep (1)
print ('after stop and start:', g.window ())
g.stop ()")
check "after Escape : nothing returned" 1 "$(echo "$out" | grep -c '^after Escape: \[\]')"
check "start after Escape opens a window" 1 "$(echo "$out" | grep -c "^new start: \['--coast.on'\]")"
check "stop, then start again" 1 "$(echo "$out" | grep -c "^after stop and start: \['[0-9]*'\]")"
check "exit status" "status 0" "$(echo "$out" | tail -1)"
out=$(pyx "try:
  g.start ('--render.backend', 'glfw', '--review.on')
except RuntimeError as e:
  print ('error:', e)
$START
print (g.window ())
g.stop ()")
check "error in the render thread : RuntimeError, then start" "error: Option --review.path is required ['0'] status 0" "$(echo "$out" | tr '\n' ' ' | sed 's/ $//')"

echo "## H5 : memory of start and stop"
out=$(py "def rss ():
  return int (open ('/proc/self/status').read ().split ('VmRSS:')[1].split ()[0]) // 1024
r = []
for i in range (12):
  g.start ('--render.backend', 'egl', '--render.offscreen.on', '--field[0].path', '$D/t1798/Z.grb')
  g.stop ()
  r.append (rss ())
print ('growth', 1 if r[11] - r[3] > 40 else 0, r)")
check "RSS after 12 cycles within 40 MiB of the RSS after 4" 1 "$(echo "$out" | grep -c '^growth 0')"

echo "## H6 : exit when the last window closes (stdin left open)"
(echo close; sleep 12) | TMO=8 glfw --field[0].path $Z --shell.on > /dev/null 2>&1
check "GLFW, close" 0 "${PIPESTATUS[1]}"
(echo close; sleep 12) | TMO=8 egl --field[0].path $Z --shell.on > /dev/null 2>&1
check "EGL, close" 0 "${PIPESTATUS[1]}"
(sleep 12) | TMO=8 glfw --field[0].path $Z --render.offscreen.on --render.offscreen.frames 2 --shell.on > /dev/null 2>&1
check "GLFW, offscreen window after its frames" 0 "${PIPESTATUS[1]}"
( (sleep 15) | TMO=10 glfw --field[0].path $Z --render.title EscapeTest --shell.on > /dev/null 2>&1; echo $? > esc.status ) &
EPID=$!
sleep 4
WID=$(DISPLAY=$XD xdotool search --name 'EscapeTest' 2> /dev/null | tail -1)
DISPLAY=$XD xdotool key --window $WID Escape 2> /dev/null
wait $EPID
check "GLFW, Escape" 0 "$(cat esc.status)"
out=$(shell 'get --grid.on\n' egl --field[0].path $Z --shell.on)
check "end of input still closes" "status 0" "$(echo "$out" | tail -1)"

echo "## H7 : synchronous snapshot updates the scene"
mkdir -p h7 && cd h7
shell "set --colorbar.on --scene.title.on\nsnapshot\nset --field[0].path $D/t850.grb\nsnapshot\n" \
  egl --field[0].path $Z --render.width 600 --render.height 400 --shell.on > /dev/null
egl --field[0].path $Z --render.width 600 --render.height 400 --colorbar.on --scene.title.on \
  --render.offscreen.format ref_%N.png > /dev/null 2>&1
egl --field[0].path $D/t850.grb --render.width 600 --render.height 400 --colorbar.on --scene.title.on \
  --render.offscreen.format ref2_%N.png > /dev/null 2>&1
check "title and colour bar, as on the command line" 0 "$(compare -metric AE snapshot_0000.png ref_0000.png null: 2>&1)"
check "new field : colour bar and title of t850" 0 "$(compare -metric AE snapshot_0001.png ref2_0000.png null: 2>&1)"
cd $W

echo "## H8 : snapshot file names"
mkdir -p h8 && cd h8
shell 'snapshot\nsnapshot named_%%N.png\n' egl --field[0].path $Z --render.offscreen.format TEST_%N.png --shell.on > /dev/null
mkdir -p sub
shell 'snapshot sub/x_%%N.png\n' egl --field[0].path $Z --shell.on > /dev/null
check "--render.offscreen.format and FORMAT argument" "named_0001.png sub/x_0000.png TEST_0000.png" "$(ls named_* TEST_* sub/* | sort -f | tr '\n' ' ' | sed 's/ $//')"
cd $W

echo "## H9 : window commands complete before the next one"
out=$(shell 'clone\nwindow 1\nset --grid.on\nwindow\nget --grid.on\nwindow 0\nget --grid.on\n' \
  glfw --field[0].path $Z --render.width 200 --render.height 200 --shell.on)
check "GLFW, clone then window 1 : window 1 selected at once" 1 "$(echo "$out" | grep -c '^ > 1')"
check "GLFW, set went to window 1 only" "--grid.on --grid.off" "$(echo "$out" | grep -- '^--grid' | tr -d ' ' | tr '\n' ' ' | sed 's/ $//')"
out=$(shell 'clone\nwindow\nclose\nwindow\n' glfw --field[0].path $Z --render.width 200 --render.height 200 --shell.on)
check "GLFW, close : the window is gone at the next command" "2 1" "$(echo "$out" | sed -n '1,/^glGrib> close/p' | grep -c '^ > \|^   ') $(echo "$out" | sed -n '/^glGrib> close/,$p' | grep -c '^ > \|^   ')"
out=$(shell 'window 5\nwindow\n' egl --field[0].path $Z --shell.on)
check "window 5 : error, window 0 kept" "1 1" "$(echo "$out" | grep -c '^Error: window: no window 5') $(echo "$out" | grep -c '^ > 0')"
check "bindings offscreen : clone" "['0', '1']" "$(py "$START
g.clone ()
print (g.window ())
g.stop ()" | head -1)"

echo "## H11 : set --field[0].path and the preferences"
out=$(shell "set --field[0].path $D/t850.grb\nget --field[0].palette.name --field[0].palette.min\n" egl --field[0].path $Z --shell.on)
# t850.grb (paramId 130) has the preferences of GRIB2 0/0/0 since fields-fixes (#47) : cold_hot from 253.15
check "preferences of the new field" 1 "$(echo "$out" | grep -c -- '--field\[0\].palette.name cold_hot --field\[0\].palette.min 253.15')"
out=$(shell "set --field[0].path $D/t850.grb\nget --field[0].palette.name --field[0].scale\n" egl --field[0].path $Z --field[0].palette.name cold_hot --field[0].scale 1.02 --shell.on)
check "options given by the user are kept" 1 "$(echo "$out" | grep -c -- '--field\[0\].palette.name cold_hot --field\[0\].scale 1.02')"

echo "## H13 : errors and documentation"
out=$(shell 'foo bar\nhelp\nhelp goto\nhelp --grid.color\nhelp --nothing\nlist /no/such/file\nlist /etc/hostname\n' egl --field[0].path $Z --shell.on)
check "unknown command" 1 "$(echo "$out" | grep -c '^Error: Unknown command foo')"
check "help lists the 14 commands" 14 "$(echo "$out" | sed -n '/^Commands/,/^glGrib>/p' | grep -c '^  [a-z]* .*: ')"
check "help goto" 1 "$(echo "$out" | grep -c '^goto min|max|INDEX : ')"
check "help of an option" 1 "$(echo "$out" | grep -c -- '^ --grid.color : COLOR')"
check "help of an unknown prefix" 1 "$(echo "$out" | grep -c '^Error: help: no command or option --nothing')"
check "list of a missing file" 1 "$(echo "$out" | grep -c '^Error: list: cannot open /no/such/file')"
check "list of a file without fields" 1 "$(echo "$out" | grep -c '^Error: list: no field in /etc/hostname')"
printf 'get --grid.on\n' > get.in
check "--shell.script without --shell.on runs the script" "--grid.off" "$(egl --shell.script get.in 2>&1 | grep -v libEGL | tr -d ' ')"
check "--shell.script in --help-long" 1 "$($G/bin/glgrib --help-long 2>&1 | grep -c -- '--shell.script ')"
check "man page : SHELL COMMANDS, 14 items" "1 14" \
      "$($G/bin/glgrib --pod | grep -c '^=head1 SHELL COMMANDS') $($G/bin/glgrib --pod | sed -n '/^=head1 SHELL COMMANDS/,/^=back/p' | grep -c '^=item')"
check "page share/doc/glgrib/SCRIPTING.md" 1 "$(grep -c '^# glgrib shell and scripting' $G/share/doc/glgrib/SCRIPTING.md)"

echo "## H14 : completion and history"
out=$(env -u DISPLAY timeout 60 python3 -I $TOOLS/pty_lines.py 'help --grid.colo\t' 'json --grid.colo\t' ' get --grid.colo\t' \
      'sna\t' 'get +di\t --grid.on' 'wind\t' -- $G/bin/glgrib --render.backend egl --render.offscreen.on --shell.on 2>&1 | grep -v libEGL)
check "help --grid.colo" 1 "$(echo "$out" | grep -c "^'help --grid.colo\\\\t\\\\n' -> help --grid.color |")"
check "json --grid.colo" 1 "$(echo "$out" | grep -c '^.json --grid.colo.* -> json --grid.color |')"
check "leading space" 1 "$(echo "$out" | grep -c '^. get --grid.colo.* -> get --grid.color |')"
check "command names" 2 "$(echo "$out" | grep -c -e "-> snapshot\$" -e "-> window |")"
check "+diff" 1 "$(echo "$out" | grep -c -e "-> get +diff  *--grid.on\$")"
check "history in the home directory, not in the current one" "1 0" "$(ls $W/.glGribHistory 2> /dev/null | wc -l) $(ls -a h7 h8 . | grep -c '^.glGribHistory$' | awk '{print $1 - 1}')"
seq 1 1500 | sed 's/^/get --grid.on # /' > $W/.glGribHistory
env -u DISPLAY timeout 60 python3 -I $TOOLS/pty_lines.py 'get --grid.on' -- $G/bin/glgrib --render.backend egl --render.offscreen.on --shell.on > /dev/null 2>&1
check "history truncated to 1000 lines" 1000 "$(wc -l < $W/.glGribHistory)"
\rm -f $W/.glGribHistory
shell 'get --grid.on\n' egl --field[0].path $Z --shell.on > /dev/null
check "no history when stdin is a pipe" 0 "$(ls $W/.glGribHistory 2> /dev/null | wc -l)"

echo "## H16 : paths and packaging"
(cd $G/src/glGribTk && check "tk.sh : module directory exists" 1 "$(grep -o '\-Mblib=[^ ]*' tk.sh | sed 's/-Mblib=//' | xargs -I{} test -d {} && echo 1)")
(cd $G/src/perl5/glfw/t && check "Perl tests : GLGRIB_PREFIX is the top of the tree" 1 "$(test -d ../../../../share/glgrib && grep -c 'Bin/../../../..' offline.t)")
check "Perl t/offline.t passes" "ok 1 - use glGrib::glfw;" "$(cd $W && env -u DISPLAY PERL5LIB=$PLDIR/blib/lib:$PLDIR/blib/arch timeout 60 perl $G/src/perl5/glfw/t/offline.t 2>&1 | grep '^ok')"
check "glGribField.py : data path from the script" 1 "$(grep -c "os.path.dirname (os.path.abspath (__file__))" $G/src/python3/glfw/glGribField.py)"
check "setup.py : absolute top" 1 "$(grep -c 'TOP = os.path.abspath' $G/src/python3/glfw/setup.py)"
check "Makefile.PL : prerequisites" "1 0" "$(grep -c "'glGrib::shell' => .*'DBI' =>" $G/src/glGribTk/Makefile.PL) $(grep -c 'gflw\|DBI.pm' $G/src/glGribTk/Makefile.PL)"
check "README of glGribTk" 0 "$(grep -c 'blah' $G/src/glGribTk/README)"
check "egl.pl removed" 0 "$(ls $G/src/perl5/egl.pl 2> /dev/null | wc -l)"

echo "## H18 : code"
check "no unused process_* members" 0 "$(grep -c 'process_\(close\|snapshot\|sleep\|clone\|set\|clear\|goto\)' $G/include/glGrib/Shell.h)"
check "no readline in Shell.cc" 0 "$(grep -c readline $G/src/glGrib/Shell.cc)"
check "no busy wait in ShellInterpreter" 0 "$(grep -c 'while (! hasstarted);' $G/src/glGrib/ShellInterpreter.cc)"
check "Perl unknown command : dies" "1 status 0" "$(pl "eval { glGrib::shell::_execute_ (1, 'nosuchcommand') }; print ((\$@ ne '') ? 1 : 0)" | tr '\n' ' ' | sed 's/ $//')"

echo "## HD3 : errors in scripts, exit status"
printf 'get --grid.on\nfoo\nget --coast.on\n' > fail.in
printf 'get --grid.on\nget --coast.on\n' > good.in
out=$(egl --field[0].path $Z --shell.script fail.in 2>&1; echo "status $?")
check "script with a failing command : goes on, status 1" "1 1 1 status 1" \
      "$(echo "$out" | grep -c '^Error: Unknown command foo') $(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | grep -c -- '^--coast.off') $(echo "$out" | tail -1)"
out=$(egl --field[0].path $Z --shell.script fail.in --shell.errexit.on 2>&1; echo "status $?")
check "--shell.errexit.on : stops at the error, status 1" "1 1 0 status 1" \
      "$(echo "$out" | grep -c '^Error: Unknown command foo') $(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | grep -c -- '^--coast.off') $(echo "$out" | tail -1)"
out=$(egl --field[0].path $Z --shell.script fail.in --shell.errexit.on --shell.prompt.on < /dev/null 2>&1; echo "status $?")
check "--shell.errexit.on : no prompt after the error" "0 status 1" "$(echo "$out" | grep -c 'glGrib>') $(echo "$out" | tail -1)"
out=$(egl --field[0].path $Z --shell.script good.in 2>&1; echo "status $?")
check "script without failure : status 0" "status 0" "$(echo "$out" | tail -1)"
out=$(shell 'foo\nget --grid.on\n' egl --field[0].path $Z --shell.on)
check "commands from a pipe : go on, status 1" "1 status 1" "$(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | tail -1)"
out=$(shell 'foo\nget --grid.on\n' egl --field[0].path $Z --shell.on --shell.errexit.on)
check "commands from a pipe, --shell.errexit.on : stop, status 1" "0 status 1" "$(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | tail -1)"
out=$(shell 'get --grid.on\n"abc\nget --coast.on\n' egl --field[0].path $Z --shell.on)
check "malformed line : error, status 1" "1 1 status 1" "$(echo "$out" | grep -c '^Error: Malformed command') $(echo "$out" | grep -c -- '^--coast.off') $(echo "$out" | tail -1)"
out=$(env -u DISPLAY timeout 60 python3 -I $TOOLS/pty_lines.py 'foo' 'get --grid.on' -- $G/bin/glgrib --render.backend egl --render.offscreen.on --field[0].path $Z --shell.on 2>&1 | grep -v libEGL)
check "errors typed at a terminal : status 0" "1 status 0" "$(echo "$out" | grep -c 'Unknown command foo') $(echo "$out" | tail -1)"
mkdir -p hd3 && cd hd3
egl --field[0].path /no/such/file.grb --coast.on --grid.on --render.width 400 --render.height 300 --render.offscreen.format nf_%N.png > nf.out 2>&1
st=$?
egl --coast.on --grid.on --render.width 400 --render.height 300 --render.offscreen.format ref_%N.png > /dev/null 2>&1
check "field that cannot be loaded : message, status 1, the rest drawn" "1 1 0" \
      "$(grep -c '^Cannot load field' nf.out) $st $(compare -metric AE nf_0000.png ref_0000.png null: 2>&1)"
glfw --field[0].path /no/such/file.grb --coast.on --render.offscreen.on --render.offscreen.frames 1 --render.offscreen.format g_%N.png > /dev/null 2>&1
check "field that cannot be loaded, GLFW : status 1, image written" "1 1" "$? $(ls g_*.png | wc -l)"
(echo close; sleep 12) | TMO=8 glfw --field[0].path /no/such/file.grb --coast.on --shell.on > /dev/null 2>&1
check "field that cannot be loaded, GLFW window : status 1" 1 "${PIPESTATUS[1]}"
cd $W
check "--shell.errexit.on in --help-long" 1 "$($G/bin/glgrib --help-long 2>&1 | grep -c -- '--shell.errexit.on ')"

echo "## HD4 : commands run by the main thread between two frames"
GW="--field[0].path $Z --render.width 200 --render.height 200"
out=$(env DISPLAY=$XD timeout 60 python3 -I $TOOLS/pty_lines.py 'get --grid.on' 'clone' 'window' 'window 1' 'set --grid.on' 'get --grid.on' \
      'json --grid.on' 'close' 'window' 'get --grid.on' -- $G/bin/glgrib --render.backend glfw $GW --shell.on 2>&1)
check "GLFW at a terminal : get, clone, window, set, json, close" "2 1 1 1 1 status 0" \
      "$(echo "$out" | grep -c -- "-> get --grid.on | --grid.off\$") $(echo "$out" | grep -c -- "^'window.n' -> window | Window list: | > 0 | 1\$") \
$(echo "$out" | grep -c -- "-> get --grid.on | --grid.on\$") $(echo "$out" | grep -c -- '-> json --grid.on | \[\["--grid.on","BOOLEAN","Display grid",true\]\]$') \
$(echo "$out" | grep -c -- "^'window.n' -> window | Window list: | > 0\$") $(echo "$out" | tail -1)"
printf 'clone\nwindow 1\nset --grid.on\nclose\nwindow\nclear\nget --grid.on\njson --coast.on\nhelp sleep\nsleep 1\nlist %s\n' $Z > hd4.in
out=$(glfw $GW --shell.script hd4.in 2>&1; echo "status $?")
check "GLFW script : close and clear done before the next command; get, json, help, list" "1 1 1 1 1 status 0" \
      "$(echo "$out" | grep -c '^ > 0$') $(echo "$out" | grep -c -- '^--grid.off') $(echo "$out" | grep -c -- '"--coast.on","BOOLEAN"') \
$(echo "$out" | grep -c '^sleep SECONDS : ') $(echo "$out" | grep -c '^discipline=') $(echo "$out" | tail -1)"
for i in $(seq 1 200); do echo "set --scene.title.text $i"; echo "get --scene.title.text"; done > many.in
out=$(glfw $GW --shell.on < many.in 2>&1 | grep -- '^--scene.title.text' | awk '{print $2}' | tr '\n' ' ')
check "GLFW, 200 set/get pairs from a pipe : no race" "$(seq 1 200 | tr '\n' ' ')" "$out"
out=$(glfw $GW --shell.script many.in 2>&1 | grep -- '^--scene.title.text' | awk '{print $2}' | tr '\n' ' ')
check "GLFW, 200 set/get pairs in a script : no race" "$(seq 1 200 | tr '\n' ' ')" "$out"
out=$(egl --field[0].path $Z --shell.on < many.in 2>&1 | grep -- '^--scene.title.text' | awk '{print $2}' | tr '\n' ' ')
check "EGL, 200 set/get pairs : no race" "$(seq 1 200 | tr '\n' ' ')" "$out"
out=$(pyx "g.start ('--render.backend', 'glfw', '--field[0].path', '$Z', '--render.width', '200', '--render.height', '200')
n = 0
for i in range (1, 201):
  g.set ('--scene.title.text', str (i))
  n += g.get ('--scene.title.text') == ['--scene.title.text', str (i)]
print ('pairs', n)
g.clone ()
# WindowSet is a set of pointers : the order of the list is not fixed
print ('windows', sorted (g.window ()))
# json : decoded, one array per prefix (KD2)
print ('json', g.json ('--grid.on')[0][0][0:2] == ['--grid.on', 'BOOLEAN'])
try:
  g.window ('5')
except RuntimeError as e:
  print ('error:', e)
g.stop ()
print ('stopped')")
check "Python GLFW : 200 set/get pairs, clone, json, error raised, stop" \
      "pairs 200 windows ['0', '1'] json True error: window: no window 5 stopped status 0" \
      "$(echo "$out" | tr '\n' ' ' | sed 's/ $//')"
out=$(env DISPLAY=$XD timeout ${TMO:-60} perl -I$PLDIR/blib/lib -I$PLDIR/blib/arch -MglGrib::shell -e "'glGrib::shell'->start ('--render.backend', 'glfw', '--field[0].path', '$Z');
my \$n = 0;
for my \$i (1 .. 100)
  {
    'glGrib::shell'->set ('--scene.title.text', \$i);
    my @g = 'glGrib::shell'->get ('--scene.title.text');
    \$n++ if (\$g[1] eq \$i);
  }
print qq(pairs \$n\n);
eval { 'glGrib::shell'->window ('5') }; print 'error: ', (\$@ =~ m/^(window: no window 5)/), qq(\n);
'glGrib::shell'->stop ();" 2>&1 | grep -v libEGL; echo "status ${PIPESTATUS[0]}")
check "Perl GLFW : 100 set/get pairs, error raised, stop" "pairs 100 error: window: no window 5 status 0" "$(echo "$out" | tr '\n' ' ' | sed 's/ $//')"
check "no wait of HP6, no shell lock in the frames" "0 0" "$(grep -c waitPasses $G/src/glGrib/*.cc $G/include/glGrib/*.h | awk -F: '{s+=$2} END {print s}') $(grep -c 'shell->lock' $G/src/glGrib/Window.cc)"
check "GLFW : the queue wakes up the main loop (glfwPostEmptyEvent)" 1 "$(grep -c glfwPostEmptyEvent $G/src/glGrib/BackendGLFW.cc)"

cd $G
rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
