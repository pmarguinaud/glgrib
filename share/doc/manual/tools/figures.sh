#!/bin/bash
# Pictures of the manual (share/doc/manual/fig), made with the glgrib of a built source tree
#   share/doc/manual/tools/figures.sh [TOP of the built tree, default: the current directory] [NAME...]
# Without NAME, every picture is made. Needs ImageMagick (montage) for the composite pictures.

set -e

TOP=$(cd ${1:-.} && pwd)
shift || true
FIG=$(cd $(dirname $0)/.. && pwd)/fig
W=$(mktemp -d)
trap "rm -rf $W" EXIT

export GLGRIB_PREFIX=$TOP
D=$TOP/share/glgrib/testdata
G0=$D/wind+temp/glob025

glgrib ()
{
  local out=$1; shift
  (cd $W && env -u DISPLAY $TOP/bin/glgrib --render.offscreen.on --render.offscreen.metadata.off \
     --render.offscreen.format $out "$@" > $W/log.txt 2>&1) || { cat $W/log.txt; exit 1; }
}

want ()
{
  [ ${#NAMES[@]} -eq 0 ] && return 0
  for n in "${NAMES[@]}"; do [ "$n" == "$1" ] && return 0; done
  return 1
}

NAMES=("$@")

# Getting started
if want start
then
  glgrib $FIG/start-options.png --field[0].path $D/t850.grb --field[0].palette.name cold_hot \
    --coast.on --colorbar.on --grid.on --view.lon 10 --view.lat 45 --view.fov 25 --render.width 600 --render.height 600
fi

# The field types, same data and view
if want field-types
then
  V="--view.lon 5 --view.lat 50 --view.fov 9 --render.width 360 --render.height 360 --coast.on --coast.lines.color black"
  T=$D/t850.grb
  UV="$G0/P020WIND.U.PHYS.grb $G0/P020WIND.V.PHYS.grb"
  PW="--field[0].palette-{ --colors white yellow orange red --min 0 --max 40 --values 0 10 20 40 }-"
  BG="--landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99"
  glgrib $W/scalar.png $V --field[0].path $T --field[0].palette.name cold_hot
  glgrib $W/contour.png $V $BG --field[0].path $T --field[0].type CONTOUR --field[0].contour.number 16 \
    --field[0].palette.colors black --field[0].contour.labels.on --field[0].contour.labels.format %.0f \
    --field[0].contour.labels.font.color.foreground black
  glgrib $W/isofill.png $V --field[0].path $T --field[0].type ISOFILL --field[0].isofill.number 12 \
    --field[0].palette.name cold_hot
  glgrib $W/vector.png $V --field[0].path $UV --field[0].type VECTOR --field[0].vector.density 25 \
    $PW --field[0].vector.arrow.color black
  glgrib $W/barbs.png $V $BG --field[0].path $UV --field[0].type VECTOR --field[0].vector.norm.off \
    --field[0].vector.arrow.off --field[0].vector.barb.on --field[0].vector.barb.color blue --field[0].vector.density 20
  glgrib $W/stream.png $V $BG --field[0].path $UV --field[0].type STREAM --field[0].stream.width 1 \
    $PW
  glgrib $W/particle_%N.png $V --field[0].path $UV --field[0].type PARTICLE $PW \
    --render.offscreen.frames 40 --field[0].particle.seed 1
  \cp -f $W/particle_0039.png $W/particle.png
  glgrib $W/vertical.png --render.width 360 --render.height 360 --landscape.on --grid.on --view.lon -20 --view.lat 45 \
    --field[0].type VERTICAL --field[0].vertical.lon 0 10 90 0 --field[0].vertical.lat 10 80 0 10 \
    --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20 \
    --field[0].palette.name cold_hot \
    --field[0].path $D/atourx01/pl_1000_t.grib2 $D/atourx01/pl_850_t.grib2 $D/atourx01/pl_500_t.grib2 $D/atourx01/pl_250_t.grib2
  (cd $W && montage -label SCALAR scalar.png -label CONTOUR contour.png -label ISOFILL isofill.png \
     -label 'VECTOR (arrows)' vector.png -label 'VECTOR (barbs)' barbs.png -label STREAM stream.png \
     -label PARTICLE particle.png -label VERTICAL vertical.png \
     -tile 4x2 -geometry +4+4 -pointsize 18 -background white $FIG/field-types.png)
fi

# Kinds of palettes, with their colour bars
if want palettes
then
  V="--field[0].path $D/t850.grb --view.lon 5 --view.lat 50 --view.fov 9 --render.width 360 --render.height 360 \
     --coast.on --coast.lines.color black --colorbar.on --colorbar.position.xmin 0.16 --colorbar.position.xmax 0.23 --colorbar.format %.0f \
     --colorbar.font.bitmap.scale 0.03 --colorbar.font.color.foreground black --colorbar.font.halo.width 0.15 \
     --colorbar.font.color.background white"
  glgrib $W/p1.png $V --field[0].palette.name cold_hot
  glgrib $W/p2.png $V --field[0].palette.name blue_red_12
  glgrib $W/p3.png $V --field[0].palette-{ --colors blue white orange red --values 255 270 280 290 }-
  glgrib $W/p4.png $V --field[0].palette-{ --colors blue cyan white orange red --values 250 265 270 275 280 300 }-
  glgrib $W/p5.png $V --field[0].palette-{ --colors blue cyan white orange red --values 250 265 270 275 280 300 --linear.on }-
  (cd $W && montage -label 'name cold_hot (gradient)' p1.png -label 'name blue_red_12 (classes)' p2.png \
     -label 'colors + 4 values (gradient)' p3.png -label 'colors + 6 values (classes)' p4.png \
     -label 'classes, linear.on' p5.png -tile 5x1 -geometry +4+4 -pointsize 16 -background white $FIG/palettes.png)
fi

# Maps : lines, land, landscape
if want maps
then
  S="--render.width 360 --render.height 360"
  glgrib $W/m1.png $S --view.lon 10 --view.lat 47 --view.fov 6 --landscape.on --landscape.color white \
    --coast.on --coast.lines.color black --coast.lakes.on --border.on --border.lines.color red \
    --rivers.on --rivers.lines.color blue --coast.lines.resolution auto --border.lines.resolution auto \
    --rivers.lines.resolution auto
  glgrib $W/m2.png $S --view.lon 2.5 --view.lat 46.5 --view.fov 5 --landscape.on --landscape.color white \
    --departements.on --departements.lines.color blue --departements.lines.resolution auto \
    --coast.on --coast.lines.color black
  glgrib $W/m3.png $S --view.lon 10 --view.lat 47 --view.fov 12 --land.on --landscape.on --landscape.color '#2a4d7a' \
    --landscape.scale 0.999 --grid.on --grid.color white
  glgrib $W/m4.png $S --view.lon 10 --view.lat 47 --view.fov 12 --landscape.on --coast.on --grid.on
  glgrib $W/m5.png $S --landscape-{ --on --path landscape/WebMercator_00006_00021_00028_00037_00035.ORTHOIMAGERY.ORTHOPHOTOS.png \
    --projection WEBMERCATOR }- --view.lon 0.7 --view.lat 44.0 --view.fov 0.7 --grid.on
  (cd $W && montage -label 'coast, lakes, borders, rivers' m1.png -label 'départements' m2.png -label 'land.on' m3.png \
     -label 'landscape (default image)' m4.png -label 'landscape, Web Mercator image' m5.png \
     -tile 5x1 -geometry +4+4 -pointsize 16 -background white $FIG/maps.png)
fi

# Projections and views
if want projections
then
  V="--field[0].path $D/t850.grb --field[0].palette.name cold_hot --coast.on --coast.lines.color black --grid.on \
     --grid.color grey --render.width 300 --render.height 300"
  glgrib $W/v1.png $V --view.lon 10 --view.lat 40
  glgrib $W/v2.png $V --view.lon 10 --view.lat 40 --view.transformation ORTHOGRAPHIC
  glgrib $W/v3.png $V --view.lon 10 --view.lat 40 --view.zoom.on --view.zoom.lon 10 --view.zoom.lat 45 --view.zoom.stretch 0.3
  glgrib $W/v4.png $V --view.projection LATLON --view.lon 10 --view.lat 20
  glgrib $W/v5.png $V --view.projection MERCATOR --view.lon 10 --view.lat 20
  glgrib $W/v6.png $V --view.projection POLAR_NORTH --view.lon 10 --view.lat 90
  (cd $W && montage -label 'XYZ, perspective' v1.png -label 'XYZ, orthographic' v2.png -label 'XYZ, Schmidt zoom' v3.png \
     -label LATLON v4.png -label MERCATOR v5.png -label POLAR_NORTH v6.png \
     -tile 6x1 -geometry +4+4 -pointsize 16 -background white $FIG/projections.png)
fi

# Maps of the globe, Lambert projections
if want maps-globe
then
  V="--field[0].path $D/t850.grb --field[0].palette.name cold_hot --coast.on --coast.lines.color black --grid.on \
     --grid.color grey --render.width 500 --render.height 300 --view.lon 0 --view.lat 0 --view.fov 50"
  glgrib $W/n1.png $V --view.projection MOLLWEIDE
  glgrib $W/n2.png $V --view.projection ROBINSON
  glgrib $W/n3.png $V --view.projection COLLIGNON --view.fov 62
  glgrib $W/n4.png $V --view.projection BONNE --view.parallels.on --view.parallels.lat1 45 --view.lat 10 --view.fov 62
  glgrib $W/n5.png $V --view.projection LAMBERT --view.parallels.on --view.parallels.lat1 43 --view.parallels.lat2 62 \
     --view.lon 10 --view.lat 50 --view.fov 20
  glgrib $W/n6.png $V --view.projection LAMBERT_AZIMUTHAL --view.parallels.on --view.parallels.lat1 52 \
     --view.lon 10 --view.lat 52 --view.fov 20
  (cd $W && montage -label MOLLWEIDE n1.png -label ROBINSON n2.png -label COLLIGNON n3.png -label BONNE n4.png \
     -label LAMBERT n5.png -label LAMBERT_AZIMUTHAL n6.png \
     -tile 3x2 -geometry +4+4 -pointsize 16 -background white $FIG/maps-globe.png)
fi

# Texts and overlays
if want texts
then
  S="--render.width 500 --render.height 500"
  glgrib $W/x1.png $S --field[0].path $D/t850.grb --field[0].palette.name cold_hot --field[0].hilo.on \
    --field[0].hilo.radius 8 --view.lon 5 --view.lat 50 --view.fov 9 --coast.on --coast.lines.color black \
    --scene.title.on --scene.title.text 'Temperature at 850 hPa' --scene.date.on \
    --scene.date.font.bitmap.scale 0.035 --scene.date.font.color.foreground black \
    --scene.title.font.halo.width 0.15 --scene.title.font.color.background black \
    --cities-{ --on --labels.on --labels.population_min 2500000 --labels.font.halo.width 0.15 \
    --labels.font.color.background black --labels.collision.on --points.size.value 4 }- \
    --mapscale.on --colorbar.on --colorbar.position.xmin 0.88 --colorbar.position.xmax 0.94 --colorbar.format %.0f \
    --scene.date.x 0.85
  glgrib $W/x2.png $S --field[0].path $D/uv200.grib%paramId=131 $D/uv200.grib%paramId=132 --field[0].type VECTOR \
    --field[0].vector-{ --norm.off --arrow.color black --density 25 }- --arrowkey-{ --on --units m/s }- \
    --view.projection LATLON --view.lon 5 --view.lat 47 --view.fov 6 --landscape.on --landscape.color white \
    --coast.on --coast.lines.color grey --render.width 500 --render.height 500 \
    --ticks-{ --lines.on --labels.on --frame.on --lines.color black --frame.color black \
    --labels.font.color.foreground black --labels.font.bitmap.scale 0.03 --frame.width 0.004 --N.nswe.on --S.nswe.on --W.nswe.on --E.nswe.on }- \
    --grid.on --grid.color grey --grid.labels.on --grid.labels.lon 5 --grid.labels.lat 47 \
    --grid.labels.font.color.foreground black --grid.labels.font.halo.width 0.2 --grid.labels.font.color.background white
  (cd $W && montage -label 'title, date, hilo, cities, map scale, colour bar' x1.png \
     -label 'ticks, frame, grid labels, reference arrow' x2.png \
     -tile 2x1 -geometry +4+4 -pointsize 16 -background white $FIG/texts.png)
fi

# Observations : montage of the reference images of the obs* tests (scripts/runtest.pl)
if want observations
then
  S=$TOP/share/doc/glgrib/samples
  (cd $W && montage -resize 450x300 \
     -label 'values (obsall)' $S/obsall/TEST_0000.png -label 'wind barbs (obswindbarbs)' $S/obswindbarbs/TEST_0000.png \
     -label 'sonde tracks at height (obstracksonde)' $S/obstracksonde/TEST_0000.png \
     -label 'station plots (obsstation)' $S/obsstation/TEST_0000.png \
     -label 'observation minus model (obsomb)' $S/obsomb/TEST_0000.png \
     -label 'radiances in km, pick (obspickchannel)' $S/obspickchannel/TEST_0000.png \
     -tile 3x2 -geometry +4+4 -pointsize 16 -background white -quality 88 $FIG/observations.jpg)
fi
