#!/bin/bash
# Images of share/doc/vector/VECTOR.md. usage (from the top of the tree) : run.sh OUTDIR [SECTION...]
# (all sections by default) ; then : python3 share/doc/vector/tools/figures.py OUTDIR share/doc/vector/fig

O=${1:?usage: run.sh OUTDIR [SECTION...]}
shift
mkdir -p "$O"
R=share/doc/vector/tools/render.sh
W=share/glgrib/testdata/wind+temp
T0=share/glgrib/testdata
uv () { echo "--field[0].path $1/${2}WIND.U.PHYS.grb $1/${2}WIND.V.PHYS.grb --field[0].type VECTOR --field[0].user_pref.off"; }
G25=$(uv $W/glob025 P900)
T499=$(uv $W/t0499 S105)
T1798=$(uv $W/t1798 S105)
EUR=$(uv $W/eurat01 H020)
ARO=$(uv share/glgrib/testdata/aro2.5 S090)
C="--coast.on --coast.lines.color black --render.width 800 --render.height 800"
A="--field[0].vector.norm.off --field[0].vector.arrow.color black --landscape.on --landscape.color white --landscape.scale 0.999"
F="--field[0].vector.arrow.fixed.on"

# 1. Density and zoom (orthographic, then LATLON)
density ()
{
  for f in 40 10 3
  do
    $R $O dens_xyz_$f "$G25 $A $C --view.lat 45 --view.lon 0 --view.fov $f"
  done
  for f in 34 10 3
  do
    $R $O dens_ll_$f "$G25 $A $C --view.projection LATLON --view.lat 45 --view.lon 0 --view.fov $f"
  done
}

# 2. Sampling of each geometry, seen from 60N, arrows of fixed length
sampling ()
{
  for g in G25 T499 T1798 EUR
  do
    $R $O samp_$g "${!g} $A $F $C --view.lat 60 --view.lon 10 --view.fov 12"
  done
  $R $O samp_ARO "$ARO $A $F $C --view.lat 46 --view.lon 2 --view.fov 5"
}

# 3. Date line (LATLON, MERCATOR) and pole (POLAR_NORTH, orthographic)
seam ()
{
  $R $O seam_ll "$G25 $A $C --view.projection LATLON --view.lat 0 --view.lon 0 --view.fov 34 --render.width 1000 --render.height 500"
  $R $O seam_merc "$G25 $A $C --view.projection MERCATOR --view.lat 0 --view.lon 0 --view.fov 34 --render.width 1000 --render.height 700"
  $R $O pole_polar "$G25 $A $C --view.projection POLAR_NORTH --view.lat 90 --view.lon 0 --view.fov 3"
  $R $O pole_xyz "$G25 $A $C --view.lat 90 --view.lon 0 --view.fov 3"
}

# 4. Barbs
barbs ()
{
  B="$G25 $A --field[0].vector.arrow.off --field[0].vector.barb.on --field[0].vector.barb.color black"
  $R $O barb_nh "$B $C --view.lat 55 --view.lon -30 --view.fov 4"
  $R $O barb_sh "$B $C --view.lat -50 --view.lon 60 --view.fov 4"
  $R $O barb_lev4 "$B --field[0].vector.barb.levels 0 10 20 30 $C --view.lat 55 --view.lon -30 --view.fov 4"
  $R $O barb_lev8 "$B --field[0].vector.barb.levels 0 5 10 15 20 25 30 35 $C --view.lat 55 --view.lon -30 --view.fov 4"
  $R $O barb_calm "$B $C --view.lat 30 --view.lon -40 --view.fov 4"
  # 200 hPa jet over Australia : pennants
  J="--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132
     --field[0].type VECTOR --field[0].user_pref.off $A --field[0].vector.arrow.off --field[0].vector.barb.on
     --field[0].vector.barb.color black $C --view.lat -30 --view.lon 140 --view.fov 2"
  $R $O jet_barb "$J"
  $R $O jet_barb_lev4 "$J --field[0].vector.barb.levels 0 10 20 30"
  $R $O jet_barb_lev8 "$J --field[0].vector.barb.levels 0 5 10 15 20 25 30 35"
  $R $O jet_zoom "${J/--view.fov 2/--view.fov 0.6}"
  $R $O jet_norm "${J/--field[0].vector.norm.off/} --field[0].vector.barb.off --field[0].palette.name cold_hot --colorbar.on"
}

# 5. Direction on a rotated grid : T1798c2.2 (red) over the 0.25 degree grid (black), same date
rotation ()
{
  D=share/glgrib/testdata/arpt1798_wind
  V="--field[0].path $D/lfpw_0_2_2_sfc_20_u.grib2 $D/lfpw_0_2_3_sfc_20_v.grib2 --field[0].type VECTOR
     --field[0].user_pref.off $F --field[0].vector.norm.off --field[0].vector.arrow.color black
     --field[1].path $D/S105WIND.U.PHYS.grb $D/S105WIND.V.PHYS.grb --field[1].type VECTOR
     --field[1].user_pref.off --field[1].vector.arrow.fixed.on --field[1].vector.norm.off
     --field[1].vector.arrow.color red --field[1].vector.density 25
     --landscape.on --landscape.color white --landscape.scale 0.999"
  $R $O rot_france "$V --field[0].vector.density 25 $C --view.lat 46 --view.lon 2 --view.fov 4"
  $R $O rot_antipode "$V --field[0].vector.density 25 $C --view.lat -46 --view.lon -178 --view.fov 4"
  $R $O rot_zoom "$V --field[0].vector.density 25 $C --view.lat 48 --view.lon -6 --view.fov 0.6"
}

# 6. Norm : colour bar, 8 bits, depth
norm ()
{
  N="$G25 --field[0].vector.arrow.off --field[0].palette.name cold_hot --colorbar.on $C"
  $R $O norm_cbar "$N --view.lat 45 --view.lon -20 --view.fov 10"
  $R $O norm_zoom "$N --view.lat 30 --view.lon -30 --view.fov 1"
  # same norm computed as a scalar field (16 bits on the scalar-fixes branch, 8 bits on master)
  $R $O norm_landscape "$N --landscape.on --view.lat 45 --view.lon -20 --view.fov 10"
}

# 7. Arrow kinds and options, close view
arrows ()
{
  K="$G25 $A $C --view.lat 55 --view.lon -30 --view.fov 1.5"
  for k in 0 1 2
  do
    $R $O kind$k "$K --field[0].vector.arrow.kind $k"
  done
  $R $O kind1_fill "$K --field[0].vector.arrow.kind 1 --field[0].vector.arrow.fill.on"
  $R $O kind0_fixed "$K $F"
  $R $O kind0_head "$K --field[0].vector.arrow.head_size 0.3"
  $R $O kind0_palette "${K/--field[0].vector.arrow.color black/} --field[0].vector.arrow.color '#00000000' --field[0].palette.name cold_hot"
  $R $O kind0_min "$K --field[0].vector.arrow.min 10"
}

# 8. Missing values : a box west of France set missing in u and v (tools/mask.c), then in u only
missing ()
{
  gcc -O share/doc/vector/tools/mask.c -o $O/mask -leccodes
  E=$W/eurat01
  $O/mask $E/H020WIND.U.PHYS.grb $O/u_box.grb 44 52 -10 0
  $O/mask $E/H020WIND.V.PHYS.grb $O/v_box.grb 44 52 -10 0
  M="--field[0].type VECTOR --field[0].user_pref.off --field[0].palette.name cold_hot
     --field[0].vector.arrow.color black $C --view.lat 47 --view.lon -3 --view.fov 6"
  $R $O miss_uv "--field[0].path $O/u_box.grb $O/v_box.grb $M"
  $R $O miss_u "--field[0].path $O/u_box.grb $E/H020WIND.V.PHYS.grb $M"
  $R $O miss_v "--field[0].path $E/H020WIND.U.PHYS.grb $O/v_box.grb $M"
}

# 9. Uniforms shared with scalar fields : a masked scalar field (left half of the frames) before a vector norm
shared ()
{
  T="--field[0].path $W/glob025/P900TEMPERATURE.grb --field[0].user_pref.off --field[0].palette.name cold_hot
     --field[0].scalar.mask.on --field[0].scalar.mask.frames 10 --field[0].scale 1.02"
  V="--field[1].path $W/glob025/P900WIND.U.PHYS.grb $W/glob025/P900WIND.V.PHYS.grb --field[1].type VECTOR
     --field[1].user_pref.off --field[1].vector.arrow.off --field[1].palette.name summer"
  for n in shared_alone shared_mask
  do
    [ $n = shared_alone ] && X="${V//field[1]/field[0]}" || X="$T $V"
    timeout 120 ./bin/glgrib $X $C --view.lat 45 --view.lon 0 --view.fov 30 --render.offscreen.on \
      --render.offscreen.frames 6 --render.offscreen.format "$O/${n}_%N.png" > "$O/$n.log" 2>&1
    echo "$n rc=$?"
    \mv -f "$O/${n}_0005.png" "$O/$n.png"
    rm -f "$O/${n}"_000[0-4].png
  done
}

# 10. Cases for the fixes of V8 and V9 (FIXES.md) : norm with the landscape at the scale of the tests,
#     v missing in a box on the 1.5 degree grid (u valid there)
fixes ()
{
  N="$G25 --field[0].vector.arrow.color black --field[0].palette.name cold_hot --field[0].scale 1.01 $C"
  $R $O fix_land "$N --landscape.on --view.lat 45 --view.lon -20 --view.fov 10"
  G=$W/glob15
  $R $O fix_v15 "--field[0].path $G/lfpw_0_2_2_pl_850_u.grib2 $G/lfpw_0_2_3_pl_850_v_box.grib2
    --field[0].type VECTOR --field[0].user_pref.off --field[0].palette.name cold_hot
    --field[0].vector.arrow.color black $C --view.lat 35 --view.lon -35 --view.fov 15"
}

# 11. Sampling on Lambert grids (V1/V2 fix) : the small domain of aro_small, and the 8 km
#     southern-hemisphere grid of aro_lambert (temperature as u and v : arrows all point north-east)
lambert ()
{
  L=$T0/aro_small
  $R $O lamb_small "--field[0].path $L/S041WIND.U.PHYS.grb $L/S041WIND.V.PHYS.grb --field[0].type VECTOR
    --field[0].user_pref.off $A $F $C --view.lat 67.4 --view.lon 26.6 --view.fov 0.8"
  L=$T0/aro_lambert/SURFTEMPERATURE.grb
  for fov in 1 3
  do
    $R $O lamb_south_$fov "--field[0].path $L $L --field[0].type VECTOR
      --field[0].user_pref.off $A $F $C --view.lat -50 --view.lon -70 --view.fov $fov"
  done
}

# 12. Arrow heads (V5) : head_size (fraction of the length) and head_min (pixels)
heads ()
{
  for h in "0.1 0" "0.2 0" "0.1 4" "0.2 4" "0.3 4" "0.2 6"
  do
    set -- $h
    $R $O head_$1_$2 "$G25 $A $C --view.lat 45 --view.lon 0 --view.fov 10
      --field[0].vector.arrow.head_size $1 --field[0].vector.arrow.head_min $2"
  done
}

# 13. Arrow length (V4) : zoom past the 0.5 degree grid (arrows and barbs), zoom on the
#     0.25 degree grid, surface and 900 hPa winds with their own maximum and with arrow.ref 20
lengths ()
{
  J="--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132
     --field[0].type VECTOR --field[0].user_pref.off --field[0].vector.norm.off $C
     --landscape.on --landscape.color white --landscape.scale 0.999 --view.lat -30 --view.lon 140"
  for fov in 2 0.6
  do
    $R $O len_jet_$fov "$J --field[0].vector.arrow.color black --view.fov $fov"
    $R $O len_jetb_$fov "$J --field[0].vector.arrow.off --field[0].vector.barb.on
      --field[0].vector.barb.color black --view.fov $fov"
  done
  for fov in 10 3 1 0.3
  do
    $R $O len_g25_$fov "$G25 $A $C --view.lat 45 --view.lon 0 --view.fov $fov"
  done
  for l in SURF P900
  do
    L="--field[0].path $W/glob025/${l}WIND.U.PHYS.grb $W/glob025/${l}WIND.V.PHYS.grb --field[0].type VECTOR
       --field[0].user_pref.off $A $C --view.lat 45 --view.lon 0 --view.fov 10"
    $R $O len_${l}_max "$L"
    $R $O len_${l}_ref "$L --field[0].vector.arrow.ref 20"
  done
}

# 14. LATLON (V6) : arrows built in the map; MERCATOR and POLAR_NORTH for comparison
latlon ()
{
  $R $O ll_60 "$G25 $A $C --view.projection LATLON --view.lat 60 --view.lon 0 --view.fov 10"
  $R $O ll_60_fixed "$G25 $A $F $C --view.projection LATLON --view.lat 70 --view.lon 0 --view.fov 10"
  $R $O ll_world "$G25 $A $C --view.projection LATLON --view.lat 0 --view.lon 0 --view.fov 34
    --render.width 1000 --render.height 500"
  $R $O ll_merc "$G25 $A $C --view.projection MERCATOR --view.lat 60 --view.lon 0 --view.fov 10"
  $R $O ll_polar "$G25 $A $C --view.projection POLAR_NORTH --view.lat 80 --view.lon 0 --view.fov 10"
}

# 15. Barbs (V7) : 0.25 degree grid at 900 hPa, 200 hPa jet; BUILD=before : options of master
#     (barb.levels, barb.pennant.levels), otherwise barb.step, barb.pennant.step
barbs7 ()
{
  B="$G25 $A --field[0].vector.arrow.off --field[0].vector.barb.on --field[0].vector.barb.color black"
  J="--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132
     --field[0].type VECTOR --field[0].user_pref.off $A --field[0].vector.arrow.off --field[0].vector.barb.on
     --field[0].vector.barb.color black $C --view.lat -30 --view.lon 140"
  $R $O barb_nh "$B $C --view.lat 55 --view.lon -30 --view.fov 4"
  $R $O barb_sh "$B $C --view.lat -50 --view.lon 60 --view.fov 4"
  $R $O barb_calm "$B $C --view.lat 30 --view.lon -40 --view.fov 4"
  $R $O jet_barb "$J --view.fov 2"
  $R $O jet_barb_zoom "$J --view.fov 0.6"
  if [ "$BUILD" = before ]
  then
    $R $O jet_barb_10 "$J --view.fov 2 --field[0].vector.barb.levels 0 10 20 30 40 50
      --field[0].vector.barb.pennant.levels 0 50 100"
    $R $O jet_barb_lev4 "$J --view.fov 2 --field[0].vector.barb.levels 0 10 20 30"
  else
    $R $O jet_barb_10 "$J --view.fov 2 --field[0].vector.barb.step 10 --field[0].vector.barb.pennant.step 50"
    $R $O jet_barb_lev4 "$J --view.fov 2 --field[0].vector.barb.step 10 --field[0].vector.barb.pennant.step 30"
  fi
}

# 16. Reference arrow (V4) : --arrowkey.on, globe, zoom, LATLON, field maximum, 200 hPa jet
key ()
{
  SURF="--field[0].path $W/glob025/SURFWIND.U.PHYS.grb $W/glob025/SURFWIND.V.PHYS.grb --field[0].type VECTOR
        --field[0].user_pref.off"
  J="--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132
     --field[0].type VECTOR --field[0].user_pref.off"
  K="--arrowkey.on"
  $R $O key_xyz "$G25 $A $C --field[0].vector.arrow.ref 20 $K --view.lat 45 --view.lon 0 --view.fov 10"
  $R $O key_xyz_zoom "$G25 $A $C --field[0].vector.arrow.ref 20 $K --view.lat 45 --view.lon 0 --view.fov 2"
  $R $O key_ll "$G25 $A $C --field[0].vector.arrow.ref 20 $K --view.projection LATLON --view.lat 45
    --view.lon 0 --view.fov 10"
  $R $O key_max "$SURF $A $C $K --view.lat 45 --view.lon 0 --view.fov 10"
  $R $O key_jet "$J $A $C --field[0].vector.arrow.ref 50 $K --arrowkey.units m/s --view.lat -30 --view.lon 140
    --view.fov 8 --field[0].vector.arrow.color blue"
}

S=${*:-density sampling seam barbs rotation norm arrows missing shared fixes lambert heads lengths latlon barbs7 key}
for s in $S
do
  $s
done
