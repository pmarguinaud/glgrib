#!/bin/bash
# Reproduce the findings of LOADING.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/loading/tools/run.sh

set -u

G=$(pwd)
T=$G/share/doc/loading/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-loading.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

# probe.cc uses Batch (diff and interp cases), which lives in the EGL backend plugin
g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -leccodes -lcrypto -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

P=$W/probe

section ()
{
  echo
  echo "### $*"
}

# Run glgrib off screen in $W/run, print the exit status and the last line of the output
glgrib ()
{
  rm -rf $W/run
  mkdir -p $W/run
  (cd $W/run && timeout ${TIMEOUT:-120} $G/bin/glgrib --render.backend egl --render.offscreen.on \
                --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  local status=$?
  echo "  exit status $status : $(tail -1 $W/run/out.txt | sed -e "s:$G/::g" -e "s:$W/::g" | cut -c1-140)"
}

section "L1 : slots and number of files"
echo "slot 1 with one file"
glgrib --field[0].path $D/t850.grb --field[0].slot 1
echo "slot 0.5 with one file"
glgrib --field[0].path $D/t850.grb --field[0].slot 0.5
echo "slot -1"
glgrib --field[0].path $D/interp/01.grb --field[0].slot -1
echo "diff.on with one file"
glgrib --field[0].path $D/t850.grb --field[0].diff.on
echo "scene.interpolation.on, field[0] with 2 slots, field[1] with 1"
glgrib --field[0].path $D/interp/01.grb $D/interp/36.grb --field[1].path $D/t850.grb \
       --scene.interpolation.on --scene.interpolation.frames 2 --render.offscreen.frames 4
echo "mpiview with slot 1"
glgrib --field[0].path $D/discrete/SURFTEMPERATURE.grb $D/discrete/SURFTEMPERATURE.grb --field[0].slot 1 \
       --field[0].mpiview.on --field[0].mpiview.path $D/discrete/MYPROC.grb

section "L2 : FA errors and leaks"
echo "FA article that does not exist"
glgrib --field[0].path $D/fa/PGD.t479.fa%NOT.A.FIELD
echo "FA file without article"
glgrib --field[0].path $D/fa/PGD.t479.fa
echo "Loads that fail, 20 times each (file descriptors of the process)"
$P fdleak "$D/joachim_surf.grib%level" "$D/joachim_surf.grib%level=abc" "$D/joachim_surf.grib%shortName=\"zz\"" \
          $D/nonexistent.grb 2>&1 | sed -e "s:$G/::g"

section "L3 : iteration over the messages of a GRIB file"
$P iterate $D/joachim_surf.grib $D/wgust_ens.grib
echo "review of joachim_surf.grib (25 messages) in batch mode, stopped after 60 s"
TIMEOUT=60 glgrib --review.on --review.path $D/joachim_surf.grib
echo "  $(ls $W/run/*.png | wc -l) images written"

section "L4, L6 : metadata (date, name)"
$P meta $D/t850.grb "$D/joachim_surf.grib%stepRange=\"18-24\",shortName=\"10fg6\"" $D/total_precipitation.grib \
        $D/t1198c2.2/ATMONEBUL.BASSE.grb $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 $D/interp/01.grb \
        $D/fa/PGD.t479.fa%SFX.FRAC_SEA 2>&1
grib_set -s indicatorOfUnitOfTimeRange=254 $D/t850.grb $W/t850_sec.grb > /dev/null 2>&1
echo "GRIB1 with indicatorOfUnitOfTimeRange 254 (second)"
$P meta $W/t850_sec.grb 2>&1 | sed -e "s:$W/::g"

section "L5 : missing value of diff and time interpolation"
$P shift $D/interp/01.grb $W/shift
$P diff $D/interp/01.grb $D/interp/01.grb 2>&1 | sed -e "s:$W/::g"
$P diff $W/shift.a $W/shift.b 2>&1 | sed -e "s:$W/::g"
$P diff $W/shift.b $W/shift.a 2>&1 | sed -e "s:$W/::g"
$P interp $D/interp/01.grb $D/interp/36.grb 0.5 2>&1

section "L7 : cost of loading"
$P timing $D/arpt1798_wind/S105WIND.U.PHYS.grb $D/t1798/SURFNEBUL.BASSE.grb $D/glob025/12_0_pres.grib2 2>&1
count ()
{
  # Number of times the file $1 is opened by glgrib "$@" (two openat per read : lfi_grok, then fopen)
  local f=$1
  shift
  rm -rf $W/run
  mkdir -p $W/run
  (cd $W/run && strace -f -e trace=openat -o st.txt $G/bin/glgrib --render.backend egl --render.offscreen.on \
                --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  grep -c "$f" $W/run/st.txt
}
echo "scalar field : $(count SURFNEBUL --field[0].path $D/t1798/SURFNEBUL.BASSE.grb) opens"
echo "vector field : U $(count WIND.U --field[0].path $D/arpt1798_wind/S105WIND.U.PHYS.grb $D/arpt1798_wind/S105WIND.V.PHYS.grb --field[0].type VECTOR) opens, V $(grep -c WIND.V $W/run/st.txt) opens"
echo "set --field[0].path ... in a shell script" > /dev/null
printf -- "set --field[0].path $D/t1798/SURFNEBUL.BASSE.grb\nsnapshot\n" > $W/sh.in
echo "field set by a shell script : $(count SURFNEBUL --shell.on --shell.script $W/sh.in) opens"
rm -rf $W/run
mkdir -p $W/run
(cd $W/run && strace -f -e trace=openat,read,close -o st.txt $G/bin/glgrib --render.backend egl --render.offscreen.on \
              --render.offscreen.format TEST_%N.png --field[0].path "$D/joachim_surf.grib%stepRange=36,shortName=\"tp\"" > out.txt 2>&1)
echo "last message of joachim_surf.grib ($(stat -c %s $D/joachim_surf.grib) bytes) : \
$(awk '/openat.*joachim/ {fd[$NF] = 1; next} match ($2, /^(read|close)\(([0-9]+)/, m) && (m[2] in fd) {if (m[1] == "read") s += $NF; else delete fd[m[2]]} END {print s}' $W/run/st.txt) bytes read"

section "L8 : GRIB selectors"
$P meta "$D/joachim_surf.grib%stepRange=24,shortName=\"10fg6\"" "$D/joachim_surf.grib%stepRange=24abc,shortName=\"msl\"" 2>&1 \
  | grep -v "^  name" | sed -e "s:$G/::g"

section "L9 : options ignored, grids not checked"
echo "vector field, u on a 803757-point grid, v on a 259920-point grid"
glgrib --field[0].path $D/interp/01.grb $D/t850.grb --field[0].type VECTOR
echo "diff of two fields on different grids"
glgrib --field[0].path $D/t850.grb $D/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].diff.on

section "L11 : file type (glgrib FILE)"
(printf 'TTAA00 LFPW 241200\r\r\n'; cat $D/t850.grb) > $W/header.grb
mkdir -p "$W/50%"
cp $D/t850.grb "$W/50%/t850.grb"
$P grok $D/t850.grb $W/header.grb $D/nonexistent.grb "$W/50%/t850.grb" $D/fa/PGD.t479.fa 2>&1
$P meta "$W/50%/t850.grb" 2>&1 | sed -e "s:$W/::g"

section "L12 : Resolve and HOME"
mkdir -p $W/home/.glGribrc
cp $G/share/glgrib/glGrib.db $W/home/.glGribrc/
HOME=$W/home $P resolve glGrib.db 2>&1 | sed -e "s:$G/::g" -e "s:$W/::g"

rm -rf $W
