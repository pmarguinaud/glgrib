
#include "version.h"

layout (location = 0) in vec2 vertexLonLat;
layout (location = 1) in float vertexHeight;

out 
#include "LANDSCAPE_VS.h"

out vec3 fragmentRelief; // Position with the relief, for the light
out vec3 fragmentOffset; // Position from the corner of the Web Mercator tiles

uniform vec3 corner = vec3 (0., 0., 0.);

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

void main()
{
  vec3 vertexPos = posFromLonLat (vertexLonLat);
  vec3 normedPos = compNormedPos (vertexPos);
  vec3 pos = compProjedPos (vertexPos, normedPos);
  pos = scalePosition (pos, normedPos, scale0);
  // Relief : on the globe only, unless the Earth is flat
  if ((proj == XYZ) && (! isflat))
    pos = pos * (1.0f + vertexHeight);
  fragmentRelief = normedPos * (1.0f + (isflat ? 0.0f : vertexHeight));
  gl_Position =  MVP * vec4 (pos, 1.);
  landscape_vs.fragmentPos = normedPos;
  // Small near the corner : interpolated without the rounding of a position close to 1
  fragmentOffset = normedPos - corner;
}
