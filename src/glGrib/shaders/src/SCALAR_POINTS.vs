
#version 440 core

layout(location = 0) in vec2 vertexLonLat;
layout(location = 1) in float vertexVal;
layout(location = 2) in float vertexHeight;
layout(location = 3) in vec3  vertexMPIView;
layout(location = 4) in float vertexMask;
layout(location = 5) in float vertexBound;
layout(location = 6) in vec3  vertexGrad;   // Gradient of the height (relief light)

out float fragmentVal;
out vec3 fragmentPos;
out float missingFlag;
out vec3 fragmentNormal;

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"
#include "geometry.h"
#include "mpiview.h"

out float pointVal;
out vec3 centerVec;
flat out float pointRad;
flat out float fragmentValFlat;
flat out float maskFlag;
flat out float boundFlag;

uniform float length10 = 0.01;
uniform float pointSiz = 1.0f;
uniform bool lpointZoo = false;
uniform bool factor = true;

uniform float height_scale = 0.0;
uniform float height_offset = 0.0;
uniform int frame = 0;
uniform bool useVertexMask = false;
uniform bool reliefLight = false;

void main ()
{
  vec2 vertexLonLat_ = getVertexLonLat (gl_InstanceID);

  fragmentValFlat = vertexVal;

  vec3 vertexPos = posFromLonLat (vertexLonLat_);
  vec3 pos = vertexPos;

  vec2 pos2 = vec2 (0.0f, 0.0f);

  if (gl_VertexID == 0)
    pos2 = vec2 (-1.0f, -1.0f);
  else if (gl_VertexID == 1)
    pos2 = vec2 (+1.0f, -1.0f);
  else if (gl_VertexID == 2)
    pos2 = vec2 (+1.0f, +1.0f);
  else if (gl_VertexID == 3)
    pos2 = vec2 (-1.0f, +1.0f);
  
  float siz = 0.5 * pointSiz;

  vec3 northPos  = vec3 (0., 0., 1.);
  vec3 vx = normalize (cross (northPos, pos));
  vec3 vy = normalize (cross (pos, vx));

  if (lpointZoo)
    pointRad = siz * 0.02;
  else
    pointRad = siz * length10;

 
  if (factor)
    {
      float f = scalingFactor (compNormedPos (vertexPos));
      pointRad = pointRad / f;
    }

  vec3 normedPos;

  centerVec = pointRad * (pos2.x * vx + pos2.y * vy);
  pos = vertexPos + centerVec;

  normedPos = compNormedPos (pos);
  pos = compProjedPos (vertexPos, normedPos);
  pos = scalePosition (pos, normedPos, scale0);

  if (proj == XYZ)
    pos = pos * (1.0f + height_offset + height_scale * vertexHeight);

  pos = mpiviewDisplace (pos, vertexMPIView.yz);

  maskFlag = ((vertexMask < frame) && useVertexMask) ? 1. : 0.;
  boundFlag = vertexBound;

  fragmentPos = normedPos;

  // Normal for the light: the sphere, or the relief (the surface
  // (1 + height_scale * height) * pos, as for the triangles of SCALAR)
  if (reliefLight)
    fragmentNormal = normalize (vertexPos - height_scale * vertexGrad 
                              / (1.0f + height_scale * vertexHeight));
  else
    fragmentNormal = normedPos;
  fragmentVal = vertexVal;
  missingFlag = vertexVal == 0 ? 1. : 0.;

  gl_Position =  MVP * vec4 (pos, 1.);

}
