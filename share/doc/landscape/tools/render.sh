#!/bin/bash
# Make the figures of LANDSCAPE.md (share/doc/landscape/fig) with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/landscape/tools/render.sh

set -u
. share/doc/landscape/tools/common.sh
F=$G/share/doc/landscape/fig
mkdir -p $F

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
R="--landscape.on --landscape.grid.path $Z --landscape.geometry.height.on --landscape.geometry.height.scale 200 --landscape.geometry.height.path $Z"
C="--coast.on --coast.lines.color red"
WM="--landscape.projection WEBMERCATOR --landscape.path $L/WebMercator_00006_00021_00028_00037_00035.ORTHOIMAGERY.ORTHOPHOTOS.png"

# Part 1 : the landscape in the display projections
glg ov_xyz    --landscape.on
glg ov_latlon --landscape.on --view.projection LATLON --view.fov 30 --view.lon 10
glg ov_polar  --landscape.on --view.projection POLAR_NORTH --view.lat 90 --view.fov 30
glg ov_wm     --landscape.on $WM --view.lat 46.5 --view.lon 2 --view.fov 3 $C
row $F/overview.png 300 $W/ov_xyz.png $W/ov_latlon.png $W/ov_polar.png $W/ov_wm.png

# G1 : width of 2000 and 2001 pixels
glg g1_even --landscape.on --landscape.path $W/w2000.png $C
glg g1_odd  --landscape.on --landscape.path $W/w2001.png $C
row $F/g1_align.png 400 $W/g1_even.png $W/g1_odd.png

# G3 : relief in LATLON
glg g3_flat   --landscape.on --landscape.grid.path $Z --view.projection LATLON --view.lat 30 --view.lon 85 --view.fov 6 $C
glg g3_relief $R --view.projection LATLON --view.lat 30 --view.lon 85 --view.fov 6 $C
row $F/g3_relief.png 400 $W/g3_flat.png $W/g3_relief.png

# G4 : hole at the North Pole
glg g4_xyz   --landscape.on --view.lat 89.9 --view.fov 0.3
glg g4_polar --landscape.on --landscape.color white --landscape.wireframe.on --view.projection POLAR_NORTH --view.lat 90 --view.fov 1.5
row $F/g4_pole.png 400 $W/g4_xyz.png $W/g4_polar.png

# G5 : edges of a 4 x 2 image on 0..40E, 0..20N
glg g5_small --landscape.on --landscape.path $W/small4x2.png --landscape.lonlat.position.lon1 0 \
             --landscape.lonlat.position.lon2 40 --landscape.lonlat.position.lat1 0 --landscape.lonlat.position.lat2 20 \
             --view.lon 20 --view.lat 10 --view.fov 8 --view.projection LATLON --grid.on --grid.color white
row $F/g5_edges.png 400 $W/g5_small.png

# G6 : aliasing, Sahara at 1:1 then enlarged 3 times
glg g6_1 --landscape.on
glg g6_4 --landscape.on --render.width 3200 --render.height 3200
python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (float).reshape (800, 4, 800, 4, 3).mean (axis = (1, 3))
Image.fromarray (a.round ().astype ('uint8')).save (sys.argv[2])
" $W/g6_4.png $W/g6_ref.png
row $F/g6_alias.png 400 $W/g6_1.png:330,170,480,320 $W/g6_ref.png:330,170,480,320

# G8 : 32-bit BMP and WEBMERCATOR with a file name that does not give the tiles
glg g8_bmp32 --landscape.on --landscape.path $W/w2000_32.bmp
glg g8_wm    --landscape.on --landscape.projection WEBMERCATOR $C
row $F/g8_checks.png 400 $W/g8_bmp32.png $W/g8_wm.png

# G9 : the test land_orography
glg g9_oro $R
glg g9_alps $R --view.lat 46 --view.lon 10 --view.fov 4 $C
row $F/g9_orography.png 400 $W/g9_oro.png $W/g9_alps.png

# G10 : dark line along 180 degrees (last column of the image)
glg g10_fiji --landscape.on $C --view.lat -16.5 --view.lon 179.5 --view.fov 0.7 --view.projection MERCATOR
row $F/g10_dateline.png 400 $W/g10_fiji.png

rm -rf $W
