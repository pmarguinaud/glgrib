#!/bin/bash
# Run time and peak memory of VERTICAL against the number of sections (2 levels, same file)
# usage (from the top of the tree) : cost.sh OUT.txt
OUT=${1:?usage: cost.sh OUT.txt}
S=$(dirname "$OUT")
: > "$OUT"
for f in share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb
do
  # Reference : the field alone (SCALAR)
  m=$(/usr/bin/time -f "%e %M" ./bin/glgrib --field[0].path $f --render.offscreen.on --render.offscreen.frames 1 \
      --render.offscreen.format "$S/cost_%N.png" 2>&1 > /dev/null | tail -1)
  echo "$(basename $f) 0 $m" >> "$OUT"
  for n in 1 2 4 8 16 32
  do
    # n separate sections, from (lon, 60S) to (lon + 30, 60N), 9999 between them
    lon=""; lat=""
    for i in $(seq 1 $n)
    do
      l=$((i * 360 / n))
      lon="$lon $l $((l + 30)) 9999"
      lat="$lat -60 60 9999"
    done
    m=$(/usr/bin/time -f "%e %M" ./bin/glgrib --field[0].type VERTICAL --field[0].vertical.lon $lon --field[0].vertical.lat $lat \
        --field[0].path $f $f --render.offscreen.on --render.offscreen.frames 1 \
        --render.offscreen.format "$S/cost_%N.png" 2>&1 > /dev/null | tail -1)
    echo "$(basename $f) $n $m" | tee -a "$OUT"
  done
done
\rm -f "$S"/cost_[0-9]*.png
