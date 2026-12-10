#include "version.h"

in SCALAR_NEAREST_GS
{
  vec3 fragmentPos;
  vec3 fragmentRelief;
  vec3 bary;
  flat vec3 cornerVal;
  float fragmentMPI;
  flat float fragmentMPIFlat;
  float maskFlag;
} scalar_gs;

out vec4 color;

uniform bool reliefLight = false;

#include "unpack.h"
#include "enlight.h"

void main ()
{
  if (abs (scalar_gs.fragmentMPI - scalar_gs.fragmentMPIFlat) > 0.0001)
    discard;
  if (scalar_gs.maskFlag > 0.)
    discard;

  vec3 b = scalar_gs.bary;
  float val = b.x >= max (b.y, b.z) ? scalar_gs.cornerVal.x 
            : b.y >= b.z            ? scalar_gs.cornerVal.y 
            :                         scalar_gs.cornerVal.z;

  vec3 normal = reliefLight ? reliefNormal (scalar_gs.fragmentRelief, scalar_gs.fragmentPos) 
                            : scalar_gs.fragmentPos;

  color = enlightFragment (normal, val, val == 0. ? 1. : 0., val);
}
