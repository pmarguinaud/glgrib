#!/bin/bash
  fi# Reproduce the findings of TESTS.md on master.
# Run from the top of a built source tree: share/doc/tests/tools/run.sh
# Nothing is written in the tree: the work goes to $WORK (default: a
# directory under $TMPDIR).
#   RENDERS="DIR1 DIR2" : two complete renders of master by renderall.sh
#                         (run-to-run noise, T1)
#   GPU=1               : also run the repeat experiments (about 10 minutes)

set -u

G=$(pwd)
T=$G/share/doc/tests/tools
W=${WORK:-${TMPDIR:-/tmp}/glgrib-tests.$$}
mkdir -p $W
export MESA_SHADER_CACHE_DISABLE=true
export LD_LIBRARY_PATH=$G/lib
E=$G/bin/glgrib-egl

section ()
{
  echo
  echo "### $*"
}

section "Tests declared in scripts/runtest.pl"
HELP=1 perl scripts/runtest.pl 2> /dev/null | sed -n 's/^\* //p' > $W/names
echo "$(wc -l < $W/names) tests"
perl -ne 'print "$1\n" if (m/^\s*\x27([A-Z]+)\x27\s*,\s*"/o)' scripts/runtest.pl | sort | uniq -c | awk '{printf "%s %s; ", $2, $1} END {print ""}'
echo "tests given by a Perl sub (several commands): $(grep -c '=> *sub' scripts/runtest.pl)"
echo "multi-frame tests (--render.offscreen.frames): $(grep -c 'offscreen.frames' scripts/runtest.pl)"
HELP=1 perl scripts/runtest.pl > /dev/null 2>&1; echo "HELP=1: exit status $?"

section "T8: HELP=1 stops at the first option equal to 0"
HELP=1 perl scripts/runtest.pl 2> /dev/null | grep -A7 '^\* palette_values$' | tail -2

section "References (share/doc/glgrib/samples)"
git ls-files share/doc/glgrib/samples | wc -l | sed 's/$/ tracked files/'
git ls-files share/doc/glgrib/samples | sed 's/.*\///;s/_[0-9]*\.png/_NNNN.png/' | sort | uniq -c
git ls-files share/doc/glgrib/samples | xargs du -cb | tail -1 | awk '{printf "%.1f MB in the working tree\n", $1 / 1e6}'
echo "tests without a reference: $(comm -23 <(sort $W/names) <(/bin/ls share/doc/glgrib/samples | sort) | tr '\n' ' ')"
echo -n "references with a GIF and no PNG (no frame can be compared): "
for d in share/doc/glgrib/samples/*
  do
    [ -f $d/TEST.gif ] && [ ! -f $d/TEST_0000.png ] && echo -n "$(basename $d) "
  done
echo
echo "ignored by: $(git check-ignore --no-index -v share/doc/glgrib/samples/bw/TEST_0000.png)"

section "T4: weight of the references in the history"
git rev-list --objects HEAD -- share/doc/glgrib/samples \
  | git cat-file --batch-check='%(objecttype) %(objectname) %(objectsize) %(objectsize:disk) %(rest)' \
  | awk '$1 == "blob" {n++; s += $3; d += $4} END {printf "%d blobs, %.0f MB, %.0f MB on disk\n", n, s / 1e6, d / 1e6}'
echo "commits touching the references: $(git log --oneline -- share/doc/glgrib/samples | wc -l)"
git ls-tree -r -l HEAD share/glgrib/testdata | awk '{s += $4} END {printf "test data at HEAD: %.0f MB\n", s / 1e6}'
for c in 115bbe5d 478a1908
  do
    git cat-file -e $c 2> /dev/null || continue
    git diff-tree -r --no-commit-id $c -- share/doc/glgrib/samples | awk '{print $4}' | grep -v '^0*$' \
      | git cat-file --batch-check='%(objectsize)' | awk -v c=$c '{n++; s += $1} END {printf "%s: %d images, %.1f MB\n", c, n, s / 1e6}'
  done

section "T9: generated pages differ from the tracked pages"
mkdir -p $W/readme/share/doc/glgrib
ln -sfn $G/share/doc/glgrib/samples $W/readme/share/doc/glgrib/samples
(cd $W/readme && README=1 perl $G/scripts/runtest.pl; echo "README=1: exit status $?")
for f in README.md $(cd $W/readme && ls share/doc/glgrib/*.md)
  do
    diff -q $W/readme/$f $f > /dev/null || echo "differs: $f"
  done
diff $W/readme/README.md README.md | grep '^>' | cut -c1-90
echo "tests missing from the pages: $(comm -23 <(sort $W/names) <(grep -oh 'samples/[^/)]*/' share/doc/glgrib/*.md | sed 's/samples\///;s/\///' | sort -u) | tr '\n' ' ')"
(cd $W/readme && README=1 perl $G/scripts/runtest.pl; cp share/doc/glgrib/MPI.md MPI.2)
diff $W/readme/share/doc/glgrib/MPI.md $W/readme/MPI.2 > /dev/null || echo "MPI.md changes from one generation to the next (mpihalo uses rand)"

section "T10: same options, or same image"
perl $T/duplicates.pl $(ls $W/readme/share/doc/glgrib/*.md | grep -v GLGRIB)

section "T5: a missing data file is not an error"
cd $W
$E --field[0].path $G/share/glgrib/testdata/nonexist.grb --render.offscreen.on --render.offscreen.format X_%N.png
echo "exit status $?; image written: $(ls X_0000.png 2> /dev/null)"
$E --field[0].path "$G/share/glgrib/testdata/t49/Z.grb%shortName=nosuch" --render.offscreen.on --render.offscreen.format V_%N.png
echo "exit status $?; image written: $(ls V_0000.png 2> /dev/null)"
$E --field[0].path $G/share/glgrib/testdata/nonexist.grb --field[0].fatal.on --render.offscreen.on --render.offscreen.format F_%N.png > /dev/null 2>&1
echo "with --field[0].fatal.on: exit status $?"
rm -f X_0000.png V_0000.png F_0000.png
cd $G

section "T6: the images are never byte-identical"
cd $W
for i in 1 2
  do
    $E --landscape.on --render.offscreen.on --render.offscreen.format B$i.png > /dev/null 2>&1
    sleep 1
  done
echo "AE = $(compare -metric AE B1.png B2.png null: 2>&1); cmp: $(cmp B1.png B2.png > /dev/null && echo same || echo differ)"
identify -verbose B1.png | grep -E '^ +(Author|Creator|Time):'
cd $G

if [ -n "${RENDERS:-}" ]
  then
    section "T1: run-to-run noise between two renders of master"
    set -- $RENDERS
    echo "(cities*, text_overlap: a code change between these two renders, PR #38)"
    perl $T/aediff.pl $1 $2 | awk '$4 != 0'
    section "T10: tests that give the same image"
    for d in $1/*/
      do
        f=${d}TEST_0000.png
        [ -f $f ] && echo "$(identify -format %# $f) $(basename $d)"
      done | awk '{a[$1] = a[$1] " " $2; n[$1]++} END {for (k in a) if (n[k] > 1) print "same image:" a[k]}'
  fi

if [ -n "${GPU:-}" ]
  then
    noisy="citylight palette_values palette_values_grad ptypefixed ssmigeopointlatlon ssmigeopointspolar stream_eurat01 stream_lambert isofill_level precipfixed particle_stream"

    section "T1: three runs of the noisy tests"
    bash $T/repeat.sh $G $W/rep 3 mpihalo streammotion $noisy | grep -v '^time'

    section "T1: OMP_NUM_THREADS=1"
    OMP_NUM_THREADS=1 bash $T/repeat.sh $G $W/rep1 3 ptypefixed stream_lambert palette_values_grad | grep -v '^time'

    section "T1: --render.antialiasing.off"
    GLGRIB_BIN=$T/wrap.sh GLGRIB_REAL=$E GLGRIB_EXTRA=--render.antialiasing.off \
      bash $T/repeat.sh $G $W/repaa 3 $noisy | grep -v '^time'

    section "T1: mpihalo with srand (1)"
    mkdir -p $W/seed/run
    cd $W/seed/run
    ln -sfn $G/share share
    ln -sfn $G/scripts scripts
    for i in 1 2
      do
        rm -rf test.run
        NAME=mpihalo AUTO=1 NOMOVIE=1 GLGRIB_BIN=$E \
          perl -e 'srand (1); $0 = "scripts/runtest.pl"; do "./scripts/runtest.pl"; die $@ if $@' < /dev/null > /dev/null 2>&1
        mkdir -p ../$i
        cp -r test.run/mpihalo ../$i/
      done
    perl $T/aediff.pl ../1 ../2 mpihalo
    cd $G

    section "T7: software rendering (llvmpipe)"
    bash $T/repeat.sh $G $W/repgpu 1 bw ptypefixed stream_lambert isofill
    LIBGL_ALWAYS_SOFTWARE=1 bash $T/repeat.sh $G $W/repsw 2 bw ptypefixed stream_lambert isofill
    for t in bw ptypefixed stream_lambert isofill
      do
        echo "$t llvmpipe vs GPU: AE $(compare -metric AE $W/repsw/$t/1/$t/TEST_0000.png $W/repgpu/$t/1/$t/TEST_0000.png null: 2>&1)"
      done
  fi

\rm -rf $W
