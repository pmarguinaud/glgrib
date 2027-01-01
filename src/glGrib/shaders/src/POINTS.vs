
#include "version.h"

layout (location = 0) in vec3 aPos;
layout (location = 1) in float aHgt;    // Height (Earth radii, globe only)

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

uniform float length10 = 0.01;
uniform float valmax;
uniform float pointSiz;
uniform float pointKm = 0.0f;   // > 0 : diameter of the points in km (instead of pointSiz)
uniform bool lpointSiz;
uniform bool lpointZoo = false;
uniform float ratio = 1.0f;

out float pointVal;
out vec2 pointXY;       // Position in the point : -1 to +1
out vec3 lightNormal;   // Normal to the sphere at the point, for the light

void main()
{

  vec3 centerVec;
  float pointRad;

  pointVal = aPos.z;

  vec2 pos2 = vec2 (0.0f, 0.0f);

  if (gl_VertexID == 0)
    pos2 = vec2 (-1.0f, -1.0f);
  else if (gl_VertexID == 1)
    pos2 = vec2 (+1.0f, -1.0f);
  else if (gl_VertexID == 2)
    pos2 = vec2 (+1.0f, +1.0f);
  else if (gl_VertexID == 3)
    pos2 = vec2 (-1.0f, +1.0f);

  pointXY = pos2;
  
  float lon = aPos.x;
  float lat = aPos.y;
  float siz = 0.5 * pointSiz;
  if (lpointSiz)
    siz = siz * pointVal / valmax;
  // pointKm > 0 : radius on the sphere of radius 1, from the size in km
  float rad = 0.5 * pointKm / 6371.229;
  if (lpointSiz)
    rad = rad * pointVal / valmax;
  
  vec3 pos = posFromLonLat (vec2 (lon, lat));
  lightNormal = pos;

  if (proj == XYZ)
    {
      pos = applySchmidt (pos);
      pos = pos * scale0;
      pos = pos * (1.0f + aHgt);

      vec3 northPos  = vec3 (0., 0., 1.);
      vec3 vx = normalize (cross (northPos, pos));
      vec3 vy = normalize (cross (pos, vx));

      if (lpointZoo)
        pointRad = siz * 0.02;
      else if (pointKm > 0.0f)
        pointRad = rad * scale0;
      else
        pointRad = siz * length10;

      centerVec = pointRad * (pos2.x * vx + pos2.y * vy); 
      pos = pos + centerVec;

      gl_Position = MVP * vec4 (pos, 1.);

    }
  else
    {
      float scale0 = length (pos);
      vec3 vertexPos = pos;
      vec3 normedPos = compNormedPos (vertexPos);
      vec3 pos = compProjedPos (vertexPos, normedPos);
      pos = scalePosition (pos, normedPos, scale0);

      gl_Position =  MVP * vec4 (pos, 1.);

      if ((pointKm > 0.0f) && (! lpointZoo))
        {
          // Size in km : the corners of the point, projected (the point keeps its size on
          // the sphere, whatever the scale of the projection at its position)
          vec2 corner = vec2 (lon + pos2.x * rad / max (cos (lat), 0.01f), lat + pos2.y * rad);
          vec3 cornerPos = posFromLonLat (corner);
          vec3 cornerNormed = compNormedPos (cornerPos);
          vec3 c = compProjedPos (cornerPos, cornerNormed);
          c = scalePosition (c, cornerNormed, scale0);
          // Clip distances : those of the corner (points across the cut of the map are dropped)
          gl_Position = MVP * vec4 (c, 1.);
          pointRad = 0.0f;
          centerVec = vec3 (0.0f);
          gl_Position.z = -0.99f;
          return;
        }

      // Same size in pixels as on the globe
      if (lpointZoo)
        pointRad = siz * 0.02 * proj_ndc;
      else
        pointRad = siz * length10 * proj_ndc;
      centerVec.xy = pointRad * pos2;
      centerVec.z = 0.0f;

      // Points are drawn in front of the map
      gl_Position.x = gl_Position.x + centerVec.x / ratio;
      gl_Position.y = gl_Position.y + centerVec.y;
      clipAnchor ();
      clipAtOffset (vec2 (centerVec.x / ratio, centerVec.y));
      gl_Position.z = -0.99f;


    }

}
