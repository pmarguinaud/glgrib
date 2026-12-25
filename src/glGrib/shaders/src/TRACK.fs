#include "version.h"
#include "palette.h"

in float trackVal;
in vec3 lightNormal;
out vec4 color;

uniform vec4 color0;
uniform bool lcolor0;
uniform float palmin;
uniform float palmax;

#include "light.h"

void main ()
{
  if (lcolor0)
    {
      color = color0;
    }
  else
    {
      float rgba_size2 = float (rgba_size - 2);
      float x = palmax > palmin ? (trackVal - palmin) / (palmax - palmin) : 0.0f;
      int pal = max (1, min (int (1 + rgba_size2 * x), rgba_size-1));
      color = rgba_[pal];
    }
  if (color == vec4 (0.0f))
    discard;
  if (light)
    color.rgb = lightFactor (normalize (lightNormal)) * color.rgb;
}
