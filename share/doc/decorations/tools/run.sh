#!/bin/bash
# Reproduce the findings of DECORATIONS.md with the glgrib of this source tree.
# Run from the top of the source tree after the build : share/doc/decorations/tools/run.sh
# Output : share/doc/decorations/tools/run.out (and the terminal)
# Needs ImageMagick (convert, compare) and md5sum.

set -u

G=$(pwd)
T=$G/share/doc/decorations/tools
D=$G/share/glgrib/testdata
W=${TMPDIR:-/tmp}/glgrib-decorations.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

exec > >(tee $T/run.out) 2>&1

g++ -fopenmp -std=c++11 -O1 -I$HOME/glgrib/usr/include -I$G/include $T/probe.cc -o $W/probe \
    -L$G/lib -lglGrib -lOpenGL -Wl,-rpath,$G/lib

section ()
{
  echo
  echo "### $*"
}

# render NAME OPTIONS... : one image in $W/NAME.png, prints the exit status and the last message
render ()
{
  local name=$1
  shift
  mkdir -p $W/$name
  rm -f $W/$name/TEST_*.png
  (cd $W/$name && timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on \
     --render.offscreen.format TEST_%N.png --render.width 400 --render.height 400 "$@" > out.txt 2>&1)
  local status=$?
  cp $W/$name/TEST_0000.png $W/$name.png 2>/dev/null
  echo "  $name : exit status $status $(tail -1 $W/$name/out.txt)"
}

# Pixels of an image (the PNG files also hold the options, which differ)
pixels ()
{
  convert $1 rgba:- | md5sum | cut -c1-12
}

# same A B : says whether two renders have the same pixels
same ()
{
  local n=$(compare -metric AE $W/$1.png $W/$2.png null: 2>&1)
  if [ "$n" == "0" ]
  then
    echo "  $1 and $2 : identical images"
  else
    echo "  $1 and $2 : $n pixels differ"
  fi
}

TK="--ticks.labels.on --ticks.N.dlon 5 --ticks.S.dlon 5 --ticks.E.dlat 5 --ticks.W.dlat 5 --view.fov 10"

section "D1 : ticks missing where the latitude decreases along a side (W and E sides)"
for args in "POLAR_NORTH --view.lat 60 --view.lon 10" "POLAR_SOUTH --view.lat -60 --view.lon 10" \
            "XYZ --view.lat 50 --view.lon 10 --view.roll 180" "XYZ --view.lat 85 --view.lon 10"
do
  echo "  --view.projection $args"
  $W/probe ticks --view.projection $args $TK | grep -E 'side (W|E)' | cut -c1-160
done

section "D2 : ticks missing near the corners and near the limb"
for args in "LATLON --view.lat 50 --view.lon 10" "LATLON --view.lat 50 --view.lon 10 --render.width 1600 --render.height 300" \
            "XYZ --view.lat 50 --view.lon 10 --render.width 1600 --render.height 300"
do
  echo "  --view.projection $args"
  $W/probe ticks --view.projection $args $TK | cut -c1-160
done

section "D3 : ticks.labels.format is not checked"
for f in "%40.30f" "%s" "%d"
do
  render fmt --view.projection LATLON --ticks.labels.on --ticks.labels.format "$f"
done

section "D4 : options without effect (images identical with and without the option)"
render ms0  --landscape.on --mapscale.on
render ms1  --landscape.on --mapscale.on --mapscale.color1 red --mapscale.color2 blue
same ms0 ms1
render tk0  --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on
render tk1  --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on --ticks.N.off --ticks.S.off
render tk2  --landscape.on --view.projection LATLON --ticks.labels.on --ticks.lines.on --ticks.visible.off
same tk0 tk1
same tk0 tk2
render im0  --landscape.on --scene.image.on --scene.image.path $D/image/B.bmp --scene.image.x1 0.2 --scene.image.y1 0.2
render im1  --landscape.on --scene.image.on --scene.image.path $D/image/B.bmp --scene.image.x1 0.2 --scene.image.y1 0.2 --scene.image.align NE
same im0 im1

section "D5 : shell : a new ticks.labels.format is applied only after the view changes"
cat > $W/ticks.cmd << 'EOF'
snapshot
set --ticks.labels.format %+08.3f
snapshot
set --view.lon 5
snapshot
close
EOF
(cd $W && timeout 120 $G/bin/glgrib --render.backend egl --render.offscreen.on --landscape.on \
   --view.projection LATLON --ticks.labels.on --ticks.labels.format %.0f \
   --shell.on --shell.script $W/ticks.cmd > out.txt 2>&1)
for i in 0 1 2
do
  convert $W/snapshot_000$i.png -crop 800x40+0+0 +repage $W/top$i.png
done
same top0 top1
same top1 top2

section "D6 : in plane projections the grid ignores grid.scale (grid drawn at depth 0.005)"
F="--landscape.on --field[0].path $D/t1198c2.2/N.grb --field[0].scale 1.03"
render g0 $F --view.projection LATLON
render g1 $F --view.projection LATLON --grid.on --grid.scale 1.05 --grid.color red
same g0 g1
render g2 $F --view.projection XYZ
render g3 $F --view.projection XYZ --grid.on --grid.scale 1.05 --grid.color red
same g2 g3

section "D7 : in XYZ the grid labels are at radius 1, under any field"
render l0 $F --grid.on --grid.scale 1.05
render l1 $F --grid.on --grid.scale 1.05 --grid.labels.on --grid.labels.font.color.foreground red
same l0 l1

section "D8 : the southernmost parallel has no label; resolution 9 has no equator"
for r in 9 18 7
do
  $W/probe grid --grid.resolution $r
done

section "D9 : mapscale : km per window height, mapscale vs true scale"
for args in "XYZ" "XYZ --view.fov 30" "XYZ --view.fov 60" "LATLON --view.fov 10 --view.lat 60" \
            "MERCATOR --view.fov 10 --view.lat 60" "POLAR_NORTH --view.fov 10 --view.lat 60"
do
  echo "  --view.projection $args"
  $W/probe mapscale --view.projection $args
done

section "D10 : geometry frame : width in plane projections, frame under its field"
FR="--field[0].path $D/aro2.5/SURFTEMPERATURE.grb --field[0].palette.colors black black \
    --field[0].geometry.frame.on --field[0].geometry.frame.width 10 --field[0].geometry.frame.color2 white \
    --view.lat 46.5 --view.lon 2 --view.fov 6 --render.width 500 --render.height 500"
for p in XYZ LATLON POLAR_NORTH
do
  render fr_$p $FR --field[0].scale 1.0 --view.projection $p
  # Thickness of the frame : white pixels on the middle column, top edge
  echo "    white pixels in column 250, rows 80-120 : $(convert $W/fr_$p.png -crop 1x40+250+80 +repage -threshold 50% txt:- | grep -c '#FFFFFF')"
done
render fr_hidden $FR --field[0].scale 1.01 --view.projection LATLON
echo "    white pixels in column 250, rows 80-120 : $(convert $W/fr_hidden.png -crop 1x40+250+80 +repage -threshold 50% txt:- | grep -c '#FFFFFF')"

section "D11 : image : BMP reader"
convert -size 100x60 xc:red \( -size 100x60 xc:blue \) -append -type TrueColor BMP3:$W/even.bmp
convert -size 101x60 xc:red \( -size 101x60 xc:blue \) -append -type TrueColor BMP3:$W/odd.bmp
convert $W/even.bmp $W/even.png
for b in even.bmp odd.bmp
do
  render img_$b --scene.image.on --scene.image.path $W/$b
  # Colour of the pixel at the centre of the red half
  echo "    pixel (200,100) : $(convert $W/img_$b.png -crop 1x1+200+100 +repage txt:- | tail -1 | awk '{print $3}')"
done
render img_png --scene.image.on --scene.image.path $W/even.png
render img_missing --scene.image.on --scene.image.path /nonexistent.bmp
render fld_missing --field[0].path /nonexistent.grb

section "D12 : scene.text : strings without coordinates are dropped silently"
render txt2 --scene.text.on --scene.text.s ONE TWO --scene.text.x 0.5 0.5 --scene.text.y 0.5 0.2
render txt3 --scene.text.on --scene.text.s ONE TWO THREE --scene.text.x 0.5 0.5 --scene.text.y 0.5 0.2
same txt2 txt3

section "D13 : grid options not checked"
render gr0 --grid.on
render gr_none
for v in "--grid.resolution 0" "--grid.resolution -3" "--grid.points 0" "--grid.interval 0" "--grid.dash_length 0"
do
  render gr $v --grid.on
  echo "    $v : pixels $(pixels $W/gr.png), default grid $(pixels $W/gr0.png), no grid $(pixels $W/gr_none.png)"
done
for v in "--ticks.N.dlon 0" "--ticks.E.dlat -10"
do
  render tkd --view.projection LATLON --ticks.labels.on $v
done

rm -rf $W
