#include "version.h"

out vec4 color;

in
#include "SCALAR_VS.h"

#include "unpack.h"
#include "enlight.h"


void main()
{
  if (scalar_vs.missingFlag > 0.0f)
    {
      discard;
    }
  else
    {
      // Normal of the wall, turned towards the light : both faces are lit
      vec3 n = dot (scalar_vs.fragmentPos, lightDir) < 0.0f ? -scalar_vs.fragmentPos : scalar_vs.fragmentPos;
      color = enlightFragment (n, scalar_vs.fragmentVal, 
                               scalar_vs.missingFlag, scalar_vs.fragmentValFlat);
    }
}
