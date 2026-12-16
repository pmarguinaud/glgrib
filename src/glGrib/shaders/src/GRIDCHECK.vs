// Coordinates of the grid points computed by the shaders, written to a buffer
// so that share/doc/projection/tools/gridcheck.cc can compare them with
// those of the C++ code. Drawn as points, with GL_RASTERIZER_DISCARD

#include "version.h"

layout(location = 0) in vec2 vertexLonLat;

#include "geometry.h"

const int gridcheck_idx = 7;

layout (std430, binding=gridcheck_idx) buffer gridcheck
{
  float gridcheck_lonlat[];
};

void main ()
{
  vec2 lonlat = getVertexLonLat (gl_VertexID);
  gridcheck_lonlat[2*gl_VertexID+0] = lonlat.x;
  gridcheck_lonlat[2*gl_VertexID+1] = lonlat.y;
  gl_Position = vec4 (0.0f, 0.0f, 0.0f, 1.0f);
}
