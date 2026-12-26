#include "version.h"
#include "palette.h"

in float pointVal;
in vec3 centerVec;
flat in float pointRad;
in vec3 lightNormal;
out vec4 color;

uniform vec4 color0;

uniform bool lcolor0;

#include "light.h"


void main()
{
  if (lcolor0)
    {
      color.r = color0.r;
      color.g = color0.g;
      color.b = color0.b;
      color.a = color0.a;
    }
  else
    {
      color = paletteColor (pointVal);
    }
  if (color.r == 0. && color.g == 0. 
   && color.b == 0. && color.a == 0.)
    discard;

  if (light)
    color.rgb = lightFactor (normalize (lightNormal)) * color.rgb;

  if(false){
  // Round shape
  if (length (centerVec) > pointRad)
    discard;
  }else if(false){
  // Diamond shape
  if (abs (centerVec.x) + abs (centerVec.y) + abs (centerVec.z) > pointRad)
    discard;
  }

}
