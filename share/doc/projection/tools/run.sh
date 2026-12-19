#!/bin/bash
# Images of the projection report : run.sh OUTDIR section...
# (from the top of the tree) ; each image is OUTDIR/NAME.png

OUT=${1:?usage: run.sh OUTDIR section...}
shift
R=share/doc/projection/tools/render.sh
T=share/glgrib/testdata

# Common scene : 1000 hPa temperature on the 0.25 degree grid, coastlines, grid
SCENE="--field[0].path $T/glob025/lfpw_0_0_0_pl_1000_t.grib2 --field[0].palette.name cold_hot
       --coast.on --coast.lines.color black --grid.on --grid.color '#404040' --grid.resolution 18"

for s in "$@"
do
  case $s in

  # World view in each projection
  gallery)
    $R $OUT g_xyz     "$SCENE --render.width 600 --render.height 600 --view.lon 10 --view.lat 30"
    $R $OUT g_ortho   "$SCENE --render.width 600 --render.height 600 --view.lon 10 --view.lat 30 --view.transformation ORTHOGRAPHIC --view.fov 20"
    $R $OUT g_latlon  "$SCENE --render.width 1000 --render.height 500 --view.projection LATLON   --view.lon 10 --view.fov 35.5"
    $R $OUT g_merc    "$SCENE --render.width 1000 --render.height 500 --view.projection MERCATOR --view.lon 10 --view.fov 64.5"
    $R $OUT g_north   "$SCENE --render.width 600 --render.height 600 --view.projection POLAR_NORTH --view.lat 90 --view.lon 10 --view.fov 46"
    $R $OUT g_south   "$SCENE --render.width 600 --render.height 600 --view.projection POLAR_SOUTH --view.lat -90 --view.lon 10 --view.fov 46"
    ;;

  # Europe in each projection, same fov
  europe)
    for p in XYZ LATLON MERCATOR POLAR_NORTH
    do
      $R $OUT e_$p "$SCENE --render.width 500 --render.height 500 --view.projection $p --view.lon 10 --view.lat 50 --view.fov 8"
    done
    ;;

  # Polar map zoomed out to its limit (60 degrees in the other hemisphere)
  polarlimit)
    $R $OUT pl_land "--land.on --grid.on --grid.color white --grid.resolution 18 --render.width 500 --render.height 500
                     --view.projection POLAR_NORTH --view.lat 90 --view.lon 10 --view.fov 112"
    $R $OUT pl_eq   "--land.on --grid.on --grid.color white --grid.resolution 18 --render.width 500 --render.height 500
                     --view.projection POLAR_NORTH --view.lat 90 --view.lon 10 --view.fov 46"
    ;;

  # Polar maps cut at other latitudes with view.clip.polar (F6)
  polarclip)
    P="--land.on --grid.on --grid.color white --grid.resolution 18 --render.width 500 --render.height 500
       --view.projection POLAR_NORTH --view.lat 90 --view.lon 10"
    $R $OUT pc_eq   "$P --view.fov 46 --view.clip.polar 0"
    $R $OUT pc_20s  "$P --view.fov 60 --view.clip.polar 20"
    $R $OUT pc_30n  "$P --view.fov 30 --view.clip.polar -30"
    ;;

  # view.trans : rotated frame centred on France (46.5N, 2E)
  rotated)
    ROT="--view.trans.on --view.trans.matrix 0.687935249 -0.034899497 -0.724932493 0.024023228 0.999390827 -0.025315200 0.725374371 0.000000000 0.688354576"
    OBL="--view.trans.on --view.trans.matrix 0.724932493 -0.034899497 0.687935249 0.025315200 0.999390827 0.024023228 -0.688354576 0.000000000 0.725374371"
    V="--render.width 500 --render.height 500 --view.lat 46.5 --view.lon 2 --view.fov 25"
    $R $OUT r_latlon   "$SCENE $V --view.projection LATLON"
    $R $OUT r_latlon_t "$SCENE $V --view.projection LATLON $ROT"
    $R $OUT r_polar    "$SCENE $V --view.projection POLAR_NORTH"
    $R $OUT r_polar_t  "$SCENE $V --view.projection POLAR_NORTH $OBL"
    ;;

  # view.zoom : Schmidt transform centred on France
  schmidt)
    Z="--view.zoom.on --view.zoom.lon 2 --view.zoom.lat 46.5 --view.zoom.stretch 0.3"
    V="--render.width 500 --render.height 500 --view.lat 46.5 --view.lon 2"
    $R $OUT z_xyz      "$SCENE $V"
    $R $OUT z_xyz_z    "$SCENE $V $Z"
    $R $OUT z_latlon   "$SCENE $V --view.projection LATLON --view.fov 30"
    $R $OUT z_latlon_z "$SCENE $V --view.projection LATLON --view.fov 30 $Z"
    ;;

  # Date line in LATLON
  dateline)
    $R $OUT dl_latlon "--field[0].path $T/t1798/SURFNEBUL.BASSE.grb --field[0].palette.name cloud_auto --coast.on --coast.lines.color red
                       --grid.on --grid.color black --render.width 500 --render.height 500 --view.projection LATLON --view.lon 180 --view.lat 60 --view.fov 6"
    ;;

  # Pole of a lat/lon grid
  pole)
    for p in LATLON MERCATOR
    do
      $R $OUT po_$p "$SCENE --render.width 500 --render.height 500 --view.projection $p --view.lat 80 --view.lon 10 --view.fov 4 --view.clip.dlat 0.5"
    done
    ;;

  # AROME domain (Lambert grid) in each projection
  arome)
    A="--field[0].path $T/aro2.5/SURFIND.TERREMER.grb --field[0].palette.name cold_hot --field[0].geometry.frame.on
       --coast.on --coast.lines.color black --grid.on --grid.color '#404040' --render.width 500 --render.height 500 --view.lat 46.5 --view.lon 2"
    OBL="--view.trans.on --view.trans.matrix 0.724932493 -0.034899497 0.687935249 0.025315200 0.999390827 0.024023228 -0.688354576 0.000000000 0.725374371"
    $R $OUT a_xyz    "$A --view.fov 6"
    $R $OUT a_latlon "$A --view.fov 6 --view.projection LATLON"
    $R $OUT a_merc   "$A --view.fov 6 --view.projection MERCATOR"
    $R $OUT a_polar  "$A --view.fov 6 --view.projection POLAR_NORTH"
    $R $OUT a_obl    "$A --view.fov 6 --view.projection POLAR_NORTH $OBL"
    ;;

  # Standard Lambert grid (template 30) : the AROME file converted with grib_set
  lambert30)
    grib_set -s gridDefinitionTemplateNumber=30 $T/aro2.5/SURFIND.TERREMER.grb $OUT/lambert30.grb
    A="--field[0].palette.name cold_hot --field[0].geometry.frame.on --coast.on --coast.lines.color white
       --grid.on --grid.color '#606060' --render.width 500 --render.height 500 --view.lat 46.5 --view.lon 2 --view.fov 12"
    $R $OUT l33 "--field[0].path $T/aro2.5/SURFIND.TERREMER.grb $A"
    $R $OUT l30 "--field[0].path $OUT/lambert30.grb $A"
    ;;

  # Line widths at 75N
  widths)
    C="--field[0].path $T/z500.grb --field[0].type CONTOUR --field[0].palette.colors black
       --field[0].contour.levels 48000 49000 50000 51000 52000 53000 54000 55000 56000 57000 --field[0].contour.widths 6 6 6 6 6 6 6 6 6 6
       --landscape.on --landscape.color white --landscape.scale 0.999 --render.width 500 --render.height 500 --view.lat 75 --view.lon 0 --view.fov 8"
    for p in XYZ LATLON MERCATOR POLAR_NORTH
    do
      $R $OUT w_$p "$C --view.projection $p"
    done
    ;;

  # Passes of cylindrical projections (F1) : scenes with many kinds of objects, at the edges of the rule
  passes)
    W=$T/wind+temp/glob025
    RICH="--field[0].path $T/glob025/lfpw_0_0_0_pl_1000_t.grib2 --field[0].palette.name cold_hot
          --field[1].path $T/z500.grb --field[1].type CONTOUR --field[1].palette.colors black --field[1].scale 1.001
          --field[2].path $W/P900WIND.U.PHYS.grb $W/P900WIND.V.PHYS.grb --field[2].type VECTOR --field[2].vector.norm.off
          --field[2].vector.arrow.color '#004000' --field[2].scale 1.002
          --coast.on --coast.lines.color black --border.on --border.lines.color '#606060'
          --grid.on --grid.color '#404040' --grid.resolution 18 --grid.labels.on --grid.labels.font.color.foreground black
          --cities.on --cities.points.size.value 0.3 --cities.points.color black --cities.points.scale 1.003 --cities.labels.on --cities.labels.population_min 2000000 --cities.labels.font.color.foreground black --cities.labels.font.bitmap.scale 0.02
          --cities.labels.font.color.background '#00000000' --grid.labels.font.color.background '#00000000'
          --render.width 600 --render.height 400"
    L="--view.projection LATLON"
    $R $OUT k_world      "$RICH $L --view.lon 10 --view.fov 35.5"
    $R $OUT k_under180   "$RICH $L --view.lon 10 --view.fov 23.5"
    $R $OUT k_over180    "$RICH $L --view.lon 10 --view.fov 24.0"
    $R $OUT k_dateline   "$RICH $L --view.lon 180 --view.lat 50 --view.fov 12"
    $R $OUT k_off_east   "$RICH $L --view.meridian.on --view.meridian.lon 0 --view.lon 150 --view.lat 40 --view.fov 12"
    $R $OUT k_off_west   "$RICH $L --view.meridian.on --view.meridian.lon 0 --view.lon -150 --view.lat 40 --view.fov 12"
    $R $OUT k_roll       "$RICH $L --view.lon 10 --view.lat 20 --view.fov 21 --view.roll 40"
    $R $OUT k_notcentred "$RICH $L --view.lon 10 --view.lat 40 --view.fov 9 --view.center.off --render.width 900 --render.height 300"
    $R $OUT k_europe     "$RICH $L --view.lon 10 --view.lat 50 --view.fov 6"
    $R $OUT k_merc       "$RICH --view.projection MERCATOR --view.lon 10 --view.lat 60 --view.fov 15"
    $R $OUT k_mercworld  "$RICH --view.projection MERCATOR --view.lon -170 --view.fov 64.5"
    $R $OUT k_schmidt    "$RICH $L --view.lon 2 --view.lat 46.5 --view.fov 30 --view.zoom.on --view.zoom.lon 2 --view.zoom.lat 46.5 --view.zoom.stretch 0.3"
    $R $OUT k_trans      "$RICH $L --view.lon 2 --view.lat 46.5 --view.fov 25
                          --view.trans.on --view.trans.matrix 0.687935249 -0.034899497 -0.724932493 0.024023228 0.999390827 -0.025315200 0.725374371 0.000000000 0.688354576"
    LAND="--land.on --land.layers[0].color '#c8b48c' --coast.on --coast.lines.color black --grid.on --grid.color '#404040' --grid.resolution 18
          --landscape.on --landscape.color '#a0c8f0' --landscape.scale 0.999 --render.width 600 --render.height 400"
    $R $OUT k_land_world    "$LAND $L --view.lon 10 --view.fov 35.5"
    $R $OUT k_land_dateline "$LAND $L --view.lon 180 --view.lat 60 --view.fov 12"
    $R $OUT k_land_off      "$LAND $L --view.meridian.on --view.meridian.lon 0 --view.lon 170 --view.lat -70 --view.fov 12"
    $R $OUT k_land_merc     "$LAND --view.projection MERCATOR --view.lon -170 --view.lat 60 --view.fov 30"
    $R $OUT k_polar      "$RICH --view.projection POLAR_NORTH --view.lon 10 --view.lat 60 --view.fov 20"
    ;;

  # A misspelt projection name
  typo)
    $R $OUT typo "$SCENE --render.width 400 --render.height 400 --view.projection POLAR --view.lon 10 --view.lat 50"
    ;;

  *)
    echo "unknown section $s"
    ;;
  esac
done
