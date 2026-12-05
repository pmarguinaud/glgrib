#!/bin/bash
# Frame rate of ISOFILL, old algorithm (--field[0].isofill.polygons.on) against the new one,
# in a GLFW window, vsync off (Mesa : vblank_mode=0), earth rotating.
#
# glgrib prints "rendered X frames/sec" when the window is closed (--render.statistics.on), but
# its clock starts before the field is loaded. Each case is therefore run twice, closed after
# T1 and T2 seconds; frames = rate x elapsed time, and the rate of drawing alone is
#   (frames2 - frames1) / (elapsed2 - elapsed1)
# (the setup time and the start of the process cancel out).
#
# usage (from the top of the glgrib tree) : fps.sh OUT.txt [T1 T2]
# output lines : field levels algorithm frames/s

OUT=${1:?usage: fps.sh OUT.txt [T1 T2]}
T1=${2:-8}
T2=${3:-20}
SIZE=1000

T=share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb
N=share/glgrib/testdata/t1198c2.2/N.grb

# Run once, close the window after $1 seconds; print "elapsed frames"
run ()
{
  local d=$1 log
  shift
  log=$(mktemp)
  local t0
  t0=$(date +%s.%N)
  vblank_mode=0 ./bin/glgrib-glfw "$@" --scene.rotate_earth.on --render.statistics.on \
    --render.width $SIZE --render.height $SIZE --render.title fpsbench > "$log" 2>&1 &
  local pid=$!
  sleep "$d"
  wmctrl -c fpsbench
  wait $pid
  local t1
  t1=$(date +%s.%N)
  local fps
  fps=$(sed -n 's/.*rendered \([0-9.]*\) frames.*/\1/p' "$log")
  \rm -f "$log"
  echo "$t1 $t0 $fps" | awk '{e = $1 - $2; print e, e * $3}'
}

# One case : field, levels, algorithm, glgrib options
bench ()
{
  local f=$1 n=$2 a=$3
  shift 3
  local r1 r2
  r1=$(run "$T1" "$@")
  r2=$(run "$T2" "$@")
  echo "$r1 $r2" | awk -v f="$(basename "$f")" -v n="$n" -v a="$a" \
    '{printf ("%s %s %s %.1f\n", f, n, a, ($4 - $2) / ($3 - $1))}' | tee -a "$OUT"
}

: > "$OUT"
for f in $T $N
do
  bench $f 0 scalar --field[0].path $f --field[0].type SCALAR
  for n in 5 10 20 40 80
  do
    bench $f $n old --field[0].path $f --field[0].type ISOFILL --field[0].isofill.number $n --field[0].isofill.polygons.on
    bench $f $n new --field[0].path $f --field[0].type ISOFILL --field[0].isofill.number $n
  done
  bench $f 10 new_nosmooth --field[0].path $f --field[0].type ISOFILL --field[0].isofill.number 10 --field[0].isofill.smooth.off
done
