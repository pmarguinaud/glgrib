#include "version.h"

in
#include "SCALAR_VS.h"

in vec3 fragmentRelief;
in float maskFlag;

out vec4 color;

uniform bool reliefLight = false;

#include "unpack.h"
#include "enlight.h"

void main ()
{
  if (abs (scalar_vs.fragmentMPI - scalar_vs.fragmentMPIFlat) > 0.0001)
    discard;
  if (maskFlag > 0.)
    discard;
  vec3 normal = reliefLight ? reliefNormal (fragmentRelief, scalar_vs.fragmentPos) 
                            : scalar_vs.fragmentPos;
  color = enlightFragment (normal, scalar_vs.fragmentVal, 
                           scalar_vs.missingFlag, scalar_vs.fragmentValFlat);
}
