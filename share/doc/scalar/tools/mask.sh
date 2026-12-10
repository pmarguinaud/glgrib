#!/bin/bash
# S11 : the same 100-frame mask with mask.x 0 0.5 1 and mask.y 0 1 0, frames 0 to 99
# usage (from the top of the tree) : mask.sh OUTDIR NAME ; images in OUTDIR/NAME_00NN.png

O=${1:?usage: mask.sh OUTDIR NAME}
N=${2:?usage: mask.sh OUTDIR NAME}
mkdir -p "$O"
timeout 300 ./bin/glgrib --field[0].path share/glgrib/testdata/glob025/pl_850_t.grib2 --field[0].user_pref.off \
  --field[0].palette.name cold_hot --field[0].scalar.mask.on --field[0].scalar.mask.frames 100 \
  --field[0].scalar.mask.x 0 0.5 1 --field[0].scalar.mask.y 0 1 0 \
  --view.projection LATLON --view.lon 0 --view.fov 34 --coast.on --coast.lines.color black \
  --render.width 800 --render.height 400 \
  --render.offscreen.on --render.offscreen.frames 100 --render.offscreen.format "$O/${N}_%N.png" > "$O/$N.log" 2>&1
echo "$N rc=$?"
