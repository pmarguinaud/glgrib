
#include "version.h"

in 
#include "VECTOR_VS.h"

out vec4 color;

uniform vec4 color0;

#include "unpack.h"
#include "enlight.h"
#include "thicklinefrag.h"

void main ()
{

  if ((vector_vs.dash < vector_vs.dash_end) && (fract (vector_vs.dash) > 0.55))
    discard;

  if (outsideThickLine (vector_vs.cap))
    discard;

  if (color0 != vec4 (0.0f, 0.0f, 0.0f, 0.0f))
    {
      color = color0;
    }
  else
    {
      color = enlightFragment (vector_vs.fragmentPos, vector_vs.fragmentVal, 0.0f, 0.0f);
    }

}

