#!/bin/sh
# Test of glgrib-bufr2nc : usage run.sh BUFR2NC TESTDIR WORKDIR [BUFRDC2ECCODES]
# Encodes small BUFR files with codes_bufr_filter (from the ecCodes sample BUFR4), converts
# them, and compares the data of the netCDF files (ncdump) with the references TESTDIR/*.cdl.
# With BUFRDC2ECCODES (glgrib-bufrdc2eccodes), also tests local tables (-D).

set -e

B=$1
T=$2
W=$3
BUFRDC2ECCODES=$4

rm -rf "$W"
mkdir -p "$W"
cd "$W"

SAMPLE=$(codes_info -s)/BUFR4.tmpl

codes_bufr_filter -o synop1.bufr "$T/synop1.filter" "$SAMPLE"
sed s/COMPRESSED/0/ "$T/synop3.filter" > synop3u.filter
sed s/COMPRESSED/1/ "$T/synop3.filter" > synop3c.filter
codes_bufr_filter -o synop3u.bufr synop3u.filter "$SAMPLE"
codes_bufr_filter -o synop3c.bufr synop3c.filter "$SAMPLE"
cat synop1.bufr synop3u.bufr synop3c.bufr > synop.bufr
codes_bufr_filter -o temp.bufr "$T/temp.filter" "$SAMPLE"
codes_bufr_filter -o synopold.bufr "$T/synopold.filter" "$SAMPLE"
codes_bufr_filter -o radiance.bufr "$T/radiance.filter" "$SAMPLE"
codes_bufr_filter -o amsua.bufr "$T/amsua.filter" "$SAMPLE"
# IASI : 0 14 046 named scaledIasiRadiance (master version 24) and scaledRadiance (41)
sed 's/MASTER/24/;s/RADIANCE/scaledIasiRadiance/g' "$T/iasi.filter" > iasi24.filter
sed 's/MASTER/41/;s/RADIANCE/scaledRadiance/g' "$T/iasi.filter" > iasi41.filter
codes_bufr_filter -o iasi24.bufr iasi24.filter "$SAMPLE"
codes_bufr_filter -o iasi41.bufr iasi41.filter "$SAMPLE"
codes_bufr_filter -o ocean.bufr "$T/ocean.filter" "$SAMPLE"
codes_bufr_filter -o waves.bufr "$T/waves.filter" "$SAMPLE"
codes_bufr_filter -o quality.bufr "$T/quality.filter" "$SAMPLE"

# Data section of a netCDF file
data ()
{
  ncdump "$1" | sed -n '/^data:/,$p'
}

check ()
{
  if ! data "$1.nc" | diff "$T/$2.cdl" -
  then
    echo "FAILED: $1.nc differs from $2.cdl"
    exit 1
  fi
  echo "OK: $1"
}

"$B" -o synop.nc synop.bufr
check synop synop
# Older keys (airTemperatureAt2M ...) written under the names of the preset
"$B" -o synopold.nc synopold.bufr
check synopold synopold
"$B" -o temp.nc temp.bufr
check temp temp
"$B" -o radiance.nc radiance.bufr
check radiance radiance
# ATOVS channels (code table 0 02 150), IASI brightness temperatures from the scaled radiances
"$B" -o amsua.nc amsua.bufr
check amsua amsua
ncdump -h amsua.nc | grep -q 'channel:comment = "AMSU-A channels'
"$B" -o iasi24.nc iasi24.bufr
check iasi24 iasi
"$B" -o iasi41.nc iasi41.bufr
check iasi41 iasi

# Ocean profiles (one observation per depth) and waves : same data category 31
"$B" -o ocean.nc ocean.bufr | grep 'preset ocean'
check ocean ocean
ncdump -h ocean.nc | grep -q 'z:standard_name = "depth"'
"$B" -o waves.nc waves.bufr | grep 'preset waves'
check waves waves

# Attributes of the values (quality information) as ancillary variables
"$B" -p point -K -k airTemperature -k windSpeed -a percentConfidence -o quality.nc quality.bufr
check quality quality
ncdump -h quality.nc | grep -q 'airTemperature:ancillary_variables = "airTemperature_percentConfidence"'

# Same result with processes and threads
"$B" -j 2 -t 2 -o synop-j2.nc synop.bufr
check synop-j2 synop

# Keys given on the command line
"$B" -p point -K -k airTemperature -k 'wind=#1#windSpeed' -o keys.nc synop.bufr
check keys keys

# Messages of another data category are skipped
cat synop.bufr temp.bufr > mixed.bufr
"$B" -o mixed.nc mixed.bufr | grep '1 skipped'
check mixed synop

"$B" --list-presets | grep -q '^radiance'
"$B" --list-keys synop.bufr | grep -q 'airTemperature'

# Local tables : BUFRDC tables of a made-up centre (253), converted, given with -D
if [ -n "$BUFRDC2ECCODES" ]
then
  "$BUFRDC2ECCODES" -i "$T/bufrdc" -c 253 -o defs
  # Master version 5, missing from ecCodes : WMO entries of the BUFRDC table (0 20 063 : 14 bits)
  grep -q '^020063|specialPhenomena|table|.*|0|0|14|' defs/bufr/tables/0/wmo/5/element.table
  ECCODES_DEFINITION_PATH="$PWD/defs:$(codes_info -d)" \
    codes_bufr_filter -o local.bufr "$T/local.filter" "$SAMPLE"
  "$B" -p point -K -k airTemperature -k hauteurDeReference -D defs -o local.nc local.bufr
  check local local
  if "$B" -p point -K -k airTemperature -o local-nodefs.nc local.bufr 2> /dev/null
  then
    echo "FAILED: local.bufr decoded without its local tables"
    exit 1
  fi
  echo "OK: local tables"
fi

echo "All tests passed"
