#!/bin/bash
# Check the fixes K1-K6 of FIXES.md and the main window of KD1.md: runs the scenarios of
# tkdrive.pl (run.sh) and greps their logs, and calls glGrib::glfw directly for the result of set;
# KD2 : kd2.pl and kd2.py check glGrib::shell, glGrib.shell and the aliases.
# Run from the top of the source tree after the build (make, then make in src/perl5/glfw):
#   share/doc/perltk/tools/check.sh OUTDIR
# Environment (passed to run.sh):
#   TKLIB, GLFWDIR                   other Tk modules / glGrib::glfw (e.g. those of perltk-report,
#                                    built against the library of this tree, to see the checks fail)
#   PF_TREE, PF_GLFWDIR              a tree and a glGrib::glfw of palette-fixes (option type
#                                    FORMAT) for K3; K3 is skipped without them
#   DISPLAY_TK                       Xvfb display (default :367, started by run.sh if absent)
#   DISPLAY_TK2                      a second Xvfb display for KD1 on a small screen (default :368,
#                                    started by run.sh at 1024x768 if absent)
# Exit status: number of failures

set -u

G=$(pwd)
T=$G/share/doc/perltk/tools
D=$G/share/glgrib/testdata
O=$1
GLFWDIR=${GLFWDIR:-$G/src/perl5/glfw}
mkdir -p $O

fail=0

ok ()
{
  echo "ok     $1"
}

ko ()
{
  echo "FAILED $1"
  fail=$((fail+1))
}

# has WHAT SCENARIO TEXT : the log of the scenario has a line containing TEXT
has ()
{
  local what=$1 s=$2 text=$3
  if grep -qF -- "$text" $O/$s/log.txt 2> /dev/null
  then
    ok "$what"
  else
    ko "$what : no '$text' in $O/$s/log.txt"
  fi
}

# clean WHAT SCENARIO : exit status 0, no Perl error in a step or a Tk callback, none on stderr
clean ()
{
  local what=$1 s=$2
  local st=$(sed -n 's/^status \([0-9]*\),.*/\1/p' $O/$s/status.txt)
  local n=$(grep -c 'STEP ERROR\|TK ERROR' $O/$s/log.txt)
  local e=$(grep -v '^tkdrive: \|^Failed to parse options' $O/$s/stderr.txt | grep -c ' line [0-9]\|decode_json\|Usage:')
  if [ "$st" == "0" ] && [ "$n" == "0" ] && [ "$e" == "0" ]
  then
    ok "$what"
  else
    ko "$what : status '$st', $n errors in the log, $e Perl errors on stderr ($O/$s)"
  fi
}

run ()
{
  local s=$1; shift
  DISPLAY_TK=${DISPLAY_TK:-:367} $T/run.sh $O/$s "$@" > /dev/null
}

Z="--field[0].path $D/t1798/Z.grb"

for s in field values lists errors pickers
do
  run $s $s $Z
done

# K1 : the Field panel with its tabs, PARTICLE and VERTICAL
has 'K1 field[0] panel of class Tk::glGribField' field 'class Tk::glGribField'
has 'K1 field types with PARTICLE and VERTICAL' field 'types: SCALAR VECTOR CONTOUR STREAM ISOFILL PARTICLE VERTICAL'
has 'K1 type PARTICLE enables its tab only' field 'tabs: general=normal scalar=disabled vector=disabled contour=disabled stream=disabled isofill=disabled particle=normal vertical=disabled'
has 'K1 type VERTICAL enables its tab only' field 'tabs: general=normal scalar=disabled vector=disabled contour=disabled stream=disabled isofill=disabled particle=disabled vertical=normal'
clean 'K1 field scenario without error' field

# K2 : lists set by the GUI
has 'K2 contour levels set by the GUI applied' values 'get: --field[0].type CONTOUR | --field[0].contour.levels 0 500 1000 2000 3000 4000'
has 'K2 field[1].path set by the GUI applied' values "get: --field[1].path $D/t1798/SURFNEBUL.TOTALE.grb"
has 'K2 list changed elsewhere, then Reload' lists 'widget after Reload: [0|1000|2000|4000|8000]'
has 'K2 next Apply not refused' lists 'get: --field[0].palette.name Greens | --field[0].palette.values 0 1000 2000 4000 8000'
clean 'K2 values scenario without error' values
clean 'K2 lists scenario without error' lists

# K3 : type FORMAT of palette-fixes
if [ -n "${PF_TREE:-}" ] && [ -n "${PF_GLFWDIR:-}" ]
then
  TREE=$PF_TREE GLFWDIR=$PF_GLFWDIR TKLIB=${TKLIB:-$G/src/glGribTk/lib} run format format
  has 'K3 colorbar.format (FORMAT) gets a string entry' format 'colorbar.format widget: Tk::glGribSTRING'
  has 'K3 colour bar on and format applied' format 'get: --colorbar.on --colorbar.format %.1f'
  clean 'K3 format scenario without error' format
else
  echo "skip   K3 (PF_TREE and PF_GLFWDIR not set)"
fi

# K4 : refused values; the binding first, offscreen
r=$(cd $O && GLGRIB_PREFIX=$G MESA_SHADER_CACHE_DISABLE=true perl -I$GLFWDIR/blib/lib -I$GLFWDIR/blib/arch -e '
use glGrib::glfw;
q(glGrib::glfw)->start ("--render.offscreen.on");
my @bad = q(glGrib::glfw)->set ("--view.fov", "abc");
my @good = q(glGrib::glfw)->set ("--view.fov", "12");
q(glGrib::glfw)->set ("--view.fov", "x");
my @get = q(glGrib::glfw)->get ("--view.fov");
print scalar (@bad), "|$bad[0]|", scalar (@good), "|@get\n";
q(glGrib::glfw)->stop ();' 2> /dev/null)
if [ "$r" == "1|Option --view.fov : \`abc' is not a valid ANGLE (not a number, or out of the range of floats)|0|--view.fov 12" ]
then
  ok 'K4 set returns the error when refused, nothing when accepted'
else
  ko "K4 set returns the error when refused, nothing when accepted : got '$r'"
fi
has 'K4 dialog for a wrong angle' errors "DIALOG: glgrib refused the options, nothing was changed: Option --view.fov : \`abc' is not a valid ANGLE"
has 'K4 widget back to the value of glgrib' errors 'get --view.fov: --view.fov 20 widget: 20'
has 'K4 dialog for a wrong integer with a good change' errors "DIALOG: glgrib refused the options, nothing was changed: Option --grid.resolution : \`x' is not a valid INTEGER"
has 'K4 nothing changed, widgets consistent' errors 'get: --grid.off --grid.resolution 9 widgets: 0 9'
has 'K4 dialog for an unknown palette' errors "DIALOG: glgrib refused the options, nothing was changed: Option --field[0].palette.name : \`nopalette'"
has 'K4 dialog for a wrong option in the Text window' errors 'DIALOG: glgrib refused the options, nothing was changed: Unknown option --grid.nosuch'

# K5 : closed glgrib window
has 'K5 dialog when the glgrib window is closed' errors 'DIALOG: The glgrib window was closed. [Restart Quit] -> Restart'
has 'K5 Restart: grid on applied to the new window' errors 'get: --grid.on'
has 'K5 closed again: Quit' errors 'DIALOG: The glgrib window was closed. [Restart Quit] -> Quit'
has 'K5 Quit exits with status 0' errors 'exit 0'
clean 'K5 errors scenario without Perl error' errors

# K6 : alpha
has 'K6 transparent colour kept by the picker' pickers 'background widget (was #00000000): #00000000'
has 'K6 alpha set with the A slider' pickers 'colour widget with alpha 128: #ffff0080'
has 'K6 alpha applied' pickers 'get: --grid.color #ffff0080'
has 'K6 button shows an upper case colour' pickers 'button of #00FF00FF: #00ff00'
clean 'K6 pickers scenario without error' pickers

# The other scenarios of the report
for s in panels clicks quit wmclose
do
  run $s $s $Z
done
has 'panels: 38 panels opened' panels 'apply without change diff'
clean 'panels scenario without error' panels
has 'clicks: grid on by real clicks' clicks 'get --grid.on: --grid.on'
clean 'clicks scenario without error' clicks
clean 'quit scenario without error' quit
clean 'wmclose scenario without error' wmclose

# KD1 : the main window and the panels, on a large and a small screen
W="--render.position.x 330 --render.position.y 0 --render.width 600 --render.height 600"
run kd1 kd1 $Z $W
DISPLAY_TK=${DISPLAY_TK2:-:368} SCREEN=1024x768 run kd1_small kd1 $Z $W

# lt WHAT SCENARIO PATTERN [BOUND] : the line of the log matching PATTERN (sed) has \1 < \2,
# or \1 < BOUND
lt ()
{
  local what=$1 s=$2 pat=$3 bound=${4:-}
  local v
  if [ -n "$bound" ]
  then
    v="$(sed -n "s/$pat/\1/p" $O/$s/log.txt | head -1) $bound"
  else
    v=$(sed -n "s/$pat/\1 \2/p" $O/$s/log.txt | head -1)
  fi
  if [ -n "${v% *}" ] && awk -v a="${v% *}" -v b="${v#* }" 'BEGIN { exit ! (a + 0 < b + 0) }'
  then
    ok "$what ($v)"
  else
    ko "$what : got '$v' in $O/$s/log.txt"
  fi
}

for s in kd1 kd1_small
do
  lt "KD1 $s main window under 600 pixels high" $s '^main window size: [0-9]*x\([0-9]*\), screen.*$' 600
  lt "KD1 $s field panel within the screen" $s '^field\[0\] panel height: \([0-9]*\), screen \([0-9]*\)$'
  clean "KD1 $s scenario without error" $s
done
has 'KD1 20 buttons in the main window instead of 40' kd1 'main buttons visible: 20'
has 'KD1 groups of panels' kd1 'groups: glgrib window | Data | View | Map layers | Decorations'
has 'KD1 every block reachable' kd1 'reachable blocks: 38 of 38'
has 'KD1 advanced panels hidden at start' kd1 'advanced mapped: 0'
has 'KD1 advanced panels shown by the toggle' kd1 'advanced mapped after toggle: 1, buttons visible: 24'
has 'KD1 render panel opened from the advanced group' kd1 'render panel open'
has 'KD1 advanced panels hidden again' kd1 'advanced mapped after second toggle: 0'
has 'KD1 index selector: field 1, no file' kd1 'field index after up: 1, file label: (empty)'
has 'KD1 index selector: Open opens field[1]' kd1 'panel field[1] open'
has 'KD1 index selector: file shown after Apply' kd1 'field file label after Apply: SURFNEBUL.TOTALE.grb'
has 'KD1 index selector: back to field 0' kd1 'field index after down: 0, file label: Z.grb'
has 'KD1 search typed: palette name' kd1 "search 'palette name': 3 results; field[i].palette.name geopoints[i].points.palette.name cities.points.palette.name"
has 'KD1 search result opens the panel at the option' kd1 'status: --field[0].palette.name; widget viewable: 1'
has 'KD1 search: option of another field type' kd1 'status: --field[0].contour.levels is used when --field[0].type is CONTOUR'
has 'KD1 search: option of a block switched off' kd1 "status: --grid.color is in a block switched off"
has 'KD1 search: option shown once its block is on' kd1 'status: --grid.color'
has 'KD1 search: nothing found' kd1 'status: No option found'
has 'KD1 search: results hidden when the box is cleared' kd1 'results mapped after clear: 0'
lt 'KD1 mouse wheel scrolls a panel' kd1 '^wheel down: yview \([0-9.]*\) -> \([0-9.]*\)$'
has 'KD1 option name as tooltip' kd1 'tooltip of the palette name label: --field[0].palette.name'
has 'KD1 Clone opens window 1 and selects it' kd1 'title: glgrib-tk (window #1)'
has 'KD1 panels act on the copy' kd1 'get in the copy: --field[0].palette.name Reds'
has 'KD1 the first window is unchanged' kd1 'get in window 0: --field[0].palette.name topo'

# KD1 : the groups of the main window come from glgrib (INCLUDE_G in Options.h, JSON), not from the GUI
json=$(env -u DISPLAY GLGRIB_PREFIX=$G $G/bin/glgrib --json 2> /dev/null)
for e in '["--coast","BLOCK","Coastlines","","Map layers"]' '["--field[3]","BLOCK","Field","","Data"]' \
         '["--review","BLOCK","Review mode: the fields of a file one after the other","","Advanced"]'
do
  if echo "$json" | grep -qF -- "$e"
  then
    ok "KD1 group in the JSON: $e"
  else
    ko "KD1 group in the JSON: no $e"
  fi
done
if echo "$json" | grep -qF '["--coast.on","BOOLEAN","Display coastlines",false]'
then
  ok 'KD1 options keep four elements in the JSON'
else
  ko 'KD1 options keep four elements in the JSON: --coast.on changed'
fi
if grep -qE "qw \((coast|field|render)" $G/src/glGribTk/lib/Tk/glGribMainWindow.pm
then
  ko 'KD1 no list of blocks in glGribMainWindow.pm'
else
  ok 'KD1 no list of blocks in glGribMainWindow.pm'
fi

# KD2 : glGrib::shell and glGrib.shell, and the aliases glGrib::glfw and glGrib.glfw (kd2.pl, kd2.py),
# offscreen; Python : the module built by src/python3/glfw/makefile (PYDIR to give another one)
kd2 ()
{
  local out=$1; shift
  (cd $O && env -u DISPLAY GLGRIB_PREFIX=$G LD_LIBRARY_PATH=$G/lib MESA_SHADER_CACHE_DISABLE=true timeout 120 "$@" > $out.txt 2> $out.err)
  if ! grep -q '^ok \|^FAILED ' $out.txt
  then
    ko "KD2 $(basename $out) : no result ($out.err)"
  fi
  cat $out.txt
  fail=$((fail+$(grep -c '^FAILED ' $out.txt)))
}
kd2 $O/kd2_perl perl -I$GLFWDIR/blib/lib -I$GLFWDIR/blib/arch $T/kd2.pl
PYDIR=${PYDIR:-$(ls -d $G/src/python3/glfw/build/lib.* 2> /dev/null | head -1)}
if [ -n "$PYDIR" ] && ls $PYDIR/glGrib/_shell*.so > /dev/null 2>&1
then
  kd2 $O/kd2_python python3 -I $T/kd2.py $PYDIR
else
  echo "skip   KD2 Python (no glGrib._shell built in src/python3/glfw/build: make in src/python3/glfw)"
fi
if grep -q "glGrib::glfw" $G/src/glGribTk/lib/Tk/*.pm $G/src/glGribTk/bin/glgrib-tk
then
  ko 'KD2 the GUI uses glGrib::shell only'
else
  ok 'KD2 the GUI uses glGrib::shell only'
fi

# KD3 (a), KP6 : the MakeMaker build of glGrib::shell rebuilds shell.o when a header of glgrib
# changes; in a copy of include/ and src/perl5/glfw under OUTDIR (the tree is not touched)
K=$O/kp6
\rm -rf $K
mkdir -p $K/src/perl5
cp -r $G/include $K/include
ln -s $G/lib $K/lib
(cd $G/src/perl5/glfw && git ls-files) | (cd $G/src/perl5/glfw && tar cf - -T -) | (mkdir -p $K/src/perl5/glfw && cd $K/src/perl5/glfw && tar xf -)
if (cd $K/src/perl5/glfw && make > $K/build1.log 2>&1)
then
  n0=$(cd $K/src/perl5/glfw && make -n -f Makefile | grep -c ' shell\.c$')
  touch $K/include/glGrib/Shell.h
  n1=$(cd $K/src/perl5/glfw && make -n -f Makefile | grep -c ' shell\.c$')
  if [ "$n0" == "0" ] && [ "$n1" != "0" ]
  then
    ok 'KP6 a changed header of glgrib rebuilds shell.o (MakeMaker)'
  else
    ko "KP6 a changed header of glgrib rebuilds shell.o (MakeMaker) : compilations before/after touch: $n0/$n1 ($K)"
  fi
else
  ko "KP6 MakeMaker build of a copy of src/perl5/glfw ($K/build1.log)"
fi
if grep -q 'GLGRIB_PREFIX} ||=' $G/src/glGribTk/bin/glgrib-tk
then
  ko 'KP6 glgrib-tk does not set GLGRIB_PREFIX'
else
  ok 'KP6 glgrib-tk does not set GLGRIB_PREFIX'
fi
m=$(cd $G/src/glGribTk && for f in bin/* lib/Tk/*.pm; do grep -qx "$f" MANIFEST || echo $f; done)
if [ -z "$m" ]
then
  ok 'KP6 MANIFEST of glGribTk complete'
else
  ko "KP6 MANIFEST of glGribTk complete : missing $m"
fi
m=$(cd $G/src/perl5/glfw && git ls-files | grep -vx 'makefile' | while read f; do grep -qx "$f" MANIFEST || echo $f; done)
if [ -z "$m" ]
then
  ok 'KP6 MANIFEST of glGrib::shell complete'
else
  ko "KP6 MANIFEST of glGrib::shell complete : missing $m"
fi

echo "$fail failure(s)"
exit $fail
