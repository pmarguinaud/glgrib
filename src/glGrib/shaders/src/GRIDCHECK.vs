// Coordinates of the grid points computed by the shaders, written to a buffer
// so that share/doc/projection/tools/gridcheck.cc can compare them with
// those of the C++ code. Drawn as points, with GL_RASTERIZER_DISCARD.
// Also writes, for the position p of each point, the latitude computed with
// asin (p.z) and with latOfPos (p), and the position after the Schmidt
// transform of the view (applySchmidt, and the former formula with asin), to
// measure the accuracy of both on the GPU

#include "version.h"

layout(location = 0) in vec2 vertexLonLat;

#include "geometry.h"
#include "schmidt.h"

const int gridcheck_idx = 7;
const int gridcheck_lat_idx = 8;
const int gridcheck_schmidt_idx = 9;

layout (std430, binding=gridcheck_idx) buffer gridcheck
{
  float gridcheck_lonlat[];
};

layout (std430, binding=gridcheck_lat_idx) buffer gridcheck_lat
{
  float gridcheck_latofpos[];
};

layout (std430, binding=gridcheck_schmidt_idx) buffer gridcheck_sch
{
  float gridcheck_schmidt[];
};

// Former applySchmidt, with asin
vec3 applySchmidtAsin (vec3 pos)
{
  float c2 = schmidt_stretch * schmidt_stretch;
  float omc2 = 1.0f - 1.0f / c2, opc2 = 1.0f + 1.0f / c2;
  vec3 XYZ = schmidt_roti * pos;
  XYZ = XYZ / length (XYZ);
  float lon = atan (XYZ.y, XYZ.x);
  float lat = asin (XYZ.z);
  float sincoordy = sin (lat);
  float w = (omc2 + sincoordy * opc2) / (opc2 + sincoordy * omc2);
  lat = asin (min (+1.0, max (-1.0, w)));
  XYZ = vec3 (cos (lon) * cos (lat), sin (lon) * cos (lat), sin (lat));
  XYZ = schmidt_rotd * XYZ;
  return XYZ / length (XYZ);
}

void main ()
{
  vec2 lonlat = getVertexLonLat (gl_VertexID);
  gridcheck_lonlat[2*gl_VertexID+0] = lonlat.x;
  gridcheck_lonlat[2*gl_VertexID+1] = lonlat.y;
  vec3 p = vec3 (cos (lonlat.x) * cos (lonlat.y), sin (lonlat.x) * cos (lonlat.y), sin (lonlat.y));
  gridcheck_latofpos[5*gl_VertexID+0] = p.x;
  gridcheck_latofpos[5*gl_VertexID+1] = p.y;
  gridcheck_latofpos[5*gl_VertexID+2] = p.z;
  gridcheck_latofpos[5*gl_VertexID+3] = asin (clamp (p.z, -1.0f, +1.0f));
  gridcheck_latofpos[5*gl_VertexID+4] = latOfPos (p);
  vec3 q1 = applySchmidtAsin (p), q2 = applySchmidt (p);
  gridcheck_schmidt[6*gl_VertexID+0] = q1.x;
  gridcheck_schmidt[6*gl_VertexID+1] = q1.y;
  gridcheck_schmidt[6*gl_VertexID+2] = q1.z;
  gridcheck_schmidt[6*gl_VertexID+3] = q2.x;
  gridcheck_schmidt[6*gl_VertexID+4] = q2.y;
  gridcheck_schmidt[6*gl_VertexID+5] = q2.z;
  gl_Position = vec4 (0.0f, 0.0f, 0.0f, 1.0f);
}
