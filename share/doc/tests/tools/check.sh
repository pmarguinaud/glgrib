#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the built source tree : share/doc/tests/tools/check.sh
# Nothing is written in the tree : the tests run in a scratch directory with
# links to share/ and scripts/.
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/tests/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-tests-check.$$
mkdir -p $W/run
cd $W/run
ln -sfn $G/share share
ln -sfn $G/scripts scripts

export MESA_SHADER_CACHE_DISABLE=true
export LD_LIBRARY_PATH=$G/lib
E=$G/bin/glgrib-egl
export GLGRIB_BIN=$E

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

# Run one test of runtest.pl; print its exit status
rt ()
{
  local t=$1
  shift
  env "$@" NAME=$t AUTO=1 NOMOVIE=1 perl scripts/runtest.pl < /dev/null > $W/$t.log 2>&1
  echo $?
}

ae ()
{
  compare -metric AE "$1" "$2" null: 2>&1
}

frames ()
{
  ls $1 2> /dev/null | grep -c '^TEST_.*\.png$'
}

echo "## T1 : mpihalo and streammotion are reproducible"
rt mpihalo > /dev/null; rm -rf $W/halo1; mv test.run/mpihalo $W/halo1
rt mpihalo > /dev/null
n=0
for f in $W/halo1/TEST_*.png
  do
    [ "$(ae $f test.run/mpihalo/$(basename $f))" == 0 ] || n=$((n+1))
  done
check "mpihalo : 10 frames, identical in two runs"  "10 0"  "$(frames test.run/mpihalo) $n"
check "mpihalo : seeded in runtest.pl"              1       "$(grep -c 'srand (1)' $G/scripts/runtest.pl)"

# Without multisampling, the only remaining noise (decision TP9, TP12)
S="--field[0].stream.motion.on --field[0].path $D/advection_850.grib%shortName=\"u\" $D/advection_850.grib%shortName=\"v\"
   --field[0].type STREAM --view.lon -10.364 --view.lat 46.8244 --view.fov 5.3 --render.antialiasing.off
   --render.offscreen.on --render.offscreen.frames 3"
for i in 1 2
  do
    mkdir -p $W/stream$i
    (cd $W/stream$i && $E $S --render.offscreen.format S_%N.png > /dev/null 2>&1)
  done
check "streammotion : identical frames in two runs (MSAA off)"  "0 0"  "$(ae $W/stream1/S_0000.png $W/stream2/S_0000.png) $(ae $W/stream1/S_0002.png $W/stream2/S_0002.png)"
check "streammotion : the lines move from frame to frame"       yes    "$([ "$(ae $W/stream1/S_0000.png $W/stream1/S_0002.png)" -gt 1000 ] && echo yes)"
mkdir -p $W/stream3
(cd $W/stream3 && $E $S --field[0].stream.motion.fps 50 --render.offscreen.format S_%N.png > /dev/null 2>&1)
check "streammotion : --field[0].stream.motion.fps 50 is twice slower"  0  "$(ae $W/stream1/S_0001.png $W/stream3/S_0002.png)"

echo "## T5 : silent failures"
check "missing field file : the test fails"   1  "$(rt bw GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--field[0].path\ share/glgrib/testdata/nonexist.grb)"
check "missing field file : the reason"       1  "$(grep -c '^Test bw failed: Cannot load field' $W/bw.log)"
check "bad GRIB selector : the test fails"    1  "$(rt bw GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--field[0].path\ share/glgrib/testdata/t49/Z.grb%shortName=nosuch)"
check "no image written : the test fails"     "1 1"  "$(rt bw GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--render.offscreen.format\ X_%N.png) $(grep -c 'wrote no image' $W/bw.log)"
check "shell_batch : passes, one image"       "0 1"  "$(rt shell_batch) $(frames test.run/shell_batch)"
check "shell : the script runs, 2 images"     "0 2"  "$(rt shell) $(frames test.run/shell)"
check "shell : the set command changes the image"  yes  "$([ "$(ae test.run/shell/TEST_0000.png test.run/shell/TEST_0001.png)" -gt 1000 ] && echo yes)"
check "fatal_missing : expected failure, passes"  "0 1"  "$(rt fatal_missing) $(grep -c 'failed as expected' $W/fatal_missing.log)"

echo "## T8 : runtest.pl"
check "HELP=1 : exit status 0"              0  "$(HELP=1 perl scripts/runtest.pl > $W/help 2>&1; echo $?)"
check "HELP=1 : palette_values after --values 0"  1  "$(grep -A8 '^\* palette_values$' $W/help | grep -c -- '--min 0 --max 46')"
check "unknown test : exit status 1, named"  "1 1"  "$(rt nosuch) $(grep -c 'Failed tests: nosuch' $W/nosuch.log)"
touch TEST_0000.png TEST_0007.png
check "the test runs in test.run/<name>, frames numbered from 0"  "0 1"  "$(rt bw) $(ls test.run/bw | grep '^TEST_' | tr '\n' ' ' | grep -c '^TEST_0000.png $')"
check "files of the current directory kept"  "TEST_0000.png TEST_0007.png"  "$(ls TEST_*.png | tr '\n' ' ' | sed 's/ $//')"
rm -f TEST_0000.png TEST_0007.png
check "no link left in test.run/bw"          0  "$(find test.run/bw -type l | wc -l)"
# A private database that glgrib cannot read : used by a direct run, not by the tests
mkdir -p $W/home/.glGribrc
echo "not a database" > $W/home/.glGribrc/glGrib.db
mkdir -p $W/direct
check "glgrib reads \$HOME/.glGribrc"        1  "$(cd $W/direct && HOME=$W/home $E --field[0].path $D/t49/Z.grb --render.offscreen.on --render.offscreen.format D.png 2>&1 | grep -c 'Cannot load field : file is not a database')"
mv test.run/bw $W/bw1
check "the tests ignore \$HOME/.glGribrc"     "0 0"  "$(rt bw HOME=$W/home) $(ae $W/bw1/TEST_0000.png test.run/bw/TEST_0000.png)"
check "debug : checks the GL information printed"  "0 1"  "$(rt debug) $(grep -c '^GL_RENDERER' $W/debug.log)"

echo "## T9 : generated pages"
mkdir -p $W/readme/share/doc/glgrib
ln -sfn $G/share/doc/glgrib/samples $W/readme/share/doc/glgrib/samples
\cp -f $G/share/doc/glgrib/gpus.md $W/readme/share/doc/glgrib/
check "README=1 : exit status 0"  0  "$(cd $W/readme && README=1 perl $G/scripts/runtest.pl > /dev/null 2>&1; echo $?)"
\cp -f $W/readme/share/doc/glgrib/MPI.md $W/MPI.1
(cd $W/readme && README=1 perl $G/scripts/runtest.pl > /dev/null 2>&1)
check "MPI.md : the same at each generation"   same  "$(cmp -s $W/MPI.1 $W/readme/share/doc/glgrib/MPI.md && echo same)"
check "README.md : GPU lines kept (A100, GH200)"  2  "$(grep -c -E 'A100|GH200' $W/readme/README.md)"
check "POINTS.md : gauss_greenwich"            1  "$(grep -c '^## .* -- gauss_greenwich$' $W/readme/share/doc/glgrib/POINTS.md)"
n=0
for f in README.md $(cd $W/readme && ls share/doc/glgrib/*.md | grep -v gpus.md)
  do
    cmp -s $W/readme/$f $G/$f || { n=$((n+1)); echo "  differs: $f"; }
  done
check "tracked pages = generated pages"        0  "$n"

echo "## T11 : new tests"
for t in polar_south rotate_earth t1198_4f offscreen_format
  do
    check "$t passes"  0  "$(rt $t)"
  done
check "rotate_earth : 2 different frames"  "2 yes"  "$(frames test.run/rotate_earth) $([ "$(ae test.run/rotate_earth/TEST_0000.png test.run/rotate_earth/TEST_0001.png)" -gt 1000 ] && echo yes)"
check "offscreen_format : %F and %D in the name, colons removed"  TEST_0000_SURFNEBUL.TOTALE_20190103_120000.png  "$(ls test.run/offscreen_format)"
check "offscreen_format : a name without the date fails"  "1 1"  "$(rt offscreen_format GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--render.offscreen.format\ TEST_%N_%F.png) $(grep -c 'unexpected image names TEST_0000_SURFNEBUL.TOTALE.png' $W/offscreen_format.log)"
check "review : passes, 2 different frames"  "0 2 yes"  "$(rt review) $(frames test.run/review) $([ "$(ae test.run/review/TEST_0000.png test.run/review/TEST_0001.png)" -gt 1000 ] && echo yes)"
check "arrowkey : passes"  0  "$(rt arrowkey)"
mv test.run/arrowkey $W/arrowkey1
rt arrowkey GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--arrowkey.off > /dev/null
check "arrowkey : the reference arrow is drawn"  yes  "$([ "$(ae $W/arrowkey1/TEST_0000.png test.run/arrowkey/TEST_0000.png)" -gt 100 ] && echo yes)"
# The GLFW window on an X display (Xvfb started if needed), default :357
check "GLFW window and offscreen backend (scripts/tests/window.sh)"  0  "$(bash $G/scripts/tests/window.sh ${WINDOW_DISPLAY:-:357} $W/window > $W/window.log 2>&1; echo $?)"
check "Perl and Python bindings"  0  "$(bash $G/scripts/tests/bindings.sh $W/bindings > $W/bindings.log 2>&1; echo $?)"

echo "## T12 : merge tools"
for d in base new
  do
    mkdir -p $W/m/$d/size $W/m/$d/lost
  done
convert -size 100x100 xc:white $W/m/base/size/TEST_0000.png
convert -size 120x100 xc:white $W/m/new/size/TEST_0000.png
\cp -f $W/m/base/size/TEST_0000.png $W/m/base/lost/
perl $G/scripts/tests/mkreport.pl --base $W/m/base --new $W/m/new --out $W/m/out > /dev/null 2>&1
check "mkreport.pl : size change counted as a full frame"  1  "$(grep -c 'texttt{size}} &  & 1/1 & 12000 &' $W/m/out/merge.tex)"
check "mkreport.pl : lost frames counted"                  1  "$(grep -c 'texttt{lost}} &  & 1/1 & 10000 &' $W/m/out/merge.tex)"
echo bw > $W/list
bash $G/scripts/tests/renderall.sh $W/run $E $G/lib $W/r $W/list > /dev/null 2>&1
check "renderall.sh : run times in TIMES"   1  "$(grep -c '^bw [0-9.]*$' $W/r/TIMES)"
check "renderall.sh : keeps Cannot load field"  1  "$(grep -c 'Cannot load field' $G/scripts/tests/renderall.sh)"

echo "## X4, TP9 : check mode"
rm -rf test.run/bw
rt bw > /dev/null; mv test.run/bw $W/bwmsaa
check "CHECK=1 : MSAA off (options of the PNG)"   "0 1"  "$(rt bw CHECK=1) $(identify -verbose test.run/bw/TEST_0000.png | grep -c 'Options:.*--render.antialiasing.off')"
check "AUTO=1 : MSAA on (options of the PNG)"     0  "$(identify -verbose $W/bwmsaa/TEST_0000.png | grep -c 'antialiasing')"
mkdir -p $W/direct2
(cd $W/run && $E --landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --render.offscreen.on --render.antialiasing.off --render.offscreen.format $W/direct2/D.png > /dev/null 2>&1)
check "CHECK=1 frame = glgrib --render.antialiasing.off"  0  "$(ae $W/direct2/D.png test.run/bw/TEST_0000.png)"
check "CHECK=1 frame differs from the MSAA frame"  yes  "$([ "$(ae $W/bwmsaa/TEST_0000.png test.run/bw/TEST_0000.png)" -gt 100 ] && echo yes)"
check "HELP=1 : CHECK, BASE, SAVE documented"  3  "$(grep -c -E '^  (CHECK=1|BASE=<dir>|SAVE=<dir>) ' $W/help)"
for t in bw rotate_earth citylight stream_lambert palette_values
  do
    rt $t CHECK=1 SAVE=$W/cb > /dev/null
  done
check "SAVE : baseline frames copied"  "1 2 1"  "$(frames $W/cb/bw) $(frames $W/cb/rotate_earth) $(frames $W/cb/palette_values)"
for t in bw rotate_earth citylight stream_lambert palette_values
  do
    check "$t : identical build, check passes"  0  "$(rt $t CHECK=1 BASE=$W/cb)"
  done
\cp -f $W/cb/rotate_earth/TEST_0001.png $W/cb1.png
convert $W/cb1.png -fill red -draw 'point 10,10' $W/cb/rotate_earth/TEST_0001.png
check "altered baseline frame : exit status 1"  1  "$(rt rotate_earth CHECK=1 BASE=$W/cb)"
check "altered baseline frame : named"  "1 1"  "$(grep -c '^Test rotate_earth differs from the baseline: TEST_0001.png: AE 1$' $W/rotate_earth.log) $(grep -c '^Failed tests: rotate_earth$' $W/rotate_earth.log)"
check "altered baseline frame : the other frame is not reported"  0  "$(grep -c 'TEST_0000.png' $W/rotate_earth.log)"
convert $W/cb1.png -resize 799x800\! $W/cb/rotate_earth/TEST_0001.png
check "baseline frame of another size : reported"  "1 1"  "$(rt rotate_earth CHECK=1 BASE=$W/cb) $(grep -c '^Test rotate_earth differs from the baseline: TEST_0001.png: size 800x800, baseline 799x800$' $W/rotate_earth.log)"
\cp -f $W/cb1.png $W/cb/rotate_earth/TEST_0001.png
\cp -f $W/cb1.png $W/cb/rotate_earth/TEST_0002.png
check "frame missing from the render : reported"  "1 1"  "$(rt rotate_earth CHECK=1 BASE=$W/cb) $(grep -c '^Test rotate_earth differs from the baseline: TEST_0002.png: missing' $W/rotate_earth.log)"
rm -f $W/cb/rotate_earth/TEST_0002.png $W/cb/rotate_earth/TEST_0001.png
check "frame missing from the baseline : reported"  "1 1"  "$(rt rotate_earth CHECK=1 BASE=$W/cb) $(grep -c '^Test rotate_earth differs from the baseline: TEST_0001.png: new' $W/rotate_earth.log)"
\cp -f $W/cb1.png $W/cb/rotate_earth/TEST_0001.png
check "no baseline : passes, reported"  "0 1"  "$(rt polar_south CHECK=1 BASE=$W/cb) $(grep -c 'no baseline' $W/polar_south.log)"
printf "bw\nrotate_earth\n" > $W/list2
check "renderall.sh CHECK=1 BASE : identical, exit status 0"  0  "$(CHECK=1 BASE=$W/cb bash $G/scripts/tests/renderall.sh $W/run $E $G/lib $W/rc $W/list2 > $W/rc.log 2>&1; echo $?)"
convert $W/cb1.png -fill red -draw 'point 10,10' $W/cb/rotate_earth/TEST_0001.png
check "renderall.sh CHECK=1 BASE : altered frame, exit status 1"  1  "$(CHECK=1 BASE=$W/cb bash $G/scripts/tests/renderall.sh $W/run $E $G/lib $W/rc $W/list2 > $W/rc.log 2>&1; echo $?)"
check "renderall.sh : DIFFERS, frames kept, not FAILED"  "rotate_earth: TEST_0001.png: AE 1 2 0"  "$(cat $W/rc/DIFFERS) $(frames $W/rc/rotate_earth) $(wc -l < $W/rc/FAILED)"
check "renderall.sh CHECK=1 : MSAA off"  1  "$(identify -verbose $W/rc/bw/TEST_0000.png | grep -c 'Options:.*--render.antialiasing.off')"

# Particles : the wind mask was a std::vector<bool> written by OpenMP threads (1 run in 15 differed)
check "FieldParticle.cc : no std::vector<bool> written in parallel"  0  "$(grep -c 'vector<bool> valid' $G/src/glGrib/FieldParticle.cc)"
rt particle_latlon CHECK=1 SAVE=$W/pb > /dev/null
n=0
for i in 1 2 3 4 5 6 7 8
  do
    [ "$(rt particle_latlon CHECK=1 BASE=$W/pb)" == 0 ] || n=$((n+1))
  done
check "particle_latlon : 8 runs identical to the first (check mode)"  0  "$n"

cd $G
rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
