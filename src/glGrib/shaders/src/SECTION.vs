#include "version.h"

// Panel of a vertical section : position (heights of the window) and value
layout (location = 0) in vec3 vertexPosVal;

uniform mat4 MVP;

out vec2 pos;
out float val;

void main ()
{
  pos = vertexPosVal.xy;
  val = vertexPosVal.z;
  gl_Position = MVP * vec4 (0., pos.x, pos.y, 1.);
}
