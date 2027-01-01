#include "version.h"

// Station plots : one instance per station, a square around the station, in which the
// fragment shader draws the circle of the cloud cover

layout (location = 0) in vec3 aStation;   // Longitude, latitude (radians), cloud cover (octas ; 9 : sky obscured ; -1 : missing)

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

uniform float radius = 5.0f;         // Pixels
uniform float width = 1.5f;          // Pixels
uniform float pixel = 0.0025f;       // Normalized device units per pixel (vertically)
uniform float ratio = 1.0f;          // Width / height of the window

out vec2 stationXY;                  // Pixels from the station
flat out float stationN;
out vec3 lightNormal;                // Normal to the sphere, for the light

void main ()
{
  vec3 vertexPos = posFromLonLat (aStation.xy);
  vec3 pos;
  if (proj == XYZ)
    {
      pos = applySchmidt (vertexPos) * scale0 * 1.002f;
    }
  else
    {
      vec3 normedPos = compNormedPos (vertexPos);
      pos = compProjedPos (vertexPos, normedPos);
      pos = scalePosition (pos, normedPos, length (vertexPos));
    }

  // Corners 0 to 3 : (-1, -1), (+1, -1), (+1, +1), (-1, +1)
  vec2 corner = vec2 (((gl_VertexID == 1) || (gl_VertexID == 2)) ? +1.0f : -1.0f,
                      (gl_VertexID >= 2) ? +1.0f : -1.0f);
  float hw = radius + width + 1.0f;
  stationXY = corner * hw;

  vec2 offset = corner * hw * pixel;
  offset.x = offset.x / ratio;

  vec4 c = MVP * vec4 (pos, 1.0f);
  if (proj != XYZ)
    {
      clipAnchor ();
      clipAtOffset (offset);
    }
  gl_Position = c + vec4 (offset * c.w, 0.0f, 0.0f);

  // Plane projections : in front of the map
  if (proj != XYZ)
    gl_Position.z = -0.99f * gl_Position.w;

  stationN = aStation.z;
  lightNormal = vertexPos;
}
