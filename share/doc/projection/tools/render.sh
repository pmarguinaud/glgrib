#!/bin/bash
# Render one image with glgrib : render.sh OUTDIR NAME glgrib-options...
# (from the top of the tree) ; image in OUTDIR/NAME.png, log and time in OUTDIR/NAME.{log,time}
# GLGRIB=path/to/glgrib selects another binary (default ./bin/glgrib)

OUT=${1:?usage: render.sh OUTDIR NAME options}
N=${2:?usage: render.sh OUTDIR NAME options}
shift 2
mkdir -p "$OUT"
cmd="$*"
cmd=${cmd//$'\n'/ }
eval timeout 120 /usr/bin/time -f "'%e %M'" -o "$OUT/$N.time" ${GLGRIB:-./bin/glgrib} $cmd --render.offscreen.on --render.offscreen.frames 1 \
  --render.offscreen.format "$OUT/${N}_%N.png" > "$OUT/$N.log" 2>&1
rc=$?
\mv -f "$OUT/${N}_0000.png" "$OUT/$N.png" 2> /dev/null
echo "$N rc=$rc $(cat "$OUT/$N.time" | tail -1)"
