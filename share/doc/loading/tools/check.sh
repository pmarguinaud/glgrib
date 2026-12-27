#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/loading/tools/check.sh
# Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/loading/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-loading-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -leccodes -lcrypto -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

P=$W/probe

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

newrun ()
{
  rm -rf "${W:?}"/run
  mkdir -p $W/run
}

# Run glgrib off screen in $W/run; print the exit status and the "Cannot load field" message, if any
# A field that cannot be loaded gives the exit status 1 since the shell fixes (#54, decision HD3)
glgrib ()
{
  newrun
  (cd $W/run && timeout ${TIMEOUT:-120} $G/bin/glgrib --render.backend egl --render.offscreen.on \
                --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  local status=$?
  echo "$status $(grep -o 'Cannot load field : .*' $W/run/out.txt | head -1 | sed -e "s:$G/::g" -e "s: share/glgrib/testdata/[^ ,]*::g")"
}

images ()
{
  ls $W/run/*.png 2>/dev/null | wc -l
}

echo "## L1 : slots and number of files"
check "slot 1, one file"           "1 Cannot load field : Slot 1 needs 2 files, 1 given" \
      "$(glgrib --field[0].path $D/t850.grb --field[0].slot 1)"
check "slot 0.5, one file"         "1 Cannot load field : Slot 0.5 needs 2 files, 1 given" \
      "$(glgrib --field[0].path $D/t850.grb --field[0].slot 0.5)"
check "slot -1"                    "1 Cannot load field : Slot -1 is negative" \
      "$(glgrib --field[0].path $D/interp/01.grb --field[0].slot -1)"
check "diff.on, one file"          "1 Cannot load field : Slot 0 with diff.on needs 2 files, 1 given" \
      "$(glgrib --field[0].path $D/t850.grb --field[0].diff.on)"
check "diff.on, two files, slot 1" "1 Cannot load field : Slot 1 with diff.on needs 3 files, 2 given" \
      "$(glgrib --field[0].path $D/interp/01.grb $D/interp/36.grb --field[0].diff.on --field[0].slot 1)"
check "vector, one file"           "1 Cannot load field : Slot 0 needs 2 files, 1 given" \
      "$(glgrib --field[0].path $D/interp/01.grb --field[0].type VECTOR)"
check "vector, three files, slot 0.5" "1 Cannot load field : Slot 0.5 needs 4 files, 3 given" \
      "$(glgrib --field[0].path $D/interp/01.grb $D/interp/01.grb $D/interp/36.grb --field[0].type VECTOR --field[0].slot 0.5)"
check "interpolation, fields of 2 and 1 slots" "0 " \
      "$(glgrib --field[0].path $D/interp/01.grb $D/interp/36.grb --field[1].path $D/t850.grb \
                --scene.interpolation.on --scene.interpolation.frames 2 --render.offscreen.frames 4)"
check "  4 frames written"         4 "$(images)"
check "mpiview, slot 1"            "0 " \
      "$(glgrib --field[0].path $D/discrete/SURFTEMPERATURE.grb $D/discrete/SURFTEMPERATURE.grb --field[0].slot 1 \
                --field[0].mpiview.on --field[0].mpiview.path $D/discrete/MYPROC.grb)"

echo "## L2 : FA errors and leaks"
check "FA article that does not exist" "1 Cannot load field : File does not contain NOT.A.FIELD" \
      "$(glgrib --field[0].path $D/fa/PGD.t479.fa%NOT.A.FIELD)"
check "FA file without article"    "1 Cannot load field : An article is needed to read the FA file :" \
      "$(glgrib --field[0].path $D/fa/PGD.t479.fa | sed -e 's/ [^ ]*%ARTICLE//')"
check "FA article after a missing one" "1 " \
      "$(glgrib --field[0].path $D/fa/PGD.t479.fa%NOT.A.FIELD --field[1].path $D/fa/PGD.t479.fa%SFX.FRAC_SEA \
         | sed -e 's/Cannot load field : File does not contain NOT.A.FIELD//')"
for ref in "$D/joachim_surf.grib%level" "$D/joachim_surf.grib%level=abc" "$D/joachim_surf.grib%shortName=\"zz\"" \
           $D/nonexistent.grb "$D/fa/PGD.t479.fa%NOT.A.FIELD"
do
  check "20 failed loads of ${ref#$D/} : no file descriptor left open" "6 -> 6" \
        "$($P fdleak "$ref" 2>&1 | grep -o '[0-9]* -> [0-9]*')"
done

echo "## L3 : review and batch diff walk the file by position"
TIMEOUT=60 glgrib --review.on --review.path $D/joachim_surf.grib > /dev/null
check "review of joachim_surf.grib ends" "0 25" "$? $(images)"
TIMEOUT=60 glgrib --diff.on --diff.path $D/joachim_surf.grib $D/joachim_surf.grib > /dev/null
check "batch diff of joachim_surf.grib ends" "0 25" "$? $(images)"
TIMEOUT=100 glgrib --review.on --review.path $D/wgust_ens.grib > /dev/null
check "review of wgust_ens.grib ends" "0 153" "$? $(images)"

echo "## L4 : validity date"
term ()
{
  $P meta "$1" 2>&1 | grep -o 'term [0-9-]* [0-9:]*'
}
check "GRIB1 t850.grb"              "term 2010-03-05 12:00" "$(term $D/t850.grb)"
check "GRIB1 joachim_surf.grib 18-24 h" "term 2011-12-16 12:00" "$(term "$D/joachim_surf.grib%stepRange=\"18-24\",shortName=\"10fg6\"")"
check "GRIB2 accumulation 54-60 h"  "term 2019-01-03 12:00" "$(term $D/t1198c2.2/ATMONEBUL.BASSE.grb)"
check "GRIB2 102 h"                 "term 2019-07-14 06:00" "$(term $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2)"
check "FA article"                  "term 1990-02-15 12:00" "$(term $D/fa/PGD.t479.fa%SFX.FRAC_SEA)"
grib_set -s indicatorOfUnitOfTimeRange=13 $D/t850.grb $W/t850_15mn.grb > /dev/null 2>&1
check "GRIB1 unit 13 (15 minutes), 24 steps" "term 2010-03-04 18:00" "$(term $W/t850_15mn.grb)"
grib_set -s indicatorOfUnitOfTimeRange=254 $D/t850.grb $W/t850_sec.grb > /dev/null 2>&1
check "GRIB1 unit 254 (second) : no exception" 0 "$($P meta $W/t850_sec.grb > /dev/null 2>&1; echo $?)"

echo "## L5 : missing value of diff and interpolation"
missing ()
{
  $P "$@" 2>&1 | grep -o '[0-9]* of [0-9]* points'
}
$P shift $D/interp/01.grb $W/shift > /dev/null 2>&1
check "diff of a file with itself"  "138078 of 803757 points" "$(missing diff $D/interp/01.grb $D/interp/01.grb)"
check "diff A - B (zeros kept)"     "138078 of 803757 points" "$(missing diff $W/shift.a $W/shift.b)"
check "diff B - A"                  "138078 of 803757 points" "$(missing diff $W/shift.b $W/shift.a)"
check "interpolation"               "138078 of 803757 points" "$(missing interp $D/interp/01.grb $D/interp/36.grb 0.5)"
check "diff : missing value outside the range" yes \
      "$($P diff $D/interp/01.grb $D/interp/36.grb 2>&1 | awk '/valmis/ {print (($10 > $8) || ($10 < $6)) ? "yes" : "no"}')"

echo "## L7 : cost of loading"
count ()
{
  # Number of times the file $1 is opened by glgrib "$@" (two openat per read : lfi_grok, then fopen)
  local f=$1
  shift
  newrun
  (cd $W/run && strace -f -e trace=openat -o st.txt $G/bin/glgrib --render.backend egl --render.offscreen.on \
                --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  grep -c "$f" $W/run/st.txt
}
check "vector field : u and v read once" "2 2" \
      "$(count WIND.U --field[0].path $D/arpt1798_wind/S105WIND.U.PHYS.grb $D/arpt1798_wind/S105WIND.V.PHYS.grb \
                      --field[0].type VECTOR) $(grep -c WIND.V $W/run/st.txt)"
printf -- "set --field[0].path $D/t1798/SURFNEBUL.BASSE.grb\nsnapshot\n" > $W/sh.in
check "field set by a shell script : read once" 2 "$(count SURFNEBUL --shell.on --shell.script $W/sh.in)"
check "metadata-only load of a cached handle under 5 ms" yes \
      "$($P timing $D/t1798/SURFNEBUL.BASSE.grb 2>&1 | sed -e 's/.*load (nullptr) \([0-9.]*\) ms, load (values).*/\1/' | awk '{print ($1 < 5) ? "yes" : "no"}')"
# The review reads each message at its offset : the messages of joachim_surf.grib are read about
# twice (index, then display), instead of half of the file for each message
newrun
(cd $W/run && strace -f -e trace=openat,read,close -o st.txt $G/bin/glgrib --render.backend egl --render.offscreen.on \
              --render.offscreen.format TEST_%N.png --review.on --review.path $D/joachim_surf.grib > out.txt 2>&1)
bytes=$(awk '/openat.*joachim/ {fd[$NF] = 1; next} match ($2, /^(read|close)\(([0-9]+)/, m) && (m[2] in fd) {if (m[1] == "read") s += $NF; else delete fd[m[2]]} END {print s}' $W/run/st.txt)
check "review of joachim_surf.grib reads less than 4 times the file" yes \
      "$(awk -v b=$bytes -v s=$(stat -c %s $D/joachim_surf.grib) 'BEGIN {print (b < 4 * s) ? "yes" : "no"}')"

echo "## L8 : GRIB selectors"
sel ()
{
  $P meta "$D/joachim_surf.grib%$1" 2>&1 | grep -o 'exception: [A-Za-z ]*selector\|stepRange [0-9-]*' | head -1
}
check "level=24abc rejected"         "exception: Malformed GRIB selector" "$(sel 'level=24abc,shortName="msl"')"
check "stepRange=24abc (a string) matches nothing" "exception: No match" \
      "$($P meta "$D/joachim_surf.grib%stepRange=24abc,shortName=\"msl\"" 2>&1 | grep -o 'exception: No match')"
check "level=0.5 rejected"           "exception: Malformed GRIB selector" "$(sel 'level=0.5')"
check "level= rejected"              "exception: Malformed GRIB selector" "$(sel 'level=')"
check "stepRange=24 is a string : 24, not 18-24" "stepRange 24" "$(sel 'stepRange=24,shortName="tp"')"
check "stepRange=18-24 unquoted"     "stepRange 18-24" "$(sel 'stepRange=18-24,shortName="10fg6"')"
check "level=0 (integer) : first message" "stepRange 12" "$(sel 'level=0')"

echo "## L9 : checks in the callers"
check "u and v on different grids" "1 Cannot load field : Components u and v have different grids :," \
      "$(glgrib --field[0].path $D/interp/01.grb $D/t850.grb --field[0].type VECTOR)"
check "diff of two grids : message" "1 Cannot load field : The two fields of the diff have different grids :," \
      "$(glgrib --field[0].path $D/t850.grb $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].diff.on)"
check "interpolation of two grids : message" "1 Cannot load field : Slots 0 and 1 have different grids :," \
      "$(glgrib --field[0].path $D/t850.grb $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].slot 0.5)"
# diff.on for vector fields : no longer rejected (decisions LP14 and FP10 : the difference of vectors
# comes from fields-fixes)
check "diff.on on a vector field is not rejected" "0 " \
      "$(glgrib --field[0].path $D/interp/01.grb $D/interp/01.grb $D/interp/36.grb $D/interp/36.grb \
                --field[0].type VECTOR --field[0].diff.on)"
check "  1 frame written" 1 "$(images)"
# missing.on for contour and vector fields : the points close to the value are left out
for type in CONTOUR VECTOR
do
  glgrib --field[0].path $D/interp/01.grb $D/interp/01.grb --field[0].type $type > /dev/null
  \cp -f $W/run/TEST_0000.png $W/a.png 2> /dev/null
  glgrib --field[0].path $D/interp/01.grb $D/interp/01.grb --field[0].type $type \
         --field[0].missing.on --field[0].missing.value 290 --field[0].missing.epsilon 10 > /dev/null
  check "missing.on changes the $type image" yes \
        "$(compare -metric AE $W/a.png $W/run/TEST_0000.png null: 2>&1 | awk '{print ($1 > 1000) ? "yes" : "no"}')"
done

echo "## LP12 : unique selectors"
# Extensions of the messages of a file, one per line
exts ()
{
  $P iterate "$1" 2>&1 | awk '/^  [0-9]+ / {print $2}'
}
distinct ()
{
  local e=$(exts "$1")
  echo "$(echo "$e" | sort -u | wc -l) $(echo "$e" | grep -c 'rank=')"
}
# Minimum of message k of file f, by ecCodes, then loaded by glgrib with its extension
minimum ()
{
  local f=$1 k=$2
  echo "$(grib_get -F '%g' -w count=$k -p min "$f") $($P meta "$f%$(exts "$f" | sed -n ${k}p)" 2>&1 | awk '/^  min / {print $2}')"
}
check "joachim_surf.grib : 25 distinct selectors, no rank" "25 0" "$(distinct $D/joachim_surf.grib)"
check "wgust_ens.grib : 153 distinct selectors (number), no rank" "153 0" "$(distinct $D/wgust_ens.grib)"
grib_set -s dataDate=20100305 $D/t850.grb $W/k1.grb
cat $D/t850.grb $W/k1.grb > $W/date.grb
check "messages differing by dataDate : 2 selectors, no rank" "2 0" "$(distinct $W/date.grb)"
grib_set -s dataTime=0 $D/t850.grb $W/k1.grb
cat $D/t850.grb $W/k1.grb > $W/time.grb
check "messages differing by dataTime : 2 selectors, no rank" "2 0" "$(distinct $W/time.grb)"
grib_set -s stepRange=48 $D/t850.grb $W/k1.grb
cat $D/t850.grb $W/k1.grb > $W/step.grb
check "messages differing by stepRange : 2 selectors, no rank" "2 0" "$(distinct $W/step.grb)"
P2=$D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2
grib_set -s typeOfLevel=surface $P2 $W/k1.grb
cat $P2 $W/k1.grb > $W/level.grb
check "messages differing by typeOfLevel (GRIB2) : 2 selectors, no rank" "2 0" "$(distinct $W/level.grb)"
check "  the second selector has typeOfLevel=\"surface\"" 1 "$(exts $W/level.grb | sed -n 2p | grep -c 'typeOfLevel="surface"')"
grib_set -d 300 $D/t850.grb $W/k1.grb
cat $D/t850.grb $W/k1.grb $D/t850.grb > $W/dup.grb
check "true duplicates : 3 selectors, each with its rank" "3 3" "$(distinct $W/dup.grb)"
check "  ranks 1, 2, 3" "rank=1 rank=2 rank=3" "$(exts $W/dup.grb | grep -o 'rank=[0-9]*' | xargs)"
check "the selector of message 2 of dup.grb loads it" "300 300" "$(minimum $W/dup.grb 2)"
check "the selector of message 3 of dup.grb loads it" "233.34 233.34" "$(minimum $W/dup.grb 3)"
check "the selector of message 3 of wgust_ens.grib (number=\"3\") loads it" \
      "$(grib_get -F '%g' -w count=3 -p min $D/wgust_ens.grib) $(grib_get -F '%g' -w count=3 -p min $D/wgust_ens.grib)" \
      "$(minimum $D/wgust_ens.grib 3)"
check "the selector of message 26 of wgust_ens.grib loads it" \
      "$(grib_get -F '%g' -w count=26 -p min $D/wgust_ens.grib) $(grib_get -F '%g' -w count=26 -p min $D/wgust_ens.grib)" \
      "$(minimum $D/wgust_ens.grib 26)"
check "stepRange=\"18\" selects the 6th message of joachim_surf.grib" "term 2011-12-16 06:00" \
      "$(term "$D/joachim_surf.grib%indicatorOfParameter=\"msl\",stepRange=\"18\"")"
check "rank=2 alone selects the 2nd message" "300" "$($P meta "$W/dup.grb%rank=2" 2>&1 | awk '/^  min / {print $2}')"
check "rank=4 : no match" "exception: No match" "$($P meta "$W/dup.grb%rank=4" 2>&1 | grep -o 'exception: No match')"
check "rank=x : malformed" "exception: Malformed GRIB selector" "$($P meta "$W/dup.grb%rank=x" 2>&1 | grep -o 'exception: Malformed GRIB selector')"
# The review shows the three messages, the second one different
glgrib --review.on --review.path $W/dup.grb > /dev/null
check "review of dup.grb : 3 images" "3" "$(images)"
check "  images 1 and 3 equal, 1 and 2 different" "0 yes" \
      "$(compare -metric AE $W/run/TEST_0000.png $W/run/TEST_0002.png null: 2>&1) $(compare -metric AE $W/run/TEST_0000.png $W/run/TEST_0001.png null: 2>&1 | awk '{print ($1 > 1000) ? "yes" : "no"}')"

echo "## LP13 (a) : names of GRIB fields"
name ()
{
  $P meta "$1" 2>&1 | sed -n "s/^  name '\([^']*\)'.*/\1/p"
}
check "GRIB1 t850.grb is named t"        "t"     "$(name $D/t850.grb)"
check "GRIB2 mean sea level pressure is named prmsl" "prmsl" "$(name $P2)"
check "GRIB2 2 m temperature is named 2t" "2t"   "$(name $D/geopoints/model-t2m.grib2)"
check "FA field keeps its name"          "SFX.FRAC_SEA" "$(name $D/fa/PGD.t479.fa%SFX.FRAC_SEA)"
grib_set -s parameterNumber=250 $P2 $W/unknown.grb
check "unknown parameter : the numbers"  "  0/  3/250" "$(name $W/unknown.grb)"
# The title is the short name : same image as the title given as text
for f in t850.grb:t glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2:prmsl
do
  glgrib --field[0].path $D/${f%%:*} --scene.title.on > /dev/null
  \cp -f $W/run/TEST_0000.png $W/a.png 2> /dev/null
  glgrib --field[0].path $D/${f%%:*} --scene.title.on --scene.title.text ${f##*:} > /dev/null
  check "title of ${f%%:*} is '${f##*:}'" 0 "$(compare -metric AE $W/a.png $W/run/TEST_0000.png null: 2>&1)"
done
# O-B legends keep "model" : the images of obsomb, obsomb500 and obsombmodel are those of the references
for t in obsomb obsomb500 obsombmodel
do
  args=$(perl -ne "print \$1 if (m/\\b$t\\s*=>\\s*'([^']*)'/)" $G/scripts/runtest.pl | sed -e "s:share/glgrib/:$G/share/glgrib/:g")
  eval glgrib $args > /dev/null
  check "$t : legend with \"model\" (image of the reference, 3 % fuzz)" 0 \
        "$(compare -fuzz 3% -metric AE $G/share/doc/glgrib/samples/$t/TEST_0000.png $W/run/TEST_0000.png null: 2>&1)"
done

echo "## L11 : file type (glgrib FILE)"
(printf 'TTAA00 LFPW 241200\r\r\n'; cat $D/t850.grb) > $W/header.grb
mkdir -p "$W/50%"
\cp -f $D/t850.grb "$W/50%/t850.grb"
grok ()
{
  $P grok "$1" 2>&1 | grep -o 'Grok [A-Z_]*'
}
check "GRIB with a WMO header"     "Grok GRIB"    "$(grok $W/header.grb)"
check "file that does not exist"   "Grok MISSING" "$(grok $D/nonexistent.grb)"
check "glgrib nonexistent.grb : exit status 1" 1 "$(cd $W && $G/bin/glgrib $D/nonexistent.grb > /dev/null 2>&1; echo $?)"
check "50%/t850.grb"               "Grok GRIB"    "$(grok "$W/50%/t850.grb")"
check "50%/t850.grb is loaded"     "term 2010-03-05 12:00" "$(term "$W/50%/t850.grb")"
printf 'set --field[0].path GRIB\n' > $W/s.sh
check "a shell script"             "Grok UNKNOWN" "$(grok $W/s.sh)"

echo "## L12 : Resolve"
mkdir -p $W/home/.glGribrc
\cp -f $G/share/glgrib/glGrib.db $W/home/.glGribrc/
check "\$HOME/.glGribrc is searched" "$W/home/.glGribrc/glGrib.db" \
      "$(HOME=$W/home $P resolve glGrib.db 2>&1 | sed -e 's/Resolve (glGrib.db) = //' -e 's/ ;.*//')"

echo "## L13 : code"
check "MD5 digest read twice" "900150983CD24FB0D6963F7D28E17F72 900150983CD24FB0D6963F7D28E17F72" "$($P md5 2>&1)"

echo "## L7 : values decoded into float (decision Q7)"
for f in t1798/SURFNEBUL.BASSE.grb t1798/Z.grb glob025/pl_1000_t.grib2
do
  check "$f : float decoding, extrema and mean of the double decoding, relative difference <= 2e-7" \
        "extrema equal ; means equal ; maxrel <= 2e-7" \
        "$($P decode $D/$f 2>&1 | grep -o 'extrema [a-z]* ; means [a-z]*\|maxrel [<=>]* 2e-7' | paste -sd ' ' | sed 's/ maxrel/ ; maxrel/')"
done
check "t1198c2.2/Z.grb (grid_ieee) : values of the double decoding" "extrema equal ; maxrel <= 2e-7 (0)" \
      "$($P decode $D/t1198c2.2/Z.grb 2>&1 | grep -o 'extrema equal\|maxrel <= 2e-7 (0)' | paste -sd ';' | sed 's/;/ ; /')"
check "Loader.cc calls codes_get_float_array" 1 "$(grep -c 'codes_get_float_array (h, "values"' $G/src/glGrib/Loader.cc)"

echo "## L7 : user selectors and the index"
cat $D/t850.grb $D/z500.grb $D/t850.grb > $W/dup.grb
selectors ()
{
  local f=$1
  shift
  $P select shared $f "$@" > $W/shared.txt 2>&1
  $P select fresh  $f "$@" > $W/fresh.txt 2>&1
  if cmp -s $W/shared.txt $W/fresh.txt
  then
    echo "same $(grep -c exception $W/shared.txt)"
  else
    diff $W/shared.txt $W/fresh.txt | head -3
  fi
}
check "joachim_surf.grib : 30 selectors, index = search from the start (13 errors)" "same 13" \
      "$(selectors $D/joachim_surf.grib rank=3 indicatorOfParameter=165 stepRange=24 shortName=10u 'shortName="msl",stepRange=18' \
         level=0 rank=25 rank=1 rank=26 rank=x level=abc foo=1 stepRange=18,rank=6 typeOfLevel=surface,stepRange=12 \
         'level="0"' 'stepRange="24"' indicatorOfTypeOfLevel=sfc paramId=151 level=00 foo=abc,stepRange=99 \
         shortName=10u,level=abc paramId=165,level=abc paramId=999,level=abc paramId=165,foo paramId=165,rank=x \
         paramId=165,stepRange=36 paramId=165,rank=4 step=24,shortName=2t step=abc shortName=10u,step=36)"
check "wgust_ens.grib : 7 selectors (4 errors)" "same 4" \
      "$(selectors $D/wgust_ens.grib rank=10 number=3 shortName=10fg6,number=4,step=150 rank=153 number=2,step=abc \
         paramId=49,stepRange=144-150,number=3 step=150)"
check "ghtuv.grib : 4 selectors" "same 0" \
      "$(selectors $D/ghtuv.grib shortName=u,level=700 shortName=v,level=700 shortName=v,level=300 paramId=130)"
check "file with a duplicate : 4 selectors" "same 0" \
      "$(selectors $W/dup.grb rank=3 'shortName="t"' 'shortName="t",rank=3' rank=2)"
(cd $W && strace -f -e trace=openat,read,close -o st.txt $P select shared $D/joachim_surf.grib rank=25 shortName=tp,stepRange=30 \
          shortName=2t,stepRange=36 shortName=10u,stepRange=36 stepRange=36,shortName=10v > /dev/null 2>&1)
bytes=$(awk '/openat.*joachim/ {fd[$NF] = 1; next} match ($2, /^(read|close)\(([0-9]+)/, m) && (m[2] in fd) {if (m[1] == "read") s += $NF; else delete fd[m[2]]} END {print s}' $W/st.txt)
check "5 selectors on joachim_surf.grib read less than 1.5 times the file (4.7 times before)" yes \
      "$(awk -v b=$bytes -v s=$(stat -c %s $D/joachim_surf.grib) 'BEGIN {print (b < 1.5 * s) ? "yes" : "no"}')"

echo "## L13 : files changed on disk (decision Q8 (a))"
# The files are copies in the work directory, never the test data
reload=$($P reload inplace $D/t850.grb $D/joachim_surf.grib $W/reload.grb 2>&1)
check "file rewritten in place : new values" "changed : min 96535.2" "$(echo "$reload" | grep -o '^changed : min [0-9.]*')"
check "first load reads the file" yes \
      "$(echo "$reload" | awk '/^first/ {print ($NF >= 519960) ? "yes" : "no"}')"
check "unchanged file : nothing read (twice)" "0 0" \
      "$(echo "$reload" | awk '/^unchanged/ {printf "%s%s", s, ($NF < 4096) ? 0 : $NF; s = " "}')"
check "changed file : read again" yes \
      "$(echo "$reload" | awk '/^changed/ {print ($NF >= 4096) ? "yes" : "no"}')"
reload=$($P reload rename $D/t850.grb $D/z500.grb $W/rename.grb 2>&1)
check "file replaced by rename (same size) : new values" "first : min 233.34 changed : min 47503.5" \
      "$(echo "$reload" | grep -o '^[a-z]* : min [0-9.]*' | grep -v unchanged | paste -sd ' ')"
check "index of the shared container built again (review)" "1 ; same container ; 25" \
      "$($P reindex $D/t850.grb $D/joachim_surf.grib $W/reindex.grb 2>&1 | sed 's/ [a-zA-Z]*=[^ ]*//g')"
check "GRIB file replaced by an FA file : new container (21 GRIB2 articles)" "1 ; new container ; 21" \
      "$($P reindex $D/t850.grb $D/fa/PGD.t479.fa $W/reindex.fa 2>&1 | sed 's/ [a-zA-Z]*=[^ ]*//g' | grep -o '^1 ; [a-z]* container ; [0-9]*')"

echo "## L13 : request structure of load"
check "Loader::load takes a Loader::Request" "1 0" \
      "$(grep -c 'void load (BufferPtr<float> \*, const Request &' $G/include/glGrib/Loader.h) $(grep -c 'int = 1, int = 0' $G/include/glGrib/Loader.h)"

rm -rf "${W:?}"

echo
echo "$fail failure(s)"
exit $fail
