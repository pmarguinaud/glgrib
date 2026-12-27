#!/bin/bash
# Render every test of scripts/runtest.pl in a source tree, with a given
# glgrib-egl, and copy the frames to OUT/<test>/.
# Usage: renderall.sh TREE GLGRIB_BIN LIBDIR OUT [LIST]
# LIST: file with the names of the tests to render (default: all)
# Tests that fail are listed in OUT/FAILED (their output in OUT/<test>.log),
# warnings and fields that cannot be loaded in OUT/WARNINGS, run times in
# OUT/TIMES (seconds).
# Check mode (TP9) : CHECK=1 renders with multisampling off (a baseline, to be
# rendered with the base tree and its glgrib); CHECK=1 BASE=DIR also compares
# each frame exactly with DIR/<test>/ (a render made with CHECK=1): the frames
# that differ are listed in OUT/DIFFERS, and the exit status is 1 if a test
# failed or differs.

# Shaders compiled each time: a binary from the Mesa cache may be stale
export MESA_SHADER_CACHE_DISABLE=${MESA_SHADER_CACHE_DISABLE:-true}

tree=$1 bin=$2 lib=$3 out=$4 list=$5
[ -n "$list" ] && list=$(realpath "$list")
mkdir -p "$out"
out=$(realpath "$out")
if [ -n "$CHECK" ] && [ -n "$BASE" ]
  then
    export BASE=$(realpath "$BASE")
  else
    unset BASE
  fi
cd "$tree" || exit 1
: > "$out/FAILED"
: > "$out/DIFFERS"
: > "$out/WARNINGS"
: > "$out/TIMES"

if [ -n "$list" ]
  then
    tests=$(cat "$list")
  else
    tests=$(HELP=1 perl scripts/runtest.pl 2> /dev/null | sed -n "s/^\\* //p")
  fi

for t in $tests
  do
    rm -rf "test.run/$t"
    s=$(date +%s.%N)
    if NAME=$t AUTO=1 NOMOVIE=1 GLGRIB_BIN=$bin LD_LIBRARY_PATH=$lib timeout 300 \
         perl scripts/runtest.pl < /dev/null > "$out/$t.log" 2>&1
      then
        echo "$t $(echo "$(date +%s.%N) - $s" | bc)" >> "$out/TIMES"
        mkdir -p "$out/$t"
        \cp -f test.run/$t/TEST_*.png "$out/$t/" 2> /dev/null
        grep -E "^(Warning|Cannot load field|Test .*: no baseline)" "$out/$t.log" | sed "s/^/$t: /" >> "$out/WARNINGS"
        rm -f "$out/$t.log"
      elif grep -q "^Test $t differs from the baseline: " "$out/$t.log"
        then
          # Check mode : the frames are kept, to be looked at
          mkdir -p "$out/$t"
          \cp -f test.run/$t/TEST_*.png "$out/$t/" 2> /dev/null
          sed -n "s/^Test $t differs from the baseline: /$t: /p" "$out/$t.log" >> "$out/DIFFERS"
      else
        echo "$t" >> "$out/FAILED"
      fi
    rm -rf "test.run/$t"
  done

echo DONE > "$out/DONE"

if [ -n "$CHECK" ] && [ -n "$BASE" ]
  then
    nf=$(wc -l < "$out/FAILED") nd=$(cut -d: -f1 "$out/DIFFERS" | sort -u | wc -l)
    sed 's/^/Failed: /' "$out/FAILED"
    sed 's/^/Differs from the baseline: /' "$out/DIFFERS"
    echo "Check against $BASE: $nf failed test(s), $nd test(s) differ"
    [ "$nf" -eq 0 ] && [ "$nd" -eq 0 ] || exit 1
  fi
