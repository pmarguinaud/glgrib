
#include "version.h"

uniform mat4 MVP;
uniform float xmin = 0.08;
uniform float xmax = 0.10; 
uniform float ymin = 0.05; 
uniform float ymax = 0.95;
uniform bool frame = false;
uniform float frame_width = 0.002;

flat out int rank;
out vec2 boxPos;   // Position in the bar, from 0 to 1

// 256 bands of 4 vertices from ymin to ymax; frame : the first 4
// vertices make a rectangle wider than the bar by frame_width

void main()
{
  rank = gl_VertexID / 4;
  int corn = int (mod (gl_VertexID, 4));
  int ix = int (mod (corn, 2));
  int iy = corn / 2;
  float x, y;
  if (frame)
    {
      x = ix == 0 ? xmin - frame_width : xmax + frame_width;
      y = iy == 0 ? ymin - frame_width : ymax + frame_width;
      rank = -1;
    }
  else
    {
      x = xmin + (xmax - xmin) * ix;
      y = ymin + (rank + iy) * (ymax - ymin) / 256.0;
    }
  vec2 vertexPos = vec2 (x, y);
  boxPos = (vertexPos - vec2 (xmin, ymin)) / vec2 (xmax - xmin, ymax - ymin);
  gl_Position =  MVP * vec4 (0., vertexPos.x, vertexPos.y, 1.);
}
