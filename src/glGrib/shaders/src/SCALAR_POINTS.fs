
#include "version.h"

in float fragmentVal;
in vec3 fragmentPos;
in float missingFlag;
in vec3 fragmentNormal;
in float pointVal;
in vec3 centerVec;
flat in float pointRad;
flat in float fragmentValFlat;
flat in float maskFlag;
flat in float boundFlag;
out vec4 color;

#include "unpack.h"
#include "enlight.h"

void main ()
{
//if (length (centerVec) > pointRad)
//  discard;
//if (abs (centerVec.x) + abs (centerVec.y) + abs (centerVec.z) > pointRad)
//  discard;
  if (maskFlag > 0.)
    discard;
  // Discrete mode: a point on a boundary (a neighbour has another value) is
  // treated as the band drawn by the triangles there (missing colour, or
  // value rounded with integer.on); enlightFragment detects the band by a
  // flat value different from the value
  float valFlat = boundFlag > 0. ? -1.0 : fragmentValFlat;
  color = enlightFragment (fragmentNormal, fragmentVal, missingFlag, valFlat);
}
