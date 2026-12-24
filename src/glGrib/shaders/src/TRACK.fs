#include "version.h"
#include "palette.h"

in float trackVal;
out vec4 color;

uniform vec4 color0;
uniform bool lcolor0;

void main ()
{
  if (lcolor0)
    {
      color = color0;
    }
  else
    {
      color = paletteColor (trackVal);
    }
  if (color == vec4 (0.0f))
    discard;
}
