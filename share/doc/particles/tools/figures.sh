#!/bin/bash
# Figures of share/doc/particles/PARTICLES.md; run from the top of the glgrib tree, after
# `NAME=particle_... AUTO=1 perl scripts/runtest.pl` for the five particle test cases.
# Frames are written to a work directory (default ./tmp-particles), removed at the end.

set -e

FIG=share/doc/particles/fig
WORK=${1:-./tmp-particles}
G=share/glgrib/testdata/wind+temp/glob025

mkdir -p "$FIG" "$WORK"

# Even density off/on : glob025, long lifetime, no random drop, frame 600
A="--field[0].path $G/P020WIND.U.PHYS.grb $G/P020WIND.V.PHYS.grb --field[0].type PARTICLE
   --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.001
   --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --coast.on --coast.lines.color red
   --render.width 900 --render.height 900 --view.lon 2 --view.lat 46.7
   --render.offscreen.on --render.offscreen.frames 600
   --field[0].particle.lifetime 2000 --field[0].particle.droprate 0 --field[0].particle.dropbump 0"
for e in off on
  do
    ./bin/glgrib $A --field[0].particle.even.$e --render.offscreen.format "$WORK/even_${e}_%N.png" > /dev/null
  done
convert "$WORK/even_off_0599.png" "$WORK/even_on_0599.png" +append -resize 1600x "$FIG/even-glob025.png"

# Fade : 0, 1, 3 (crop of the lat/lon test)
B=(--field[0].path "share/glgrib/testdata/advection_850.grib%shortName=\"u\""
   "share/glgrib/testdata/advection_850.grib%shortName=\"v\"" --field[0].type PARTICLE --field[0].palette.name cold_hot
   --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99
   --view.lon -10.364 --view.lat 46.8244 --view.fov 2 --render.width 600 --render.height 600
   --field[0].scale 1.001 --field[0].particle.trail 24 --field[0].particle.number 6000
   --render.offscreen.on --render.offscreen.frames 40)
for f in 0 1 3
  do
    ./bin/glgrib "${B[@]}" --field[0].particle.fade $f --render.offscreen.format "$WORK/fade_${f}_%N.png" > /dev/null
  done
convert "$WORK/fade_0_0039.png" "$WORK/fade_1_0039.png" "$WORK/fade_3_0039.png" +append -resize 1500x "$FIG/fade.png"

# Last frame of each test case
for t in particle_latlon particle_t1198c22 particle_glob025 particle_lambert particle_stream
  do
    convert "test.run/$t/TEST_0019.png" -resize 800x "$FIG/test-$t.png"
  done

rm -f "$WORK"/*.png
rmdir "$WORK"
