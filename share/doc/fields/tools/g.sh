#!/bin/bash
# Usage: tools/g.sh NAME glgrib-options...  (run from the top of the tree)
# Renders one image off screen into $SCRATCH/NAME/TEST_0.png; prints stdout/stderr and the status
top=$(cd $(dirname $0)/../../../.. && pwd)
scratch=${SCRATCH:-${TMPDIR:-/tmp}/glgrib-fields}
name=$1; shift
mkdir -p $scratch/$name
rm -f $scratch/$name/TEST_*.png
cd $top
GLGRIB_PREFIX=$top MESA_SHADER_CACHE_DISABLE=true timeout 300 $top/bin/glgrib --render.backend egl \
  --render.offscreen.on --render.offscreen.format $scratch/$name/TEST_%N.png \
  --render.width ${W:-600} --render.height ${H:-600} "$@" > $scratch/$name/log 2>&1
echo "[$name] status=$?"
cat $scratch/$name/log | grep -v "^$" | head -${LOGN:-8}
