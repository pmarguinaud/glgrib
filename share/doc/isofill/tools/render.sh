#!/bin/bash
# Scenes of share/doc/isofill : run from the top of a tree of master (ed37a516) with
# tools/diag.patch applied and built. The patch adds environment variables :
#   GLGRIB_ISOFILL_SKIP=1|2   do not draw pass 1 | pass 2
#   GLGRIB_ISOFILL_STATS=1    print sizes and the time of the setup
#   GLGRIB_ISOFILL_GPU=1      prototype : one pass, band chosen per fragment (ISOFILL3 shaders)
#   GLGRIB_ISOFILL_MISSING=1  prototype : discard missing values
# usage : render.sh OUTDIR ; then figures.py OUTDIR share/doc/isofill/fig

OUT=$1
mkdir -p "$OUT"

R ()
{
  local n=$1
  shift
  ./bin/glgrib "$@" --render.offscreen.on --render.offscreen.frames 1 \
    --render.offscreen.format "$OUT/${n}_%N.png" > "$OUT/$n.log" 2>&1
  \mv -f "$OUT/${n}_0000.png" "$OUT/$n.png"
}

# Test isofill of the test suite : the two passes
ISO='--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL
  --field[0]-{ --palette.min 294 --palette.max 296 --user_pref.off --isofill.min 294 --isofill.max 296
  --palette.name cold_hot_temp }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 --render.width 1200'
R zoom_both $ISO
GLGRIB_ISOFILL_SKIP=2 R zoom_p1 $ISO
GLGRIB_ISOFILL_SKIP=1 R zoom_p2 $ISO
R zoom_wire $ISO --field[0].scalar.wireframe.on
GLGRIB_ISOFILL_GPU=1 R zoom_gpu $ISO

# Band edges against CONTOUR lines at the same levels
F=share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb
L="294.2 294.4 294.6 294.8 295 295.2 295.4 295.6 295.8"
R withcontour --field[0].path $F --field[0].type ISOFILL --field[0]-{ --palette.min 294 --palette.max 296 --user_pref.off \
  --palette.name cold_hot_temp --isofill.levels $L }- --field[1].path $F --field[1].type CONTOUR --field[1].scale 1.001 \
  --field[1].palette.colors black --field[1].user_pref.off --field[1].contour.levels $L \
  --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 --render.width 1200

# Levels not sorted
for L in "294.5 295 295.5" "294.5 295.5 295"
do
  R unsorted_${L// /_} --field[0].path $F --field[0].type ISOFILL --field[0]-{ --palette.min 294 --palette.max 296 \
    --user_pref.off --palette.name cold_hot_temp --isofill.levels $L }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 \
    --render.width 600 --render.height 400
done

# Cloud cover (values 0 to 100) with a level at 100
N='--landscape.on --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].type ISOFILL --field[0].scale 1.01
  --field[0].palette.name cold_hot --field[0].palette.min 0 --field[0].palette.max 100 --view.lat 50 --view.lon 0
  --view.fov 25 --colorbar.on --render.width 1200 --render.height 800'
R eq_a $N --field[0].isofill.levels 10 30 50 70 90 99.9
R eq_b $N --field[0].isofill.levels 10 30 50 70 90 100
GLGRIB_ISOFILL_SKIP=1 R eq_b_p2 $N --field[0].isofill.levels 10 30 50 70 90 100
GLGRIB_ISOFILL_GPU=1 R eq_b_gpu $N --field[0].isofill.levels 10 30 50 70 90 100

# Missing values
M='--field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --coast.on --grid.on --field[0].user_pref.off
  --view.lat 20 --view.lon 10 --colorbar.on --render.width 1200 --render.height 800'
R miss_scalar $M
R miss_iso $M --field[0].type ISOFILL
GLGRIB_ISOFILL_GPU=1 GLGRIB_ISOFILL_MISSING=1 R miss_gpu $M --field[0].type ISOFILL

# Cost against the number of levels
: > "$OUT/cost.txt"
for f in share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb share/glgrib/testdata/t1198c2.2/N.grb
do
  for n in 5 10 20 40 80
  do
    for g in 0 1
    do
      if [ $g = 1 ]
      then
        export GLGRIB_ISOFILL_GPU=1
      else
        unset GLGRIB_ISOFILL_GPU
      fi
      m=$(GLGRIB_ISOFILL_STATS=1 /usr/bin/time -f "TIME %e %M" ./bin/glgrib --field[0].path $f --field[0].type ISOFILL \
        --field[0].isofill.number $n --render.offscreen.on --render.offscreen.frames 1 \
        --render.offscreen.format "$OUT/cost_%N.png" 2>&1 | grep 'ISOFILL\|TIME' | tr '\n' ' ')
      echo "$(basename $f) $n $g $m" >> "$OUT/cost.txt"
    done
  done
done
unset GLGRIB_ISOFILL_GPU
