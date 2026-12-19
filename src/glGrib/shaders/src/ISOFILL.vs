
#include "version.h"

// Isofill : the value of each vertex is interpolated by the GPU,
// the band is chosen per fragment (see ISOFILL.fs)

layout(location = 0) in vec2  vertexLonLat;
layout(location = 1) in float vertexVal;

out 
#include "ISOFILL_VS.h"

uniform mat4 MVP;
uniform float valmis;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

void main ()
{
  vec3 vertexPos = posFromLonLat (vertexLonLat);
  vec3 normedPos = compNormedPos (vertexPos);
  vec3 pos = compProjedPos (vertexPos, normedPos);
  pos = scalePosition (pos, normedPos, scale0);

  gl_Position =  MVP * vec4 (pos, 1.);

  isofill_vs.fragmentPos = normedPos;
  isofill_vs.fragmentVal = vertexVal;
  // Triangles touching a missing value are discarded (as SCALAR)
  isofill_vs.fragmentMis = vertexVal == valmis ? 1.0 : 0.0;
}
