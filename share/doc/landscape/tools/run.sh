#!/bin/bash
# Reproduce the findings of LANDSCAPE.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/landscape/tools/run.sh > share/doc/landscape/tools/run.out 2>&1

set -u
. share/doc/landscape/tools/common.sh

section ()
{
  echo
  echo "### $*"
}

# pixdiff A B : number of pixels that differ
pixdiff ()
{
  python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
b = np.asarray (Image.open (sys.argv[2]).convert ('RGB')).astype (int)
d = np.abs (a - b).max (axis = 2)
print ('    pixels that differ : %d of %d, max difference %d' % ((d > 0).sum (), d.size, d.max ()))
" $1 $2
}

makeProbe
makeImages

section "Machine"
$W/probe limits
uptime

section "G1 : RGB images whose width is not a multiple of 4"
glg even2000 --landscape.on --landscape.path $W/w2000.png
glg odd2001  --landscape.on --landscape.path $W/w2001.png
pixdiff $W/even2000.png $W/odd2001.png
glg odd7999  --landscape.on --landscape.path $W/w7999.png
glg tile5995 --landscape.on --landscape.path "$L/Whole_world_-_land_and_oceans_24000-180-090.png" \
             --landscape.lonlat.position.lon1 -180 --landscape.lonlat.position.lon2 -90
for f in $L/*.png $L/*.bmp
do
  python3 -c "
import sys
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
w, h = Image.open (sys.argv[1]).size
print ('    %-90s %6d x %5d  row of %6d bytes, %s' % (sys.argv[1].split ('/')[-1], w, h, 3 * w,
       'aligned' if (3 * w) % 4 == 0 else 'NOT a multiple of 4'))
" "$f"
done

section "G2 : landscape.flat.on has no effect"
Z=$D/t479/Z.grb
R="--landscape.on --landscape.grid.path $Z --landscape.geometry.height.on --landscape.geometry.height.scale 200 --landscape.geometry.height.path $Z"
glg flat_off $R --landscape.flat.off
glg flat_on  $R --landscape.flat.on
pixdiff $W/flat_off.png $W/flat_on.png

section "G3 : relief in plane projections"
for p in LATLON POLAR_NORTH
do
  glg relief_$p $R --view.projection $p --view.lat 30 --view.lon 85 --view.fov 6
  glg norelief_$p --landscape.on --landscape.grid.path $Z --view.projection $p --view.lat 30 --view.lon 85 --view.fov 6
  pixdiff $W/relief_$p.png $W/norelief_$p.png
done

section "G4 : hole at the poles (first row of the grid)"
# LATLON, centre at 89N then 88.5N, clip at 89.9N : the first drawn row gives the latitude of the edge
for g in default t479
do
  opt=""
  [ $g = t479 ] && opt="--landscape.grid.path $Z"
  for lat in 89 88.5
  do
    glg pole_${g}_$lat --landscape.on $opt --landscape.color red --view.projection LATLON --view.lat $lat --view.lon 0 \
        --view.fov 2 --view.clip.dlat 0.1
  done
  python3 -c "
import sys
import numpy as np
from PIL import Image
def top (f):
  a = np.asarray (Image.open (f).convert ('RGB')).astype (int)
  return np.nonzero (a[:, 400, :].sum (axis = 1) > 0)[0].min ()
y0, y1 = top (sys.argv[1]), top (sys.argv[2])
k = (y0 - y1) / 0.5
print ('    %s grid : %.1f pixels per degree, landscape ends at %.2f N' % (sys.argv[3], k, 89 + (400 - y0) / k))
" $W/pole_${g}_89.png $W/pole_${g}_88.5.png $g
done
python3 -c "
import math
for N in (500, 480):
  # first Gaussian latitude, asymptotic formula of the first zero of J0
  t = 2.404826 / math.sqrt ((N + 0.5) ** 2 + (1 - 4 / math.pi ** 2) / 4)
  print ('    Gaussian grid of %d latitudes : first latitude %.3f N, hole of radius %.3f deg = %.0f km' % (N, 90 - math.degrees (t), math.degrees (t), 6371 * t))
"

section "G5 : texture edges (GL_REPEAT)"
glg small --landscape.on --landscape.path $W/small4x2.png --landscape.lonlat.position.lon1 0 \
          --landscape.lonlat.position.lon2 40 --landscape.lonlat.position.lat1 0 --landscape.lonlat.position.lat2 20 \
          --view.lon 20 --view.lat 10 --view.fov 8 --view.projection LATLON
python3 -c "
import sys
import numpy as np
from PIL import Image
a = np.asarray (Image.open (sys.argv[1]).convert ('RGB')).astype (int)
print ('    left edge (column 2, row 500) :', a[500, 2].tolist (), ' expected red [255, 0, 0]')
print ('    right edge (column 797, row 500) :', a[500, 797].tolist (), ' expected blue [0, 0, 255]')
" $W/small.png

section "G6 : no mipmaps (minification aliasing)"
glg alias1 --landscape.on
glg alias4 --landscape.on --render.width 3200 --render.height 3200
glg alias16 --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_16000.png
glg alias16_4 --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_16000.png --render.width 3200 --render.height 3200
glg prefilt --landscape.on --landscape.path $W/w2000.png
python3 -c "
import sys
import numpy as np
from PIL import Image
w = sys.argv[1]
def ld (n): return np.asarray (Image.open (w + '/' + n + '.png').convert ('RGB')).astype (float)
ref = ld ('alias4').reshape (800, 4, 800, 4, 3).mean (axis = (1, 3))
ref16 = ld ('alias16_4').reshape (800, 4, 800, 4, 3).mean (axis = (1, 3))
m = ref.sum (axis = 2) > 30
for n, r, t in [('alias1', ref, '8000 x 4000 image'), ('alias16', ref16, '16000 x 8000 image'), ('prefilt', ref, '2000 x 1000 image, filtered')]:
  a = ld (n)
  d = np.abs (a - r).max (axis = 2)
  print ('    %-28s RMS difference with a 4x4 supersampled render : %.2f, pixels off by more than 16 : %.1f %%'
         % (t, np.sqrt (((a - r) ** 2)[m].mean ()), 100 * (d[m] > 16).mean ()))
" $W

section "G7 : cost of the image"
for f in black.bmp WebMercator_00006_00021_00028_00026_00035.GEOGRAPHICALGRIDSYSTEMS.PLANIGN.png \
         WebMercator_00006_00021_00028_00037_00035.ORTHOIMAGERY.ORTHOPHOTOS.png \
         Whole_world_-_land_and_oceans_08000.png Whole_world_-_land_and_oceans_12000.png Whole_world_-_land_and_oceans_16000.png
do
  printf "    %-75s" $f
  $W/probe load $L/$f
done
printf "    %-75s" "08000.png, prototype reader (RGB rows read in place)"
$W/probe direct $L/Whole_world_-_land_and_oceans_08000.png
python3 -c "
import sys
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
Image.open (sys.argv[1]).save (sys.argv[2] + '/w8000.jpg', quality = 92)
" $L/Whole_world_-_land_and_oceans_08000.png $W
/usr/bin/time -f "    same image in JPEG (quality 92, $(stat -c %s $W/w8000.jpg) bytes) : djpeg in %e s" djpeg -outfile /dev/null $W/w8000.jpg
echo "    Start of glgrib, one frame (best of 3) :"
for c in "" "--landscape.on" "--landscape.on --landscape.color #0b0b40" "--landscape.on --landscape.path landscape/black.bmp"
do
  for i in 1 2 3
  do
    (cd $W && /usr/bin/time -f "%e %M" $G/bin/glgrib --render.backend egl --render.offscreen.on \
        --render.offscreen.format T_%N.png $c 2>&1 | tail -1)
  done | sort -n | head -1 | awk -v c="$c" '{printf ("      %-55s %5.2f s, peak RSS %4d MB\n", "[" c "]", $1, $2 / 1024)}'
done
python3 -c "
import math
for N in (500, 250, 100):
  n = sum (int (2 * N * math.cos (math.pi * (0.5 - j / (N + 1)))) for j in range (1, N + 1))
  print ('    default grid, number_of_latitudes %3d : %6d points' % (N, n))
"
echo "    Tests of runtest.pl that read each image :"
perl -ne 'next unless (m/=>\s*\x27(.*)\x27/); my $o = $1; next unless ($o =~ m/landscape.on|landscape-\{/);
          my ($p) = ($o =~ m/landscape\.path\s+(\S+)/); ($p) = ($o =~ m/landscape-\{[^}]*--path\s+(\S+)/) unless (defined ($p));
          $p = "(none: --landscape.color)" if ((! defined ($p)) && ($o =~ m/landscape\.color/));
          $p //= "Whole_world_-_land_and_oceans_08000.png (default)"; $p =~ s,.*/,,; $n{$p}++;
          END { printf ("      %4d %s\n", $n{$_}, $_) for (sort { $n{$b} <=> $n{$a} } keys (%n)) }' scripts/runtest.pl

section "G8 : missing checks"
glg nopath  --landscape.on --landscape.geometry.height.on
glg nogrid  --landscape.on --landscape.geometry.height.on --landscape.geometry.height.path $Z
glg short   --landscape.on --landscape.path x
cp $L/white.png $W/WHITE.PNG
glg upper   --landscape.on --landscape.path $W/WHITE.PNG
glg jpeg    --landscape.on --landscape.path $L/Whole_world_-_land_and_oceans_24000.jpg
glg bmp32   --landscape.on --landscape.path $W/w2000_32.bmp
glg wmname  --landscape.on --landscape.projection WEBMERCATOR
python3 -c "
import sys
import numpy as np
from PIL import Image
for n in sys.argv[2:]:
  a = np.asarray (Image.open (sys.argv[1] + '/' + n + '.png').convert ('RGB')).astype (int)
  c = a[200:600, 200:600].reshape (-1, 3)
  print ('    %-6s : %d distinct colours in the centre of the globe, mean %s' % (n, len (np.unique (c, axis = 0)), c.mean (axis = 0).round ().tolist ()))
" $W bmp32 wmname

section "G10 : data files"
du -sh $L/
ls -l $L/ | awk 'NR > 1 {printf ("    %10d  %s\n", $5, $9)}'
python3 -c "
import sys
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
for f in sys.argv[1:]:
  a = np.asarray (Image.open (f)).astype (float)
  print ('    %-40s blue channel, mean of columns 0, 1, -2, -1 :' % f.split ('/')[-1], [round (float (a[:, c, 2].mean ()), 1) for c in (0, 1, -2, -1)])
" $L/Whole_world_-_land_and_oceans_08000.png $L/Whole_world_-_land_and_oceans_12000.png $L/Whole_world_-_land_and_oceans_16000.png
cat $L/Whole_world_-_land_and_oceans_LICENSE.txt
grep -n -A3 "^Files: \*" packaging/debian/copyright | head -4

rm -rf $W
