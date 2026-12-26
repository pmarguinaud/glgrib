
#include "version.h"

layout(location = 0) in vec2 vertexLonLat;

uniform mat4 MVP;
uniform float scale = 1.005;
uniform bool far_hide = false;
uniform vec4 far_plane = vec4 (0.0, 0.0, 0.0, -1.0); // XYZ : hidden if dot (p, far_plane.xyz) < far_plane.w

#include "schmidt.h"
#include "projection.h"

void main()
{
  vec3 vertexPos = posFromLonLat (vertexLonLat);
  vec3 pos;

  if (proj == XYZ)
    {
      vec3 p = applySchmidt (vertexPos);
      pos = scale * p;
      if (far_hide)
        gl_ClipDistance[0] = dot (normalize (p), far_plane.xyz) - far_plane.w;
    }
  else
    {
      vec3 normedPos = compNormedPos (vertexPos);
      pos = compProjedPos (vertexPos, normedPos);

      pos.x = pos.x + 0.005;
    }

  gl_Position =  MVP * vec4 (pos, 1.);

}
