#!/bin/bash
# Smoke test of the Perl and Python bindings (glGrib::glfw, glGrib.glfw),
# offscreen with the EGL backend: start with a field, take a snapshot,
# change an option, take a second snapshot.
# Usage: scripts/tests/bindings.sh [WORK]  (in a built source tree)
# Prints one line per binding (ok / FAIL) and exits with the number of
# failures. The images go to WORK (default: a directory under $TMPDIR).

G=$(cd $(dirname $0)/../.. && pwd)
W=${1:-$(mktemp -d ${TMPDIR:-/tmp}/glgrib-bindings.XXXXXX)}
mkdir -p $W
export LD_LIBRARY_PATH=$G/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=${MESA_SHADER_CACHE_DISABLE:-true}

opts="'--landscape.on', '--field[0].path', '$G/share/glgrib/testdata/t49/Z.grb', '--field[0].scale', '1.01', '--render.offscreen.on', '--render.backend', 'egl'"

fail=0

check ()
{
  local what=$1 dir=$2 status=$3
  if [ $status -eq 0 ] && [ -f $dir/snapshot_0000.png ] && [ -f $dir/snapshot_0001.png ] \
     && ! cmp -s $dir/snapshot_0000.png $dir/snapshot_0001.png \
     && ! grep -q "Cannot load field" $dir/log
    then
      echo "ok   $what"
    else
      echo "FAIL $what (status $status, see $dir)"
      fail=$((fail + 1))
    fi
}

mkdir -p $W/perl
(cd $W/perl && rm -f snapshot_*.png && timeout 120 perl -I$G/src/perl5/glfw/blib/lib -I$G/src/perl5/glfw/blib/arch -e "
use glGrib::glfw;
'glGrib::glfw'->start ($opts);
'glGrib::glfw'->snapshot ();
'glGrib::glfw'->set ('--grid.on');
'glGrib::glfw'->snapshot ();
'glGrib::glfw'->stop ();
" > log 2>&1)
check "Perl glGrib::glfw" $W/perl $?

py=$(ls -d $G/src/python3/glfw/build/lib.* 2> /dev/null | head -1)
mkdir -p $W/python
(cd $W/python && rm -f snapshot_*.png && PYTHONPATH=$py timeout 120 python3 -c "
import glGrib.glfw as g
g.start ($opts)
g.snapshot ()
g.set ('--grid.on')
g.snapshot ()
g.stop ()
" > log 2>&1)
check "Python glGrib.glfw" $W/python $?

exit $fail
