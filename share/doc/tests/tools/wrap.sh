#!/bin/bash
# glgrib-egl with more options: GLGRIB_REAL (the binary) is run with the
# arguments given by runtest.pl followed by $GLGRIB_EXTRA.
# Example: GLGRIB_BIN=wrap.sh GLGRIB_REAL=bin/glgrib-egl
#          GLGRIB_EXTRA='--render.antialiasing.off' repeat.sh ...
exec $GLGRIB_REAL "$@" $GLGRIB_EXTRA
