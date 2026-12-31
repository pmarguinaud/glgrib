#include "version.h"

// Outline of the map : one instance per segment
layout(location = 0) in vec3 vertexA;
layout(location = 1) in vec3 vertexB;

uniform mat4 MVP;

out vec3 cap;

#include "thickline.h"

void main ()
{
  gl_Position = thickLine (MVP * vec4 (vertexA, 1.0), MVP * vec4 (vertexB, 1.0), gl_VertexID, cap);
}
