
#include "version.h"

layout(location = 0) in vec2 vertexLonLat;
out 
#include "MONO_VS.h"


uniform mat4 MVP;
uniform bool do_alpha = false;
uniform float scale = 1.005;

#include "schmidt.h"
#include "projection.h"

void main()
{
  vec3 vertexPos = posFromLonLat (vertexLonLat);
  vec3 pos;

  mono_vs.alpha = 1.0;

  if (proj == XYZ)
    {
      pos = scale * applySchmidt (vertexPos);
    }
  else
    {
      vec3 normedPos = compNormedPos (vertexPos);
      pos = compProjedPos (vertexPos, normedPos);

      pos.x = pos.x + 0.005;
    }

  gl_Position =  MVP * vec4 (pos, 1.);

}
