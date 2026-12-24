#!/bin/bash
# Make the figures of LOADING.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/loading/tools/render.sh

set -eu

G=$(pwd)
T=$G/share/doc/loading/tools
F=$G/share/doc/loading/fig
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-loading-render.$$
mkdir -p $W $F

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -leccodes -Wl,-rpath,$G/lib:$G/lib/glgrib/backends

# glgrib OUTPUT OPTIONS... : one image, written to $W/OUTPUT
render ()
{
  local out=$1
  shift
  (cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png "$@" \
            > /dev/null 2>&1 && mv TEST_0000.png $out)
}

# Two images side by side, 10 white pixels between them
pair ()
{
  python3 -c "
import sys
from PIL import Image
a = Image.open (sys.argv[1]); b = Image.open (sys.argv[2])
w = Image.new ('RGB', (a.size[0] + b.size[0] + 10, max (a.size[1], b.size[1])), 'white')
w.paste (a, (0, 0)); w.paste (b, (a.size[0] + 10, 0)); w.save (sys.argv[3])" "$@"
}

# L4, L6 : date and title of a GRIB1 field and of a GRIB2 accumulated field
C="--scene.date.on --scene.date.font.bitmap.scale 0.04 --scene.title.on --scene.title.font.bitmap.scale 0.05 \
   --render.width 600 --render.height 450 --coast.on"
render a.png --field[0].path $D/t850.grb $C
render b.png --field[0].path $D/t1198c2.2/ATMONEBUL.BASSE.grb $C
pair $W/a.png $W/b.png $F/date_title.png

# L5 : A - B where B = A + 2 east of 2E (left), and B - A (right)
$W/probe shift $D/interp/01.grb $W/shift
C="--field[0].diff.on --field[0].user_pref.off --field[0].palette-{ --name cold_hot --min -3 --max 3 }- --colorbar.on \
   --view.lon 2 --view.lat 46.7 --view.fov 5 --field[0].scale 1.01 --coast.on --coast.lines.color black \
   --landscape.on --landscape.color grey --render.width 600 --render.height 600"
render a.png --field[0].path $W/shift.a $W/shift.b $C
render b.png --field[0].path $W/shift.b $W/shift.a $C
pair $W/a.png $W/b.png $F/diff_zero.png

# L10 : diff of two temperatures, with the user preferences (default, left) and without (right)
C="--field[0].diff.on --colorbar.on --view.lon 2 --view.lat 46.7 --view.fov 5 --field[0].scale 1.01 \
   --coast.on --coast.lines.color black --landscape.on --landscape.color grey --render.width 600 --render.height 600"
render a.png --field[0].path $D/interp/01.grb $D/interp/36.grb $C
render b.png --field[0].path $D/interp/01.grb $D/interp/36.grb $C --field[0].user_pref.off
pair $W/a.png $W/b.png $F/diff_pref.png

rm -rf $W
