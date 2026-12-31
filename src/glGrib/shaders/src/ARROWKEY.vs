#include "version.h"

// Reference arrow : shaft and head, 3 segments, in the frame of the window
uniform mat4 MVP;
uniform float x0 = 0.80;
uniform float x1 = 0.95;
uniform float y0 = 0.05;
uniform float head = 0.01;
uniform bool box = false;  // Box behind the arrow : 2 triangles
uniform float bx0, bx1, by0, by1;

out vec3 cap;

#include "thickline.h"

vec4 shapePosition (int vertexId)
{
  vec2 pos;

  if (box)
    {
      int k = vertexId;
           if ((k == 0) || (k == 3)) pos = vec2 (bx0, by0);
      else if (k == 1)               pos = vec2 (bx1, by0);
      else if ((k == 2) || (k == 4)) pos = vec2 (bx1, by1);
      else                           pos = vec2 (bx0, by1);
    }
  else if (vertexId == 0) pos = vec2 (x0, y0);
  else if (vertexId == 1) pos = vec2 (x1, y0);
  else if (vertexId == 2) pos = vec2 (x1, y0);
  else if (vertexId == 3) pos = vec2 (x1 - head, y0 + head);
  else if (vertexId == 4) pos = vec2 (x1, y0);
  else                       pos = vec2 (x1 - head, y0 - head);

  return MVP * vec4 (0., pos.x, pos.y, 1.);
}

void main ()
{
  cap = vec3 (0.0, 0.0, 0.0);
  if ((line_width > 0.0) && (! box))
    {
      const int k = gl_VertexID / 6;
      gl_Position = thickLine (shapePosition (2 * k), shapePosition (2 * k + 1), gl_VertexID % 6, cap);
    }
  else
    {
      gl_Position = shapePosition (gl_VertexID);
    }
}
