#!/bin/bash
# NP14 E : a zoom over Brittany in a window (Xvfb), line layers in auto; prints for each read
# its duration and what the frame waited, and writes the final snapshot in $W/win.png
#   share/doc/lines-async/tools/zoom.sh [TOP of the built tree, default: the current directory]
# Needs xvfb-run. Compare win.png with a run of a build without background reads.

set -e

TOP=$(cd ${1:-.} && pwd)
W=${W:-$(mktemp -d)}
cd $W

{
  for f in 40 20 10 5 2 1 0.5 0.25 0.12; do echo "set --view.fov $f"; echo "sleep 1"; done
  for lon in -3 -2 -1 0 1; do echo "set --view.lon $lon"; echo "sleep 1"; done
  echo "snapshot zoom_%N.png"
} > zoom.in

export GLGRIB_PREFIX=$TOP GLGRIB_LINES_LOG=1

timeout 120 xvfb-run -a -s "-screen 0 1280x1024x24" $TOP/bin/glgrib --render.backend glfw \
  --shell.on --shell.script zoom.in \
  --coast.on --coast.lines.resolution auto --border.on --border.lines.resolution auto \
  --departements.on --departements.lines.resolution auto \
  --view.lon -4 --view.lat 48 --view.fov 60 --render.width 800 --render.height 600 > win.log 2>&1

mv -f zoom_0000.png win.png

grep '^Lines:' win.log | awk '{
  for (i = 1; i <= NF; i++) { if ($i == "file") f = $(i+1); if ($i == "read_ms") r = $(i+1); if ($i == "total_ms") t = $(i+1) }
  n = split (f, a, "/");
  printf ("%-28s read %7.1f ms  frame waited %6.1f ms  %s\n", a[n], r, t, ($NF == "background") ? "background" : "in the frame") }'

echo "snapshot: $W/win.png"
