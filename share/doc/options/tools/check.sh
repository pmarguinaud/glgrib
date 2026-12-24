#!/bin/bash
# Check the fixes of FIXES.md (options) : prints ok or FAIL for each case;
# exit status : number of failures.
# Run from the top of the source tree after the build : share/doc/options/tools/check.sh

set -u

G=$(pwd)
T=$G/share/doc/options/tools
W=${TMPDIR:-/tmp}/glgrib-options-check.$$
mkdir -p $W

export GLGRIB_PREFIX=$G
export MESA_SHADER_CACHE_DISABLE=true

g++ -std=c++11 -O2 -I$G/include $T/getopt.cc -o $W/getopt -L$G/lib -lglGrib -Wl,-rpath,$G/lib || exit 1

nfail=0

check ()
{
  local what=$1 expect=$2 got=$3
  if [ "$got" == "$expect" ]
    then
      echo "ok     $what"
    else
      echo "FAIL   $what"
      echo "       expected : $expect"
      echo "       got      : $got"
      nfail=$((nfail+1))
    fi
}

# parse=0 or parse=1, then the values asked for, on one line
getopt ()
{
  $W/getopt "$@" 2> /dev/null | tr '\n' ' ' | sed 's/ *$//'
}

N=share/glgrib/testdata/t1198c2.2/N.grb

echo "## O1 : invalid values"
check "integer abc"                  "parse=0 [--render.width][800]"           "$(getopt --render.width --render.width abc)"
check "float 1e3x"                   "parse=0"                                 "$(getopt '' --field[0].palette.min 1e3x)"
check "integer 12.5"                 "parse=0"                                 "$(getopt '' --render.width 12.5)"
check "boolean with a value"         "parse=0"                                 "$(getopt '' --coast.on yes)"
check "two values to a scalar"       "parse=0"                                 "$(getopt '' --render.width 640 480)"
check "list takes several values"    "parse=1 [--field[0].scale][1.5]"         "$(getopt --field[0].scale --field[0].scale 1.5)"
check ".off clears"                  "parse=1 [--grid.off]"                    "$(getopt --grid.on --grid.on --grid.off)"
check "range of render.width"        "parse=0"                                 "$(getopt '' --render.width 0)"
printf -- '--render.width 640 # comment\n--render.height "48#0" # "\n--coast.lines.color #ff0000 # red\n' > $W/inc.txt
check "# in quotes is not a comment" "parse=0"                                 "$(getopt '' "--{$W/inc.txt}")"
printf -- '--render.width 640 # comment\n--coast.lines.color #ff0000 # red\n' > $W/inc.txt
check "comments in an option file"  "parse=1 [--render.width][640] [--coast.lines.color][#ff0000ff]" \
                                    "$(getopt --render.width,--coast.lines.color "--{$W/inc.txt}")"

echo "## O2 : crashes and exceptions"
check "}- without a group"           "parse=0"                                 "$(getopt '' --render.width 100 '}-')"
check "group not closed"             "parse=0"                                 "$(getopt '' --field[0]-{ --scale 1.1)"
check "group"                        "parse=1 [--field[0].scale][1.1]"         "$(getopt --field[0].scale --field[0]-{ --scale 1.1 }-)"
check "short unknown option"         "parse=0"                                 "$(getopt '' --x)"
check "colour name#aa"               "parse=1 [--coast.lines.color][#ff000080]" "$(getopt --coast.lines.color --coast.lines.color 'red#80')"
check "colour from glGrib.db"        "parse=1 [--coast.lines.color][#17becf40]" "$(getopt --coast.lines.color --coast.lines.color 'cyan#40')"
check "bad colour"                   "parse=0"                                 "$(getopt '' --coast.lines.color '#12345g')"
check "date 2026-12-24"              "parse=0"                                 "$(getopt '' --scene.light.date 2026-12-24)"
check "date 2026/13/24"              "parse=0"                                 "$(getopt '' --scene.light.date 2026/13/24)"
check "date 2026/12/24"              "parse=1 [--scene.light.date][2026/12/24_00:00:00]" \
                                     "$(getopt --scene.light.date --scene.light.date 2026/12/24)"
check "block alone (former get)"     "parse=1"                                 "$(getopt '' --view.clip --view.clip.on)"
check "block with a value"           "parse=0"                                 "$(getopt '' --view.clip 1)"

echo "## O3 : exact values"
check "float digits"                 "parse=1 [--view.lon][12.345679]"         "$(getopt --view.lon --view.lon 12.3456789)"
check "short floats stay short"      "parse=1 [--view.lon][0.1]"               "$(getopt --view.lon --view.lon 0.1)"
max=$($W/getopt --field[0].palette.min 2> /dev/null | sed -n 's/^\[--field\[0\].palette.min\]\[\(.*\)\]$/\1/p')
check "largest float read back"      "parse=1 [--field[0].palette.min][$max]"  "$(getopt --field[0].palette.min --field[0].palette.min $max)"

echo "## O4 : accepted values"
check "field type SCALER"            "parse=0"                                 "$(getopt '' --field[0].type SCALER)"
check "field type in lower case"     "parse=1 [--field[0].type][VECTOR]"       "$(getopt --field[0].type --field[0].type vector)"
check "packing bits 12"              "parse=0"                                 "$(getopt '' --field[0].scalar.pack.bits 12)"
check "projection latlon"            "parse=1 [--view.projection][LATLON]"     "$(getopt --view.projection --view.projection latlon)"
check "unknown palette"              "parse=0"                                 "$(getopt '' --field[0].palette.name nosuchpalette)"
check "palette of glGrib.db"         "parse=1 [--field[0].palette.name][viridis]" "$(getopt --field[0].palette.name --field[0].palette.name viridis)"
check "text alignment list"          "parse=0"                                 "$(getopt '' --scene.text.a NW XX)"

echo "## O5, O6 : shell set"
cat > $W/set.cmd << 'EOF'
set --field[0].palette.name cold_hot
set --field[0].scale 1.01
get --field[0].palette.name
set --geopoints[0].points.size.value 4
set --render.antialiasing.off
close
EOF
out=$(timeout 120 ./bin/glgrib-egl --field[0].path $N --render.offscreen.on --shell.on --shell.script $W/set.cmd 2>&1)
check "set wins over glGrib.db"      "--field[0].palette.name cold_hot"        "$(echo "$out" | grep '^--field\[0\].palette.name' | sed 's/ *$//')"
check "geopoints set from the shell" "0"                                       "$(echo "$out" | grep -c 'geopoints\[0\]')"
check "render options fixed"         "1"                                       "$(echo "$out" | grep -c 'cannot be changed once glgrib has started')"

echo "## O3 : the options of a snapshot give the same image"
(
  cd $W
  timeout 120 $G/bin/glgrib-egl --field[0].path $G/$N --render.offscreen.on --render.offscreen.format $W/a.png \
    --scene.text.on --scene.text.s "Hello world" --scene.text.x 0.1 --scene.text.y 0.5 --view.lon 12.3456789 \
    --view.lat 46.7 --view.fov 10.123456 > /dev/null 2>&1
  opts=$(python3 -I -c "
import sys
d = open (sys.argv[1], 'rb').read (); i = 8
while i < len (d):
  n = int.from_bytes (d[i:i+4], 'big')
  if d[i+4:i+8] == b'tEXt' and d[i+8:i+15] == b'Options':
    print (d[i+16:i+8+n].decode ())
  i += 12 + n" $W/a.png)
  echo "$opts" | sed "s|$W/a.png|$W/b.png|" > $W/opts.txt
  timeout 120 $G/bin/glgrib-egl "--{$W/opts.txt}" > /dev/null 2>&1
)
check "snapshot options again"       "0"                                       "$(compare -metric AE $W/a.png $W/b.png /dev/null 2>&1)"

echo "## Test command lines and preferences of glGrib.db"
g++ -std=c++11 -O2 -I$G/include $T/parsetests.cc -o $W/parsetests -L$G/lib -lglGrib -Wl,-rpath,$G/lib
g++ -std=c++11 -O2 -I$G/include $T/dbopts.cc -o $W/dbopts -L$G/lib -lglGrib -Wl,-rpath,$G/lib
perl $T/dumptests.pl scripts/runtest.pl > $W/tests.txt
check "command lines of runtest.pl"  "0 failed"                                "$($W/parsetests $W/tests.txt 2>&1 | tail -1 | grep -o '[0-9]* failed')"
check "options of glGrib.db"         "0 failed"                                "$(sqlite3 share/glgrib/glGrib.db 'select options from CLNOMA2OPTIONS union all select options from GRIB2OPTIONS' | $W/dbopts 2>&1 | tail -1 | grep -o '[0-9]* failed')"

echo "## O7 : help"
check "one copy of geopoints"        "1"                                       "$(./bin/glgrib --help-long | grep -o '^ --geopoints\[[0-9]\]' | sort -u | wc -l)"
check "unset defaults"               "unset"                                   "$(./bin/glgrib --help-long | grep '^ --field\[0\].palette.min ' | awk '{print $NF}')"
check "values listed"                "Values : SCALAR VECTOR STREAM PARTICLE CONTOUR ISOFILL VERTICAL" \
                                     "$(./bin/glgrib --help-long --field[0].type | grep -o 'Values : .*')"
./bin/glgrib --help > /dev/null
check "--help exit status"           "0"                                       "$?"
./bin/glgrib --render.width abc > /dev/null 2>&1
check "error exit status"            "1"                                       "$?"

\rm -rf $W

echo
echo "$nfail failure(s)"
exit $nfail
