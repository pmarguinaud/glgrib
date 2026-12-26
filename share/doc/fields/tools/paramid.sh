#!/bin/bash
# Table PARAMID2OPTIONS of glGrib.db (decision LP13 b) from its table GRIB2OPTIONS.
# Usage : share/doc/fields/tools/paramid.sh DB > SQL ; sqlite3 DB < SQL
#
# For each entry (discipline, parameterCategory, parameterNumber) of GRIB2OPTIONS, a GRIB2
# message is written with grib_set from the GRIB2 sample of ecCodes, on a few usual levels
# (surface, 850 hPa, 2 m and 10 m above the ground, hybrid level 1, entire atmosphere), and
# ecCodes gives its paramId. Every paramId found (not 0) gets the options of the entry :
# the GRIB2 lookup of glgrib does not look at the level either.
#
# Discipline 192, category 128 is the ECMWF local encoding of the GRIB1 table 128, whose
# paramId is the parameter number (ecCodes still maps 192/128/4, 5, 6 ... so); ecCodes 2.34
# no longer maps 192/128/235 (skt, now WMO 0/0/17) : this rule gives it.

set -eu

db=$1
w=$(mktemp -d)
trap '\rm -rf $w' EXIT

sample=$(codes_info -s)/GRIB2.tmpl
levels="typeOfLevel=surface typeOfLevel=isobaricInhPa,level=850 typeOfLevel=heightAboveGround,level=2
        typeOfLevel=heightAboveGround,level=10 typeOfLevel=hybrid,level=1 typeOfLevel=entireAtmosphere"

echo "CREATE TABLE IF NOT EXISTS PARAMID2OPTIONS (paramId INTEGER PRIMARY KEY, OPTIONS VARCHAR (500));"
echo "DELETE FROM PARAMID2OPTIONS;"

sqlite3 -separator '|' $db 'SELECT discipline, parameterCategory, parameterNumber FROM GRIB2OPTIONS ORDER BY 1, 2, 3;' |
while IFS='|' read d c n
  do
    ids=""
    for lev in $levels
      do
        grib_set -s discipline=$d,parameterCategory=$c,parameterNumber=$n,$lev $sample $w/m.grib2
        ids="$ids $(grib_get -p paramId,shortName $w/m.grib2 | tr ' ' ':')"
      done
    if [ $d -eq 192 ] && [ $c -eq 128 ]
      then
        ids="$ids $n:ECMWF-local-table-128"
      fi
    for e in $(echo $ids | tr ' ' '\n' | grep -v '^0:' | sort -t: -k1,1n -u)
      do
        id=${e%%:*}
        echo "-- $d/$c/$n -> paramId $id (${e#*:})"
        echo "INSERT INTO PARAMID2OPTIONS (paramId, OPTIONS) SELECT $id, OPTIONS FROM GRIB2OPTIONS WHERE discipline = $d AND parameterCategory = $c AND parameterNumber = $n;"
      done
  done
