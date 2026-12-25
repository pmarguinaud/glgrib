#!/bin/bash
# Check the fixes K1-K6 of FIXES.md: runs the scenarios of tkdrive.pl (run.sh) and
# greps their logs, and calls glGrib::glfw directly for the result of set.
# Run from the top of the source tree after the build (make, then make in src/perl5/glfw):
#   share/doc/perltk/tools/check.sh OUTDIR
# Environment (passed to run.sh):
#   TKLIB, GLFWDIR                   other Tk modules / glGrib::glfw (e.g. those of perltk-report,
#                                    built against the library of this tree, to see the checks fail)
#   PF_TREE, PF_GLFWDIR              a tree and a glGrib::glfw of palette-fixes (option type
#                                    FORMAT) for K3; K3 is skipped without them
#   DISPLAY_TK                       Xvfb display (default :367, started by run.sh if absent)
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

echo "$fail failure(s)"
exit $fail
