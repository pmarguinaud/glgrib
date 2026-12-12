#include "version.h"

// Reference arrow : shaft and head, 3 segments, in the frame of the window
uniform mat4 MVP;
uniform float x0 = 0.80;
uniform float x1 = 0.95;
uniform float y0 = 0.05;
uniform float head = 0.01;
uniform bool box = false;  // Box behind the arrow : 2 triangles
uniform float bx0, bx1, by0, by1;

void main()
{
  vec2 pos;

  if (box)
    {
      int k = gl_VertexID;
           if ((k == 0) || (k == 3)) pos = vec2 (bx0, by0);
      else if (k == 1)               pos = vec2 (bx1, by0);
      else if ((k == 2) || (k == 4)) pos = vec2 (bx1, by1);
      else                           pos = vec2 (bx0, by1);
    }
  else if (gl_VertexID == 0) pos = vec2 (x0, y0);
  else if (gl_VertexID == 1) pos = vec2 (x1, y0);
  else if (gl_VertexID == 2) pos = vec2 (x1, y0);
  else if (gl_VertexID == 3) pos = vec2 (x1 - head, y0 + head);
  else if (gl_VertexID == 4) pos = vec2 (x1, y0);
  else                       pos = vec2 (x1 - head, y0 - head);

  gl_Position =  MVP * vec4 (0., pos.x, pos.y, 1.);
}
