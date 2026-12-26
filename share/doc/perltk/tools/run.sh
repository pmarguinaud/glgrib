#!/bin/bash
# Runs a scenario of tkdrive.pl with the tree given (default: this tree) on a private Xvfb.
#   run.sh OUTDIR SCENARIO [glgrib options]
# Environment: TREE (top of a built tree), GLFWDIR (glGrib::glfw build dir), TKLIB (Tk modules), DISPLAY_TK (default :367, started if absent,
# with the size SCREEN, default 1600x1200),
# HOME is set to OUTDIR/home so that the palette images of glgrib-tk do not go to ~/.glGribrc.
here=$(cd $(dirname $0) && pwd)
T=${TREE:-$(cd $here/../../../.. && pwd)}
out=$1; shift
scenario=$1; shift
mkdir -p $out/home
export DISPLAY=${DISPLAY_TK:-:367}
if ! xdpyinfo > /dev/null 2>&1
then
  Xvfb $DISPLAY -screen 0 ${SCREEN:-1600x1200}x24 > /dev/null 2>&1 &
  xvfb=$!
  sleep 1
fi
export GLGRIB_PREFIX=$T MESA_SHADER_CACHE_DISABLE=true HOME=$out/home
t0=$(date +%s.%N)
timeout 300 perl -I${GLFWDIR:-$T/src/perl5/glfw}/blib/lib -I${GLFWDIR:-$T/src/perl5/glfw}/blib/arch -I${TKLIB:-$T/src/glGribTk/lib} \
  $here/tkdrive.pl $out $scenario "$@" > $out/stdout.txt 2> $out/stderr.txt
status=$?
t1=$(date +%s.%N)
echo "status $status, $(echo "$t1 - $t0" | bc) s" | tee $out/status.txt
[ -n "$xvfb" ] && kill $xvfb
exit 0
