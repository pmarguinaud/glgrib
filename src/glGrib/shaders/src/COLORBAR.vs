
#include "version.h"

uniform mat4 MVP;
uniform float xmin = 0.08;
uniform float xmax = 0.10; 
uniform float ymin = 0.05; 
uniform float ymax = 0.95;
uniform bool frame = false;
uniform float frame_width = 0.002;
uniform bool horizontal = false;   // Bands along x
uniform bool rect = false;         // A single rectangle xmin, xmax, ymin, ymax

flat out int rank;
out vec2 boxPos;   // Position in the bar, from 0 to 1 (y along the bar)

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
  else if (rect)
    {
      x = ix == 0 ? xmin : xmax;
      y = iy == 0 ? ymin : ymax;
      rank = 0;
    }
  else if (horizontal)
    {
      x = xmin + (rank + iy) * (xmax - xmin) / 256.0;
      y = ymax - (ymax - ymin) * ix;   // Same orientation of the triangles
    }
  else
    {
      x = xmin + (xmax - xmin) * ix;
      y = ymin + (rank + iy) * (ymax - ymin) / 256.0;
    }
  vec2 vertexPos = vec2 (x, y);
  boxPos = (vertexPos - vec2 (xmin, ymin)) / vec2 (xmax - xmin, ymax - ymin);
  if (horizontal)
    boxPos = boxPos.yx;
  gl_Position =  MVP * vec4 (0., vertexPos.x, vertexPos.y, 1.);
}
