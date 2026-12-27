
#include "version.h"

layout(location = 0) in vec2  vertexLonLat;
layout(location = 1) in float vertexVal;
layout(location = 2) in float vertexHeight;
layout(location = 3) in vec3  vertexMPIView;
layout(location = 4) in float vertexMask;


out 
#include "SCALAR_VS.h"

out vec3 fragmentRelief; // Position with the relief, for the light
out float maskFlag;

uniform mat4 MVP;
uniform float height_scale = 0.0;
uniform float height_offset = 0.0;
uniform int frame = 0;
uniform bool useVertexMask = false;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

const float rad2deg = 180.0 / pi;
const float deg2rad = pi / 180.0;

#include "geometry.h"
#include "mpiview.h"

void main ()
{
  vec2 vertexLonLat_ = getVertexLonLat (gl_VertexID);

  scalar_vs.fragmentValFlat = vertexVal;
  scalar_vs.fragmentMPIFlat = vertexMPIView.x;

  vec3 vertexPos = posFromLonLat (vertexLonLat_);
  vec3 normedPos = compNormedPos (vertexPos);
  vec3 pos = compProjedPos (vertexPos, normedPos);
  pos = scalePosition (pos, normedPos, scale0);

  if (proj == XYZ)
    pos = pos * (1.0f + height_offset + height_scale * vertexHeight);

  pos = mpiviewDisplace (pos, vertexMPIView.yz);
    
  gl_Position =  MVP * vec4 (pos, 1.);

  scalar_vs.fragmentVal = vertexVal;
  scalar_vs.fragmentMPI = vertexMPIView.x;
  scalar_vs.fragmentPos = normedPos;
  scalar_vs.missingFlag = vertexVal == 0 ? 1. : 0.;
  fragmentRelief = normedPos * (1.0f + height_offset + height_scale * vertexHeight);

  maskFlag = ((vertexMask < frame) && useVertexMask) ? 1. : 0.;

}
