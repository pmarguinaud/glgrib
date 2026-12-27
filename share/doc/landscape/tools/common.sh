# Shared by run.sh and render.sh ; sourced from the top of the source tree
# G : top of the tree, T : tools, D : test data, L : landscape images, W : scratch

G=$(pwd)
T=$G/share/doc/landscape/tools
D=$G/share/glgrib/testdata
L=$G/share/glgrib/landscape
W=${TMPDIR:-/tmp}/glgrib-landscape.$$
mkdir -p $W

# PREFIX : another prefix (default : the tree), e.g. one whose share/glgrib/landscape holds the
# default JPEG when the landscape directory of the tree cannot be written (see FIXES.md, GP9)
export GLGRIB_PREFIX=${PREFIX:-$G}
export MESA_SHADER_CACHE_DISABLE=true

# glg NAME options... : one offscreen frame into $W/NAME.png ; prints exit status, time, peak RSS
glg ()
{
  local n=$1; shift
  rm -rf $W/$n && mkdir -p $W/$n
  (cd $W/$n && /usr/bin/time -f "%e s, peak RSS %M kB" $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png "$@" > out.txt 2>&1)
  local s=$?
  [ -f $W/$n/TEST_0000.png ] && cp $W/$n/TEST_0000.png $W/$n.png
  echo "$n : exit status $s, $(grep -v '^Command' $W/$n/out.txt | tail -1)"
  grep -E 'what\(\)|Cannot|Unknown|terminate' $W/$n/out.txt | head -2 | sed 's/^/    /'
}

# Test images that glgrib reads badly : odd widths, 32-bit BMP, a small 4x2 image
makeImages ()
{
  python3 - $L/Whole_world_-_land_and_oceans_08000.png $W << 'EOF'
import sys
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
src, w = sys.argv[1], sys.argv[2]
im = Image.open (src)
im.crop ((0, 0, 7999, 4000)).save (w + '/w7999.png')
im.resize ((2000, 1000), Image.LANCZOS).save (w + '/w2000.png')
im.resize ((2001, 1000), Image.LANCZOS).save (w + '/w2001.png')
im.resize ((2000, 1000), Image.LANCZOS).convert ('RGBA').save (w + '/w2000_32.bmp')
a = np.zeros ((2, 4, 3), 'uint8')
a[:, 0] = (255, 0, 0); a[:, 1] = (255, 255, 0); a[:, 2] = (0, 255, 0); a[:, 3] = (0, 0, 255)
a[0, :] = a[0, :] // 2
Image.fromarray (a).save (w + '/small4x2.png')
EOF
}

# Builds the probe in $W/probe
makeProbe ()
{
  g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
      -L$G/lib -lglGrib $G/lib/glgrib/backends/egl.so -lOpenGL -lpng -Wl,-rpath,$G/lib:$G/lib/glgrib/backends
}
