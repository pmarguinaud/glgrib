#!/bin/bash
# Reproduce the findings of OPTIONS.md with master's glgrib.
# Run from the top of the source tree after the build : share/doc/options/tools/run.sh

set -u

G=$(pwd)
T=$G/share/doc/options/tools
W=${TMPDIR:-/tmp}/glgrib-options.$$
mkdir -p $W

export GLGRIB_PREFIX=$G

CXX="g++ -std=c++11 -O2 -I$G/include"
LIBS="-L$G/lib -lglGrib -Wl,-rpath,$G/lib"

$CXX $T/getopt.cc -o $W/getopt $LIBS
$CXX $T/count.cc -o $W/count $LIBS

section ()
{
  echo
  echo "### $*"
}

section "Option count and costs"
$W/count

section "O1 : invalid values are accepted"
$W/getopt --render.width --render.width abc --render.height 300
$W/getopt --field[0].palette.min --field[0].palette.min 1e3x
$W/getopt --coast.on --coast.on false
$W/getopt --coast.on,--render.width --coast.on yes --render.width 640 stray

section "O1 : comments in an option file"
printf -- '--render.width 640 # comment\n' > $W/inc.txt
$W/getopt --render.width "--{$W/inc.txt}" --coast.on

section "O2 : crashes and exceptions"
$W/getopt --render.width --x
$W/getopt --coast.lines.color --coast.lines.color 'red#ff'
$W/getopt --scene.light.date --scene.light.date 2026-12-24
$W/getopt --render.width --render.width 100 '}-'
echo "exit status $?"

section "O3 : values printed with 6 digits"
$W/getopt --view.lon --view.lon 12.3456789

section "O4 : names not checked"
$W/getopt --field[0].type --field[0].type SCALER
$W/getopt --field[0].scalar.pack.bits --field[0].scalar.pack.bits 12

section "O5 : user preferences come back after a shell set"
timeout 60 ./bin/glgrib-egl --field[0].path share/glgrib/testdata/t1198c2.2/N.grb \
  --render.offscreen.on --shell.on --shell.script $T/pref.cmd 2>&1 | tail -2

section "O6 : shell set without a setter"
timeout 60 ./bin/glgrib-egl --field[0].path share/glgrib/testdata/t1198c2.2/N.grb \
  --render.offscreen.on --shell.on --shell.script $T/notapplied.cmd 2>&1 | grep -A1 Warning

section "O3 : options in a snapshot"
timeout 60 ./bin/glgrib-egl --field[0].path share/glgrib/testdata/t1198c2.2/N.grb \
  --render.offscreen.on --render.offscreen.format $W/snap.png --scene.text.on \
  --scene.text.s "Hello world" --scene.text.x 0.1 --scene.text.y 0.5 --view.lon 12.3456789 > /dev/null 2>&1
python3 -I -c "
import sys
d = open (sys.argv[1], 'rb').read (); i = 8
while i < len (d):
  n = int.from_bytes (d[i:i+4], 'big')
  if d[i+4:i+8] == b'tEXt' and d[i+8:i+15] == b'Options':
    print (d[i+16:i+8+n].decode ())
  i += 12 + n" $W/snap.png

section "O7 : help"
./bin/glgrib --help-long | grep -o '^ --geopoints\[[0-9]\]' | sort | uniq -c
./bin/glgrib --help-long | grep -A1 '^ --field\[0\].palette.min '
./bin/glgrib --help > /dev/null; echo "glgrib --help : exit status $?"

\rm -rf $W
