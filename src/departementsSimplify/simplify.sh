#!/bin/bash
#
# Simplified copies of the départements (NP14 C), for --departements.lines.resolution auto
#
#   src/departementsSimplify/simplify.sh OUTDIR
#
# Writes OUTDIR/departements-20180101_h.* (tolerance 0.2 km) and
# OUTDIR/departements-20180101_i.* (tolerance 1 km) from the original file, which stays
# the full resolution (f). Needs ogr2ogr (GDAL) and python3. The files in
# share/glgrib/coastlines/departements are not modified : copy them there by hand.
#

set -e

OUT=${1:?Usage: $0 OUTDIR}
DIR=$(cd $(dirname $0) && pwd)
TOP=$(cd $DIR/../.. && pwd)
SRC=$TOP/share/glgrib/coastlines/departements/departements-20180101.shp

mkdir -p $OUT
OUT=$(cd $OUT && pwd)
TMP=$(mktemp -d)
trap "rm -rf $TMP" EXIT

ogr2ogr -f GeoJSON $TMP/dep.geojson $SRC

for rt in h:0.2 i:1
do
  r=${rt%%:*}
  t=${rt##*:}
  python3 -I $DIR/simplify.py $TMP/dep.geojson $TMP/dep_$r.geojson $t
  rm -f $OUT/departements-20180101_$r.*
  ogr2ogr -f "ESRI Shapefile" -lco ENCODING=UTF-8 -nlt MULTIPOLYGON \
    $OUT/departements-20180101_$r.shp $TMP/dep_$r.geojson
done
