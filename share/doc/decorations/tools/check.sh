#!/bin/bash
# Check the fixes of FIXES.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/decorations/tools/check.sh
# Needs ImageMagick (convert, compare). Exit status : number of failures

set -u

G=$(pwd)
T=$G/share/doc/decorations/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-decorations-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib -lOpenGL -Wl,-rpath,$G/lib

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

# render NAME OPTIONS... : one image in $W/NAME.png; exit status in $W/NAME.status, output in $W/NAME.txt
render ()
{
  local name=$1
  shift
  mkdir -p $W/$name
  (cd $W/$name && timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png --render.width 400 --render.height 400 "$@" > ../$name.txt 2>&1)
  echo $? > $W/$name.status
  cp $W/$name/TEST_0000.png $W/$name.png 2> /dev/null
}

status ()
{
  cat $W/$1.status
}

# same A B : same or different pixels
same ()
{
  local n=$(compare -metric AE $W/$1.png $W/$2.png null: 2>&1)
  [ "$n" == "0" ] && echo same || echo different
}

# Missing and extra ticks of all sides
missing ()
{
  $W/probe ticks "$@" | awk '{m += $9 + $11} END {print m}'
}

# Missing ticks only (a tick may fall on the edge of the map, where the exact search does not sample)
missingonly ()
{
  $W/probe ticks "$@" | awk '{m += $9} END {print m}'
}

TK="--ticks.labels.on --ticks.N.dlon 5 --ticks.S.dlon 5 --ticks.E.dlat 5 --ticks.W.dlat 5 --view.fov 10"

echo "## D1 : ticks where the latitude decreases"
check "POLAR_SOUTH : no tick missing"            0 "$(missing --view.projection POLAR_SOUTH --view.lat -60 --view.lon 10 $TK)"
check "POLAR_SOUTH : 6 ticks on side W"          6 "$($W/probe ticks --view.projection POLAR_SOUTH --view.lat -60 --view.lon 10 $TK | awk '$2 == "W" {print $7+0}')"
check "XYZ roll 180 : no tick missing"           0 "$(missing --view.projection XYZ --view.lat 50 --view.lon 10 --view.roll 180 $TK)"
check "XYZ lat 85 : no tick missing"             0 "$(missing --view.projection XYZ --view.lat 85 --view.lon 10 $TK)"
check "POLAR_NORTH : no tick missing"            0 "$(missing --view.projection POLAR_NORTH --view.lat 60 --view.lon 10 $TK)"

echo "## D2 : ticks near the corners and the limb"
check "LATLON 400x400 : no tick missing"         0 "$(missing --view.projection LATLON --view.lat 50 --view.lon 10 $TK)"
check "LATLON 1600x300 : no tick missing"        0 "$(missing --view.projection LATLON --view.lat 50 --view.lon 10 --render.width 1600 --render.height 300 $TK)"
check "XYZ 1600x300 (limb) : no tick missing"    0 "$(missing --view.projection XYZ --view.lat 50 --view.lon 10 --render.width 1600 --render.height 300 $TK)"
check "MERCATOR 1600x300 : no tick missing"      0 "$(missingonly --view.projection MERCATOR --view.lat 50 --view.lon 10 --render.width 1600 --render.height 300 $TK)"

echo "## D3 : tick label format"
i=0
for f in "%s" "%d" "%n" "abc" "%f %f"
do
  i=$((i+1))
  render fmtbad$i --view.projection LATLON --ticks.labels.on --ticks.labels.format "$f"
  check "format '$f' rejected" "1" "$(status fmtbad$i)"
done
i=0
for f in "%40.30f" "%.0f" "%+06.2f" "%.1f deg"
do
  i=$((i+1))
  render fmtok$i --view.projection LATLON --ticks.labels.on --ticks.labels.format "$f"
  check "format '$f' accepted" "0" "$(status fmtok$i)"
done
check "label with %+.30f : 30 decimals"          1 \
      "$($W/probe labels --view.projection LATLON --ticks.labels.format %+.30f | awk '$2 == "N" {print $4}' | grep -cE '^\[[-+][0-9]+\.[0-9]{30}\]$')"

echo "## D4 : leading spaces"
check "%8.0f : no label starts with a space"     0 "$($W/probe labels --view.projection LATLON --ticks.labels.format %8.0f | grep -c '\[ ')"

echo "## D5 : shell set --ticks.labels.format"
cat > $W/ticks.cmd << 'EOF'
snapshot
set --ticks.labels.format %+08.3f
snapshot
close
EOF
mkdir -p $W/d5
(cd $W/d5 && timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on --landscape.on \
   --view.projection LATLON --ticks.labels.on --ticks.labels.format %.0f \
   --shell.on --shell.script $W/ticks.cmd > out.txt 2>&1)
for i in 0 1
do
  convert $W/d5/snapshot_000$i.png -crop 800x40+0+0 +repage $W/top$i.png
done
check "labels changed by set"                    different "$(same top0 top1)"

echo "## D7 : depth of the grid and of the domain frame in plane projections"
F="--landscape.on --field[0].path $D/t1198c2.2/N.grb --field[0].scale 1.03"
render g0 $F --view.projection LATLON
render g1 $F --view.projection LATLON --grid.on --grid.scale 1.05 --grid.color red
check "LATLON : grid at 1.05 drawn over a field at 1.03" different "$(same g0 g1)"
FR="--field[0].path $D/aro2.5/SURFTEMPERATURE.grb --field[0].palette.colors black black \
    --field[0].geometry.frame.on --field[0].geometry.frame.width 10 --field[0].geometry.frame.color2 white \
    --view.lat 46.5 --view.lon 2 --view.fov 6 --render.width 500 --render.height 500"
white ()
{
  convert $W/$1.png -crop 1x40+250+80 +repage -threshold 50% txt:- | grep -c '#FFFFFF'
}
render fr_hidden $FR --field[0].scale 1.01 --view.projection LATLON
check "LATLON : frame of a field at 1.01 visible" yes "$([ $(white fr_hidden) -ge 9 ] && echo yes || echo no)"

echo "## D8 : grid labels in XYZ"
render l0 $F --grid.on --grid.scale 1.05
render l1 $F --grid.on --grid.scale 1.05 --grid.labels.on --grid.labels.font.color.foreground red
check "XYZ : labels drawn over a field"          different "$(same l0 l1)"

echo "## D9 : label of the southernmost parallel"
for r in 9 18 7
do
  check "resolution $r : every parallel has a label" "" "$($W/probe grid --grid.resolution $r | sed -n 's/.*parallels without label ://p' | tr -d ' ')"
done

echo "## D12 : grid and ticks spacing checked"
i=0
for v in "--grid.resolution 0" "--grid.resolution -3" "--grid.points 0" "--grid.interval 0" "--grid.dash_length 0" \
         "--ticks.N.dlon 0" "--ticks.E.dlat -10"
do
  i=$((i+1))
  render sp$i --grid.on --ticks.labels.on $v
  check "$v rejected" "1" "$(status sp$i)"
done
render sp_ok --grid.on --grid.resolution 2 --grid.points 2 --grid.interval 1
check "--grid.resolution 2 --grid.points 2 accepted" "0" "$(status sp_ok)"

echo "## D13 : map scale"
for args in "XYZ" "XYZ --view.fov 30" "XYZ --view.fov 60" "LATLON --view.fov 10 --view.lat 60" \
            "MERCATOR --view.fov 10 --view.lat 60" "POLAR_NORTH --view.fov 10 --view.lat 60"
do
  check "$args : mapscale / horizontal scale at the centre" 1.00 \
        "$($W/probe mapscale --view.projection $args | sed -n 's/.*at the centre \([0-9.]*\))/\1/p')"
done

echo "## D15 : domain frame width"
for p in XYZ LATLON POLAR_NORTH
do
  render fr_$p $FR --field[0].scale 1.0 --view.projection $p
  check "$p : frame.width 10 gives 9 to 11 pixels" yes "$(n=$(white fr_$p); [ $n -ge 9 ] && [ $n -le 11 ] && echo yes || echo no)"
done

echo "## D16 : image path and missing image"
render im_missing --scene.image.on --scene.image.path /nonexistent.bmp
check "missing image : exit status 0"            0 "$(status im_missing)"
check "missing image : message"                  1 "$(grep -c 'Cannot load image' $W/im_missing.txt)"
render im_abs --landscape.on --scene.image.on --scene.image.path $D/image/B.bmp --scene.image.x1 0.2 --scene.image.y1 0.2
render im_rel --landscape.on --scene.image.on --scene.image.path testdata/image/B.bmp --scene.image.x1 0.2 --scene.image.y1 0.2
render im_none --landscape.on
check "relative path resolved (share/glgrib)"    same "$(same im_abs im_rel)"
check "image drawn"                              different "$(same im_abs im_none)"

echo "## D18 : options without effect"
render ms0 --landscape.on --mapscale.on
render ms1 --landscape.on --mapscale.on --mapscale.color1 red --mapscale.color2 blue
check "mapscale.color1, color2"                  different "$(same ms0 ms1)"
check "mapscale : red pixels"                    yes "$([ $(convert $W/ms1.png txt:- | grep -c '#FF0000') -gt 50 ] && echo yes || echo no)"
render tk0 --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on
render tk1 --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on --ticks.N.off --ticks.S.off
render tk2 --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on --ticks.visible.off
render tk3 --landscape.on --view.projection LATLON
check "ticks.N.off, ticks.S.off"                 different "$(same tk0 tk1)"
check "ticks.visible.off : no ticks"             same "$(same tk2 tk3)"

echo "## D19 : texts without coordinates"
render txt3 --scene.text.on --scene.text.s ONE TWO THREE --scene.text.x 0.5 0.5 --scene.text.y 0.5 0.2
check "message for the third string"             1 "$(grep -c "string \`THREE' and the next ones not drawn" $W/txt3.txt)"

echo "## D21 : clean-up"
S=$G/src/glGrib
check "GRID.vs, FRAME.vs : no do_alpha"          0 "$(cat $S/shaders/src/GRID.vs $S/shaders/src/FRAME.vs | grep -c do_alpha)"
check "GRID.fs : no frag_resolution"             0 "$(grep -c frag_resolution $S/shaders/src/GRID.fs $S/Grid.cc | awk -F: '{n += $2} END {print n}')"
check "Ticks.cc : no clamp of lines.kind"        0 "$(grep -c 'std::min (1, std::max (0' $S/Ticks.cc)"
check "updateDate checks meta.size ()"           1 "$(sed -n '/^void Scene::updateDate/,/^}/p' $S/Scene.cc | grep -c 'meta.size () >= 1')"
printf 'get --grid.color --mapscale.color1 --scene.image.path\nclose\n' > $W/get.cmd
mkdir -p $W/get
(cd $W/get && timeout 60 $G/bin/glgrib --render.backend egl --render.offscreen.on --grid.color red \
   --mapscale.color1 blue --scene.image.path x.bmp --shell.on --shell.script $W/get.cmd > out.txt 2>&1)
check "options of grid, mapscale, image kept when off" "--grid.color #ff0000ff --mapscale.color1 #0000ffff --scene.image.path x.bmp" \
      "$(grep -- '--grid.color' $W/get/out.txt | tail -1 | sed 's/ *$//')"

rm -rf $W

echo
echo "$fail failure(s)"
exit $fail
