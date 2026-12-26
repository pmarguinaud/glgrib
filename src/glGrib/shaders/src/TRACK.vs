#include "version.h"

// Tracks of observations : one instance per segment, a quad widened on the screen, so that
// the width in pixels does not depend on the direction of the segment (vertical segments
// of soundings included)

layout (location = 0) in vec4 aP0;   // First end : longitude, latitude (radians), height (Earth radii), value
layout (location = 1) in vec4 aP1;   // Second end

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

uniform float width = 2.0f;          // Pixels
uniform float pixel = 0.0025f;       // Normalized device units per pixel (vertically)
uniform float ratio = 1.0f;          // Width / height of the window

out float trackVal;
out vec3 lightNormal;   // Normal to the sphere, for the light

// Position of an end, in the world (globe), or on the map (plane projections)
vec3 endPos (vec4 p)
{
  vec3 vertexPos = posFromLonLat (p.xy);
  if (proj == XYZ)
    {
      // Slightly above the surface (as the coastlines), so that tracks at the ground are not
      // hidden by the Earth
      vec3 pos = applySchmidt (vertexPos) * scale0;
      return pos * (1.002f + p.z);
    }
  vec3 normedPos = compNormedPos (vertexPos);
  vec3 pos = compProjedPos (vertexPos, normedPos);
  return scalePosition (pos, normedPos, length (vertexPos));
}

void main ()
{
  // Vertices 0, 1 at the first end, 2, 3 at the second end ; 0, 3 on the left side, so that
  // the triangles (0, 1, 2) and (2, 3, 0) face the viewer, whatever the direction
  bool second = (gl_VertexID == 2) || (gl_VertexID == 3);
  float side = ((gl_VertexID == 0) || (gl_VertexID == 3)) ? +1.0f : -1.0f;

  vec4 c0 = MVP * vec4 (endPos (aP0), 1.0f);
  vec4 c1 = MVP * vec4 (endPos (aP1), 1.0f);

  // Direction on the screen (pixels are square : x scaled by the ratio)
  vec2 s0 = c0.xy / c0.w, s1 = c1.xy / c1.w;
  vec2 d = (s1 - s0) * vec2 (ratio, 1.0f);
  float l = length (d);
  vec2 t = l > 1.0e-12 ? d / l : vec2 (1.0f, 0.0f);
  vec2 n = vec2 (-t.y, t.x);

  // Half width across, and half width along to close the joints
  float w = 0.5f * width * pixel;
  vec2 offset = (side * n + (second ? +t : -t)) * w;
  offset.x = offset.x / ratio;

  // Last end computed : clip distances of this vertex (plane projections)
  vec4 c = second ? c1 : c0;
  if (proj != XYZ)
    {
      endPos (second ? aP1 : aP0);
      clipAtOffset (offset);
    }

  gl_Position = c + vec4 (offset * c.w, 0.0f, 0.0f);

  // Plane projections : in front of the map
  if (proj != XYZ)
    gl_Position.z = -0.99f * gl_Position.w;

  trackVal = second ? aP1.w : aP0.w;
  lightNormal = posFromLonLat (second ? aP1.xy : aP0.xy);
}
