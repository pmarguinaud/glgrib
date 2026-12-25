#!/bin/bash
# Make the figures of FIXES.md (share/doc/landscape/fig/fix_*.png) : before (glgrib of the
# tree $BEFORE, built at master) | after (glgrib of this source tree).
# Run from the top of the source tree after the build : BEFORE=/path/to/master share/doc/landscape/tools/fixfig.sh

set -u
. share/doc/landscape/tools/common.sh

BEFORE=${BEFORE:-$HOME/glgrib/glgrib}
F=$G/share/doc/landscape/fig

# both NAME options... : $W/NAME_before.png and $W/NAME_after.png
both ()
{
  local n=$1; shift
  for v in before after
  do
    local t=$G
    [ $v = before ] && t=$BEFORE
    rm -rf $W/${n}_$v && mkdir -p $W/${n}_$v
    (cd $W/${n}_$v && GLGRIB_PREFIX=$t $t/bin/glgrib --render.backend egl --render.offscreen.on \
       --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
    cp $W/${n}_$v/TEST_0000.png $W/${n}_$v.png
  done
}

# row OUT SIZE IMAGE[:x0,y0,x1,y1]... : images side by side (optional crop), each resized to SIZE x SIZE
row ()
{
  python3 - "$@" << 'EOF'
import sys
from PIL import Image
out, size, specs = sys.argv[1], int (sys.argv[2]), sys.argv[3:]
ims = []
for s in specs:
  f, _, box = s.partition (':')
  im = Image.open (f).convert ('RGB')
  if box:
    im = im.crop (tuple (int (v) for v in box.split (','))).resize ((size, size), Image.NEAREST)
  else:
    im = im.resize ((size, size), Image.LANCZOS)
  ims.append (im)
W = Image.new ('RGB', (size * len (ims) + 8 * (len (ims) - 1), size), 'white')
for i, im in enumerate (ims):
  W.paste (im, ((size + 8) * i, 0))
W.save (out)
EOF
}

makeImages

Z=$D/t479/Z.grb
R="--landscape.on --landscape.grid.path $Z --landscape.geometry.height.on --landscape.geometry.height.scale 0.2 --landscape.geometry.height.path $Z --landscape.flat.off"
C="--coast.on --coast.lines.color red"

# G3 : relief in LATLON
both g3 $R --view.projection LATLON --view.lat 30 --view.lon 85 --view.fov 6 $C
row $F/fix_g3.png 400 $W/g3_before.png $W/g3_after.png

# G4 : North Pole
both g4 --landscape.on --view.lat 89.9 --view.fov 0.3
both g4w --landscape.on --landscape.color white --landscape.wireframe.on --view.projection POLAR_NORTH --view.lat 90 --view.fov 1.5
row $F/fix_g4.png 300 $W/g4_before.png $W/g4w_before.png $W/g4_after.png $W/g4w_after.png

# G5 : edges of a 4 x 2 image on 0..40E, 0..20N
both g5 --landscape.on --landscape.path $W/small4x2.png --landscape.lonlat.position.lon1 0 \
        --landscape.lonlat.position.lon2 40 --landscape.lonlat.position.lat1 0 --landscape.lonlat.position.lat2 20 \
        --view.lon 20 --view.lat 10 --view.fov 8 --view.projection LATLON --grid.on --grid.color white
row $F/fix_g5.png 400 $W/g5_before.png $W/g5_after.png

# G6 : Sahara, enlarged 3 times : before, after, supersampled 4 x 4
both g6 --landscape.on
(cd $W && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format g6_4_%N.png \
   --landscape.on --render.width 3200 --render.height 3200 > /dev/null 2>&1)
python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (float).reshape (800, 4, 800, 4, 3).mean (axis = (1, 3))
Image.fromarray (a.round ().astype ('uint8')).save (sys.argv[2])
" $W/g6_4_0000.png $W/g6_ref.png
row $F/fix_g6.png 300 $W/g6_before.png:330,170,480,320 $W/g6_after.png:330,170,480,320 $W/g6_ref.png:330,170,480,320

rm -rf $W
