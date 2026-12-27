#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/landscape/tools/check.sh
# Exit status : number of failures

set -u
. share/doc/landscape/tools/common.sh

fail=0

check ()
{
  local what=$1 expected=$2 got=$3
  if [ "$got" == "$expected" ]
  then
    echo "ok     $what"
  else
    echo "FAILED $what : expected '$expected', got '$got'"
    fail=$((fail+1))
  fi
}

# run NAME options... : one frame into $W/NAME.png, output in $W/NAME/out.txt; prints the exit status
run ()
{
  local n=$1; shift
  rm -rf $W/$n && mkdir -p $W/$n
  (cd $W/$n && $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format TEST_%N.png "$@" \
     > out.txt 2>&1)
  local s=$?
  [ -f $W/$n/TEST_0000.png ] && cp $W/$n/TEST_0000.png $W/$n.png
  echo $s
}

# ndiff A B : number of pixels that differ
ndiff ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
b = np.asarray (Image.open (sys.argv[2]).convert ('RGB')).astype (int)
print ((np.abs (a - b).max (axis = 2) > 0).sum ())
" $W/$1.png $W/$2.png
}

# yesno CONDITION (python expression on n)
yesno ()
{
  python3 -c "import sys; n = float (sys.argv[1]); print ('yes' if ($2) else 'no')" "$1"
}

message ()
{
  grep -q "Cannot load landscape : $2" $W/$1/out.txt && echo message || echo "no message"
}

makeImages

Z=$D/t479/Z.grb
R="--landscape.on --landscape.geometry.height.on --landscape.geometry.height.scale 200 --landscape.geometry.height.path $Z"

echo "## G2 : flat.on"
run norelief --landscape.on --landscape.grid.path $Z > /dev/null
run flat_on  $R --landscape.flat.on > /dev/null
run flat_off $R --landscape.flat.off > /dev/null
run relief   $R > /dev/null
check "flat.on draws no relief"                 0   "$(ndiff flat_on norelief)"
check "flat.off draws the relief"               yes "$(yesno $(ndiff flat_off norelief) 'n > 100000')"
check "default (flat.off) draws the relief"     0   "$(ndiff relief flat_off)"

echo "## G3 : no relief in plane projections"
for p in LATLON MERCATOR POLAR_NORTH
do
  V="--view.projection $p --view.lat 30 --view.lon 85 --view.fov 6"
  run relief_$p $R $V > /dev/null
  run norelief_$p --landscape.on --landscape.grid.path $Z $V > /dev/null
  check "$p : relief changes nothing"           0   "$(ndiff relief_$p norelief_$p)"
done

echo "## G4 : poles covered"
for lat in 89 88.5
do
  run pole_$lat --landscape.on --landscape.color red --view.projection LATLON --view.lat $lat --view.lon 0 \
      --view.fov 2 --view.clip.dlat 0.1 > /dev/null
done
top=$(python3 -c "
import sys
import numpy as np
from PIL import Image
def top (f):
  a = np.asarray (Image.open (f).convert ('RGB')).astype (int)
  return np.nonzero (a[:, 400, :].sum (axis = 1) > 0)[0].min ()
y0, y1 = top (sys.argv[1]), top (sys.argv[2])
print ('%.2f' % (89 + (400 - y0) / ((y0 - y1) / 0.5)))
" $W/pole_89.png $W/pole_88.5.png)
check "LATLON : landscape up to the clip (89.9 N)"  89.90 "$top"
for v in "--view.lat 90" "--view.lat -90" "--view.lat 90 --view.projection POLAR_NORTH" "--view.lat -90 --view.projection POLAR_SOUTH"
do
  run polexyz --landscape.on --landscape.color red $v --view.fov 0.5 > /dev/null
  black=$(python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
print ((a[300:500, 300:500].sum (axis = 2) == 0).sum ())
" $W/polexyz.png)
  check "pole, $v : no black pixel"             0   "$black"
done

echo "## G5 : texture edges"
run small --landscape.on --landscape.path $W/small4x2.png --landscape.lonlat.position.lon1 0 \
    --landscape.lonlat.position.lon2 40 --landscape.lonlat.position.lat1 0 --landscape.lonlat.position.lat2 20 \
    --view.lon 20 --view.lat 10 --view.fov 8 --view.projection LATLON > /dev/null
edges=$(python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
print (a[500, 2].tolist (), a[500, 797].tolist ())
" $W/small.png)
check "left edge red, right edge blue"          "[255, 0, 0] [0, 0, 255]" "$edges"

echo "## G6 : mipmaps"
run alias1 --landscape.on > /dev/null
run alias4 --landscape.on --render.width 3200 --render.height 3200 > /dev/null
rms=$(python3 -c "
import sys
import numpy as np
from PIL import Image
w = sys.argv[1]
def ld (n): return np.asarray (Image.open (w + '/' + n + '.png').convert ('RGB')).astype (float)
ref = ld ('alias4').reshape (800, 4, 800, 4, 3).mean (axis = (1, 3))
m = ref.sum (axis = 2) > 30
a = ld ('alias1')
print ('%.2f' % np.sqrt (((a - ref) ** 2)[m].mean ()))
" $W)
check "RMS against a 4x4 supersampled render < 2.5 (master 4.92)" yes "$(yesno $rms 'n < 2.5')"
# The world image rolled by 180 degrees and placed on 0..360E : its edge (where s jumps from 1 to 0)
# crosses Africa and Europe; the picture must be that of the image placed on -180..180E
python3 -c "
import sys
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB'))
Image.fromarray (np.roll (a, a.shape[1] // 2, axis = 1)).save (sys.argv[2])
" $L/Whole_world_-_land_and_oceans_08000.png $W/rolled.png
run seam --landscape.on --landscape.path $W/rolled.png --landscape.lonlat.position.lon1 0 \
    --landscape.lonlat.position.lon2 360 --view.lon 0 --view.lat 10 > /dev/null
run noseam --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_08000.png --view.lon 0 --view.lat 10 > /dev/null
seam=$(python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
b = np.asarray (Image.open (sys.argv[2]).convert ('RGB')).astype (int)
print (np.abs (a - b).max ())
" $W/seam.png $W/noseam.png)
check "image edge across Africa : same picture (max difference <= 4)" yes "$(yesno $seam 'n <= 4')"

echo "## G7 : cost of the image"
makeProbe
rss=$($W/probe load $L/Whole_world_-_land_and_oceans_08000.png | sed -n 's/.*peak RSS of decoding *\([0-9]*\) MB.*/\1/p')
check "decoding of the default image : peak RSS < 120 MB (master 214)" yes "$(yesno $rss 'n < 120')"
cat > $W/reload.in << 'EOF'
set --landscape.on
set --landscape.scale 0.99
set --landscape.wireframe.on
set --landscape.lonlat.position.lon1 -179
close
EOF
n=$(cd $W && strace -f -e trace=openat -o $W/strace.txt $G/bin/glgrib $W/reload.in > /dev/null 2>&1; \
    grep -c "Whole_world_-_land_and_oceans_08000.jpg" $W/strace.txt)
check "shell : 4 set --landscape..., image read once" 1 "$n"

echo "## G8 : checks"
check "height.on without height.path : exit 0" 0 "$(run nopath --landscape.on --landscape.geometry.height.on)"
check "height.on without height.path : message" message "$(message nopath 'Landscape relief needs')"
check "height.path without grid.path : relief"  0 "$(run nogrid $R --landscape.grid.path $Z > /dev/null; ndiff nogrid relief)"
check "path shorter than .png : exit 0" 0 "$(run short --landscape.on --landscape.path x)"
check "path shorter than .png : message" message "$(message short 'Unknown image format')"
cp $L/white.png $W/WHITE.PNG
run upper --landscape.on --landscape.path $W/WHITE.PNG > /dev/null
run lower --landscape.on --landscape.path $L/white.png > /dev/null
check "WHITE.PNG read like white.png" 0 "$(ndiff upper lower)"
check "JPEG : exit 0" 0 "$(run jpeg --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_24000.jpg)"
check "JPEG : message" message "$(message jpeg "Image is too large to be used as a texture")"
check "WEBMERCATOR, bad file name : exit 0" 0 "$(run wmname --landscape.on --landscape.projection WEBMERCATOR)"
check "WEBMERCATOR, bad file name : message" message "$(message wmname 'Web Mercator image name')"
check "lon1 = lon2 : message" message "$(run lon --landscape.on --landscape.lonlat.position.lon1 10 \
                                         --landscape.lonlat.position.lon2 10 > /dev/null; message lon 'Landscape position')"
check "lat1 = lat2 : message" message "$(run lat --landscape.on --landscape.lonlat.position.lat1 10 \
                                         --landscape.lonlat.position.lat2 10 > /dev/null; message lat 'Landscape position')"
grib_set -s bitsPerValue=0 -d 100 $Z $W/const.grb
run const --landscape.on --landscape.geometry.height.on --landscape.geometry.height.path $W/const.grb \
    --landscape.geometry.height.scale 0 > /dev/null
check "constant height field : no relief, no NaN" 0 "$(ndiff const norelief)"
check "missing grid file : exit 0" 0 "$(run nofile --landscape.on --landscape.grid.path $W/none.grb)"
check "missing grid file : message" message "$(message nofile '')"

echo "## G11 : code"
check "header Landscape.h"                     yes "$([ -f include/glGrib/Landscape.h ] && [ ! -f include/glGrib/LandScape.h ] && echo yes)"
check "LANDSCAPE.fs : no IX, IY, PI, getColorLATLON" 0 \
      "$(grep -c -E 'int IX =|int IY =|\bPI\b|getColorLATLON' src/glGrib/shaders/src/LANDSCAPE.fs)"
check "help of path"                           1   "$($G/bin/glgrib --help-long --landscape 2>&1 | grep -A1 'landscape.path ' | grep -c 'PNG or BMP')"
run resolve --landscape.on --landscape.grid.path testdata/t479/Z.grb --landscape.geometry.height.on \
    --landscape.geometry.height.scale 200 --landscape.geometry.height.path testdata/t479/Z.grb > /dev/null
check "grid.path and height.path resolved like path" 0 "$(ndiff resolve relief)"

echo "## G-a : landscape.uniform.on"
run ga_image --landscape.on > /dev/null
run ga_color --landscape.on --landscape.color red > /dev/null
run ga_uniform --landscape.on --landscape.color red --landscape.uniform.on > /dev/null
run ga_coloroff --landscape.on --landscape.color red --landscape.uniform.off > /dev/null
run ga_black --landscape.on --landscape.uniform.on > /dev/null
check "color alone implies uniform.on"          0   "$(ndiff ga_color ga_uniform)"
check "uniform.on draws in the colour"          yes "$(yesno $(ndiff ga_uniform ga_image) 'n > 10000')"
check "color with uniform.off draws the image"  0   "$(ndiff ga_coloroff ga_image)"
check "uniform.on with #00000000 is uniform"    yes "$(yesno $(ndiff ga_black ga_image) 'n > 10000')"

echo "## GP11 : height.scale is an exaggeration factor of heights in metres"
# Constant height fields : 0 m (sea level) and a / 1000 m
grib_set -s paramId=3008 -d 0 $Z $W/Z0.grb
grib_set -s paramId=3008 -d 6371.229 $Z $W/Zk.grb
# radius NAME : radius in pixels of the non-black disc (half its width)
radius ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
x = np.nonzero ((a.max (axis = 2) > 0).any (axis = 0))[0]
print ('%.2f' % ((x.max () - x.min () + 1) / 2))
" $W/$1.png
}
# roughness NAME : mean absolute Laplacian of the brightness in the central quarter of the image
roughness ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('L')).astype (float)
n = a.shape[0]
c = a[n//4:3*n//4,n//4:3*n//4]
l = np.abs (4 * c[1:-1,1:-1] - c[:-2,1:-1] - c[2:,1:-1] - c[1:-1,:-2] - c[1:-1,2:])
print ('%.2f' % l.mean ())
" $W/$1.png
}
U="--landscape.on --landscape.uniform.on --landscape.color white --landscape.grid.path $Z --landscape.geometry.height.on"
run gp_flat $U --landscape.geometry.height.path $Z --landscape.flat.on --view.fov 30 > /dev/null
run gp_sea  $U --landscape.geometry.height.path $W/Z0.grb --view.fov 30 > /dev/null
run gp_k    $U --landscape.geometry.height.path $W/Zk.grb --landscape.geometry.height.scale 100 --view.fov 30 > /dev/null
# r = 1 + 100 * (a / 1000) / a = 1.1 ; camera at distance 6 : apparent radius ratio tan (asin (1.1 / 6)) / tan (asin (1 / 6))
expected=$(python3 -c "import math; print ('%.3f' % (math.tan (math.asin (1.1 / 6)) / math.tan (math.asin (1 / 6))))")
check "sea level (h = 0) at radius 1"            0   "$(ndiff gp_sea gp_flat)"
check "radius 1.1 for h = a / 1000, factor 100"  yes "$(python3 -c "print ('yes' if abs ($(radius gp_k) / $(radius gp_flat) - $expected) < 0.003 else 'no')")"
F="--field[0].path $Z --field[0].palette.colors white white --field[0].palette.values -1000 10000 --view.fov 30 --field[0].geometry.height.on"
run gp_field $F --field[0].geometry.height.path $W/Zk.grb --field[0].geometry.height.scale 100 > /dev/null
check "a field and the landscape agree"          yes "$(python3 -c "print ('yes' if abs ($(radius gp_field) - $(radius gp_k)) <= 1.5 else 'no')")"
run gp_light   $U --landscape.geometry.height.path $Z --scene.light.on --view.lon 80 --view.lat 30 > /dev/null
run gp_light0  $U --landscape.geometry.height.path $W/Z0.grb --scene.light.on --view.lon 80 --view.lat 30 > /dev/null
check "relief shading visible (roughness x 5)"   yes "$(python3 -c "print ('yes' if $(roughness gp_light) > 5 * $(roughness gp_light0) else 'no')")"
check "default factor 50"                        1   "$($G/bin/glgrib --help-long --landscape 2>&1 | grep -A1 'landscape.geometry.height.scale' | grep -c '50')"

echo "## GP9 : JPEG images"
# The default JPEG is not in the main tree's landscape directory (symlink) : JPG gives its path
JPG=${JPG:-$GLGRIB_PREFIX/share/glgrib/landscape/Whole_world_-_land_and_oceans_08000.jpg}
PNG=$L/Whole_world_-_land_and_oceans_08000.png
check "default path is the JPEG"                 1   "$($G/bin/glgrib --help-long --landscape 2>&1 | grep -A1 'landscape.path ' | grep -c 'Whole_world_-_land_and_oceans_08000.jpg')"
check "help of path mentions JPEG"               1   "$($G/bin/glgrib --help-long --landscape 2>&1 | grep -A1 'landscape.path ' | grep -c 'JPEG, PNG or BMP')"
check "JPEG file : 8000x4000"                    "8000x4000" "$(identify -format '%wx%h' $JPG)"
# Same picture with the PNG and the JPEG : pixels within JPEG tolerance
run gp9_png --landscape.on --landscape.path $PNG > /dev/null
run gp9_jpg --landscape.on --landscape.path $JPG > /dev/null
check "PNG and JPEG images close (mean < 3, 99th percentile < 20)" yes "$(python3 -c "
import numpy as np
from PIL import Image
a = np.asarray (Image.open ('$W/gp9_png.png').convert ('RGB')).astype (int)
b = np.asarray (Image.open ('$W/gp9_jpg.png').convert ('RGB')).astype (int)
d = np.abs (a - b).max (axis = 2)
print ('yes' if (d.mean () < 3) and (np.percentile (d, 99) < 20) else 'no')
")"
# A JPEG with another extension is recognized by its magic number
cp $JPG $W/world.img
run gp9_magic --landscape.on --landscape.path $W/world.img > /dev/null
check "JPEG recognized by its magic number"      0   "$(ndiff gp9_magic gp9_jpg)"
# Decoded pixels against the PNG : a few points of a small image
convert $PNG -resize 400x200 $W/small.png
convert $W/small.png -quality 92 $W/small.jpg
run gp9_small --landscape.on --landscape.path $W/small.jpg > /dev/null
check "small JPEG drawn"                          yes "$(yesno $(ndiff gp9_small gp9_jpg) 'n < 400000')"
check "24000.jpg : clear error message"          message "$(run big --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_24000.jpg > /dev/null; grep -q 'too large to be used as a texture (24000x12000' $W/big/out.txt && echo message || echo 'no message')"
check "24000.jpg : refused before decoding (< 2 s)" yes "$(s=$(date +%s.%N); run big2 --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_24000.jpg > /dev/null; python3 -c "print ('yes' if $(date +%s.%N) - $s < 2 else 'no')")"
check "corrupted JPEG : error, no crash"         message "$(head -c 100000 $JPG > $W/cut.jpg; run cut --landscape.on --landscape.path $W/cut.jpg > /dev/null; grep -q -E 'JPEG|Premature' $W/cut/out.txt && echo message || echo 'no message')"
# Load time : JPEG faster than PNG
t_png=$(cd $W && /usr/bin/time -f %e $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format tp.png --landscape.on --landscape.path $PNG 2>&1 >/dev/null | tail -1)
t_jpg=$(cd $W && /usr/bin/time -f %e $G/bin/glgrib --render.backend egl --render.offscreen.on --render.offscreen.format tj.png --landscape.on --landscape.path $JPG 2>&1 >/dev/null | tail -1)
echo "       run time : PNG $t_png s, JPEG $t_jpg s"
check "JPEG loads faster than PNG"               yes "$(python3 -c "print ('yes' if $t_jpg < $t_png else 'no')")"

echo "## G11 : Web Mercator texture coordinates in double precision"
# The webmercator test shows the same picture as before (within 3 %) : see FIXES.md, render comparison.
# Level 18 tiles of stripes seen with a field of view of 0.7 tile : the edges of the stripes must
# be on a regular grid (with float metres they were 1 to 31 m off ; a texel is 0.3 to 0.5 m), and the
# tile centred on the view, its centre (10 to 12 m off with float metres, 1 to 2 m now : most likely the camera)
wmtile ()
{
  local n=$1 lon=$2 lat=$3 l=$4 f lonc latc fov v e worst=0 c
  read f lonc latc <<< $(python3 $T/wmtile.py make $W $lon $lat $l)
  fov=$(python3 -c "import math; print (math.degrees (2 * math.atan (0.7 * 2 * math.pi * math.cos (math.radians ($latc)) / 2**$l / 5)))")
  for v in v h
  do
    run $n$v --landscape.on --landscape.projection WEBMERCATOR --landscape.path $f.$v.png \
        --view.lon $lonc --view.lat $latc --view.fov $fov > /dev/null
    e=$(python3 $T/wmtile.py measure $W/$n$v.png $v $latc $l)
    worst=$(python3 -c "print (max ($worst, $e))")
  done
  c=$(python3 $T/wmtile.py centre $W/${n}v.png $latc $l)
  echo $worst $c
}
for loc in "2.35 48.85" "138.6 -34.9" "-120.3 70.2"
do
  read e c <<< $(wmtile wm18 $loc 18)
  echo "       level 18 at $loc : stripes $e m, centre $c m"
  check "level 18 at $loc : stripes within 0.25 m of a regular grid" yes "$(yesno $e 'n < 0.25')"
  check "level 18 at $loc : centre within 3 m of the view" yes "$(yesno $c 'n < 3')"
done
read e c <<< $(wmtile wm20 2.35 48.85 20)
check "level 20 : stripes within 0.06 m of a regular grid ($e m)" yes "$(yesno $e 'n < 0.06')"
# The whole Earth at level 0 : west red (bottom) and yellow (top), east blue and cyan, around the date line too
python3 -c "
import numpy as np
from PIL import Image
a = np.zeros ((256, 256, 3), 'uint8'); a[:, :128] = (255, 0, 0); a[:, 128:] = (0, 0, 255); a[:128, :, 1] = 255
Image.fromarray (a).save ('$W/WebMercator_00000_00000_00000_00000_00000.png')
"
run wm0 --landscape.on --landscape.projection WEBMERCATOR --landscape.path $W/WebMercator_00000_00000_00000_00000_00000.png \
    --view.lon 0 --view.lat 30 > /dev/null
run wm180 --landscape.on --landscape.projection WEBMERCATOR --landscape.path $W/WebMercator_00000_00000_00000_00000_00000.png \
    --view.lon 180 --view.lat 30 > /dev/null
pix ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB'))
print (' '.join ('%d,%d,%d' % tuple (a[y, x]) for (x, y) in ((250, 300), (550, 300), (250, 680), (550, 680))))
" $W/$1.png
}
check "level 0, centre lon 0 : yellow, cyan, red, blue"   "255,255,0 0,255,255 255,0,0 0,0,255" "$(pix wm0)"
check "level 0, centre lon 180 : cyan, yellow, blue, red" "0,255,255 255,255,0 0,0,255 255,0,0" "$(pix wm180)"

echo "## G8 : RGB or RGBA from the image file"
# Left half red and opaque, right half blue and transparent (alpha 0) : drawn black on the black background
python3 - $W << 'EOF2'
import sys
import struct
import numpy as np
from PIL import Image
w = sys.argv[1]
a = np.zeros ((128, 256, 4), 'uint8')
a[:, :128] = (255, 0, 0, 255)
a[:, 128:] = (0, 0, 255, 0)
Image.fromarray (a, 'RGBA').save (w + '/f_rgba.png')
Image.fromarray (a[..., :3].copy (), 'RGB').save (w + '/f_rgb.png')
Image.fromarray (a, 'RGBA').save (w + '/f_rgba32.bmp')          # 32 bits, BI_RGB, alpha in the fourth byte
Image.fromarray (a[..., :3].copy (), 'RGB').save (w + '/f_rgb24.bmp')
p = Image.fromarray (a[..., :3].copy (), 'RGB').convert ('P')
tr = [255] * 256
tr[int (np.asarray (p)[0, 200])] = 0
p.save (w + '/f_pal_trns.png', transparency = bytes (tr))       # palette and tRNS
g = np.zeros ((128, 256, 2), 'uint8'); g[:, :128] = (255, 255); g[:, 128:] = (100, 0)
Image.fromarray (g, 'LA').save (w + '/f_la.png')                # grey and alpha
# 32 bits, BI_RGB, fourth byte 0 everywhere (BGRX : opaque)
px = a[::-1, :, [2, 1, 0, 3]].copy (); px[..., 3] = 0
data = px.tobytes ()
hdr = b'BM' + struct.pack ('<IHHI', 54 + len (data), 0, 0, 54) \
    + struct.pack ('<IiiHHIIiiII', 40, 256, 128, 1, 32, 0, len (data), 2835, 2835, 0, 0)
open (w + '/f_rgbx32.bmp', 'wb').write (hdr + data)
EOF2
convert $W/f_rgba.png $W/f_rgba_v5.bmp                         # BITMAPV5HEADER, BI_BITFIELDS, alpha mask
# colours of the left and right halves of the globe
lr ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB'))
print ('%d,%d,%d %d,%d,%d' % (tuple (a[400, 250]) + tuple (a[400, 550])))
" $W/$1.png
}
for f in rgb.png rgb24.bmp rgbx32.bmp rgba.png rgba32.bmp rgba_v5.bmp pal_trns.png la.png
do
  run f_${f/./_} --landscape.on --landscape.path $W/f_$f > /dev/null
done
check "AUTO : RGB PNG opaque"                           "255,0,0 0,0,255" "$(lr f_rgb_png)"
check "AUTO : 24-bit BMP opaque, same picture"          0 "$(ndiff f_rgb24_bmp f_rgb_png)"
check "AUTO : 32-bit BMP, fourth byte 0, opaque"        0 "$(ndiff f_rgbx32_bmp f_rgb_png)"
check "AUTO : RGBA PNG transparent"                     "255,0,0 0,0,0" "$(lr f_rgba_png)"
check "AUTO : 32-bit BMP with alpha (BI_RGB), same"     0 "$(ndiff f_rgba32_bmp f_rgba_png)"
check "AUTO : 32-bit BMP with alpha mask (V5), same"    0 "$(ndiff f_rgba_v5_bmp f_rgba_png)"
check "AUTO : palette PNG with tRNS, same"              0 "$(ndiff f_pal_trns_png f_rgba_png)"
check "AUTO : grey and alpha PNG transparent"           "255,255,255 0,0,0" "$(lr f_la_png)"
run f_rgba_png_rgb --landscape.on --landscape.path $W/f_rgba.png --landscape.format RGB > /dev/null
run f_rgba_bmp_rgb --landscape.on --landscape.path $W/f_rgba_v5.bmp --landscape.format RGB > /dev/null
run f_rgb_png_rgba --landscape.on --landscape.path $W/f_rgb.png --landscape.format RGBA > /dev/null
run f_rgb_bmp_rgba --landscape.on --landscape.path $W/f_rgb24.bmp --landscape.format RGBA > /dev/null
run f_rgba_png_rgba --landscape.on --landscape.path $W/f_rgba.png --landscape.format RGBA > /dev/null
check "RGB : alpha of a PNG dropped"                    0 "$(ndiff f_rgba_png_rgb f_rgb_png)"
check "RGB : alpha of a BMP dropped (was ignored)"      0 "$(ndiff f_rgba_bmp_rgb f_rgb_png)"
check "RGBA : PNG without alpha opaque"                 0 "$(ndiff f_rgb_png_rgba f_rgb_png)"
check "RGBA : BMP without alpha opaque"                 0 "$(ndiff f_rgb_bmp_rgba f_rgb_png)"
check "RGBA : PNG with alpha, as AUTO"                  0 "$(ndiff f_rgba_png_rgba f_rgba_png)"
check "default format AUTO"                             1 "$($G/bin/glgrib --help-long --landscape 2>&1 | grep 'landscape.format ' | grep -c 'AUTO')"

echo "## Q10, Q9 : height fields neither in metres nor geopotential : warning, scaled from their minimum"
# The orography of the tests (in m since Q12) with the units of a temperature, a height and a geopotential,
# and with units unknown (discipline, category and number 255 and the hybrid level of the file before Q12)
grib_set -s paramId=130 $Z $W/ZK.grb
grib_set -s paramId=3008 $Z $W/Zm.grb
grib_set -s paramId=129 $Z $W/Zz.grb
grib_set -s discipline=255,parameterCategory=255,parameterNumber=255,typeOfFirstFixedSurface=105 $Z $W/Zu.grb
# nwarn NAME : number of height unit warnings in the output of NAME
nwarn ()
{
  grep -c '^Warning: height field .* scaled from its minimum$' $W/$1/out.txt
}
H="--landscape.on --landscape.grid.path $Z --landscape.geometry.height.on --landscape.geometry.height.path"
run q_land_K $H $W/ZK.grb > /dev/null
run q_land_u $H $W/Zu.grb > /dev/null
run q_land_Z $H $Z > /dev/null
run q_land_m $H $W/Zm.grb > /dev/null
run q_land_z $H $W/Zz.grb > /dev/null
check "landscape, units K : one warning"                1 "$(nwarn q_land_K)"
check "warning names the field and its units"           1 "$(grep -c "^Warning: height field SFX.ZS in units 'K', scaled from its minimum$" $W/q_land_K/out.txt)"
check "landscape, units unknown : one warning"          1 "$(nwarn q_land_u)"
check "landscape, units m : no warning"                 0 "$(nwarn q_land_m)"
check "landscape, geopotential : no warning"            0 "$(nwarn q_land_z)"
check "landscape, test orography (m since Q12) : none"  0 "$(nwarn q_land_Z)"
run q_field_K --field[0].path $W/ZK.grb --field[0].geometry.height.on > /dev/null
run q_field_m --field[0].path $W/Zm.grb --field[0].geometry.height.on > /dev/null
run q_field_z --field[0].path $W/Zz.grb --field[0].geometry.height.on > /dev/null
check "field as its own height, units K : one warning"  1 "$(nwarn q_field_K)"
check "field as its own height, units m : no warning"   0 "$(nwarn q_field_m)"
check "field as its own height, geopotential : none"    0 "$(nwarn q_field_z)"
run q_hpath_K --field[0].path $W/Zz.grb --field[0].geometry.height.on --field[0].geometry.height.path $W/ZK.grb > /dev/null
run q_hpath_m --field[0].path $W/ZK.grb --field[0].geometry.height.on --field[0].geometry.height.path $W/Zm.grb > /dev/null
check "field, height.path in K : one warning"           1 "$(nwarn q_hpath_K)"
check "field in K, height.path in m : no warning"       0 "$(nwarn q_hpath_m)"
C="--field[0].type contour --field[0].geometry.height.on --field[0].path"
run q_cont_K $C $W/ZK.grb > /dev/null
run q_cont_m $C $W/Zm.grb > /dev/null
run q_cont_z $C $W/Zz.grb > /dev/null
check "contour, units K : one warning"                  1 "$(nwarn q_cont_K)"
check "contour, units m : no warning"                   0 "$(nwarn q_cont_m)"
check "contour, geopotential : no warning"              0 "$(nwarn q_cont_z)"

echo "## Q9 : heights neither in metres nor geopotential scaled from their minimum"
# Zs.grb : the orography minus its minimum (-109.5 m), in m : its lowest point is at sea level
# (missing values, the sea of this field, kept)
grib_get_data -m MISS -F %.4f $W/Zm.grb | awk 'NR > 1 { v[NR-1] = ($3 == "MISS") ? 9999 : $3 + 109.5 }
  END { printf "set bitmapPresent = 1;\nset missingValue = 9999;\nset values = {";
        for (i = 1; i < NR; i++) printf "%s%.4f", (i > 1 ? "," : ""), v[i]; print "};\nwrite;" }' > $W/shift.rules
grib_filter -o $W/Zs.grb $W/shift.rules $W/Zm.grb
# A constant field of 300 K and of 300 m
grib_set -d 300 $W/ZK.grb $W/ZK300.grb
grib_set -d 300 $W/Zm.grb $W/Zm300.grb
check "Z - min in m : minimum 0"                        "0 6099.83" "$(grib_get -p minimum,maximum $W/Zs.grb)"
run q_land_s $H $W/Zs.grb > /dev/null
run q_land_K300 $H $W/ZK300.grb > /dev/null
run q_land_m300 $H $W/Zm300.grb > /dev/null
run q_land_0 --landscape.on --landscape.grid.path $Z > /dev/null
# (Zs.grb is Z + 109.5 rounded to 0.1 mm and packed again : a pixel may differ)
check "landscape, units K : lowest point at radius 1 (as Z - min in m, <= 5 pixels)" yes "$(yesno $(ndiff q_land_K q_land_s) 'n <= 5')"
check "landscape, units unknown : same"                 yes "$(yesno $(ndiff q_land_u q_land_s) 'n <= 5')"
check "landscape, constant 300 K : on the sphere (as no relief)" 0 "$(ndiff q_land_K300 q_land_0)"
check "landscape, constant 300 m : above the sphere"    yes "$(yesno $(ndiff q_land_m300 q_land_0) 'n > 10000')"
check "landscape, units m : sea level at radius 1 (Z and Z - min differ)" yes "$(yesno $(ndiff q_land_m q_land_s) 'n > 1000')"
check "landscape, geopotential : sea level at radius 1 (Z / g and Z - min differ)" yes "$(yesno $(ndiff q_land_z q_land_s) 'n > 1000')"
F="--field[0].path $W/Zm.grb --field[0].geometry.height.on --field[0].geometry.height.path"
run q_hpath_s $F $W/Zs.grb > /dev/null
run q_hpath_K2 $F $W/ZK.grb > /dev/null
run q_hpath_m2 $F $W/Zm.grb > /dev/null
check "field, height.path in K : same as Z - min in m"  0 "$(ndiff q_hpath_K2 q_hpath_s)"
check "field, height.path in m : sea level kept (differs)" yes "$(yesno $(ndiff q_hpath_m2 q_hpath_s) 'n > 1000')"
# (same palette for both : user_pref.off, the K field would get the palette of temperatures)
O="--field[0].user_pref.off --field[0].palette.name topo --field[0].geometry.height.on --field[0].path"
run q_own_K $O $W/ZK.grb > /dev/null
run q_own_s $O $W/Zs.grb > /dev/null
check "field as its own height in K : same as Z - min in m (<= 5 pixels)" yes "$(yesno $(ndiff q_own_K q_own_s) 'n <= 5')"
V="--field[0].type VECTOR --field[0].path $D/wind+temp/t0224/S105WIND.U.PHYS.grb $D/wind+temp/t0224/S105WIND.V.PHYS.grb --field[0].geometry.height.on --field[0].geometry.height.scale 42600"
run q_vec $V > /dev/null
check "vector field as its own height (m s**-1) : one warning" 1 "$(nwarn q_vec)"
C2="--field[0].type contour --field[0].path $W/Zm.grb --field[0].geometry.height.on --field[0].geometry.height.path"
run q_cont_s $C2 $W/Zs.grb > /dev/null
run q_cont_K2 $C2 $W/ZK.grb > /dev/null
run q_cont_m2 $C2 $W/Zm.grb > /dev/null
check "contour, height.path in K : same as Z - min in m" 0 "$(ndiff q_cont_K2 q_cont_s)"
check "contour, height.path in m : sea level kept (differs)" yes "$(yesno $(ndiff q_cont_m2 q_cont_s) 'n > 100')"

echo "## Q12 : units of the test orographies"
# Q12 rewrote the headers of t479/Z.grb and t1798/Z.grb : orography (paramId 228002) in m, values unchanged
for z in $D/t479/Z.grb $D/t1798/Z.grb
  do
    check "$(basename $(dirname $z))/Z.grb : orography in m"  "228002 orog m surface" "$(grib_get -p paramId,shortName,units,typeOfLevel $z)"
  done
check "t479/Z.grb with units unknown : the file before Q12 (4 bytes differ)" 4 "$(cmp -l $Z $W/Zu.grb | wc -l)"
check "landscape, test orography in m : sea level at radius 1 (as units m)" 0 "$(ndiff q_land_Z q_land_m)"

echo
echo "$fail failure(s)"
[ -z "${KEEP:-}" ] && rm -rf $W
exit $fail
