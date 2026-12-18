#include "version.h"

// Nearest grid point: each fragment receives the values of the three corners
// of its triangle and its barycentric coordinates, and takes the value of
// the nearest corner

layout (triangles) in;
layout (triangle_strip, max_vertices = 3) out;

in SCALAR_VS
{
  float fragmentVal;
  float fragmentMPI;
  vec3 fragmentPos;
  float missingFlag;
  flat float fragmentValFlat;
  flat float fragmentMPIFlat;
} scalar_vs[];

in vec3 fragmentRelief[];
in float maskFlag[];

out SCALAR_NEAREST_GS
{
  vec3 fragmentPos;
  vec3 fragmentRelief;
  vec3 bary;
  flat vec3 cornerVal;
  float fragmentMPI;
  flat float fragmentMPIFlat;
  float maskFlag;
} scalar_gs;

void main () 
{    
  const vec3 e[3] = vec3[3] (vec3 (1., 0., 0.), vec3 (0., 1., 0.), vec3 (0., 0., 1.));
  vec3 v = vec3 (scalar_vs[0].fragmentVal, scalar_vs[1].fragmentVal, scalar_vs[2].fragmentVal);
  for (int i = 0; i < 3; i++)
    {
      scalar_gs.fragmentPos     = scalar_vs[i].fragmentPos;
      scalar_gs.fragmentRelief  = fragmentRelief[i];
      scalar_gs.bary            = e[i];
      scalar_gs.cornerVal       = v;
      scalar_gs.fragmentMPI     = scalar_vs[i].fragmentMPI;
      scalar_gs.fragmentMPIFlat = scalar_vs[2].fragmentMPI; // provoking vertex
      scalar_gs.maskFlag        = maskFlag[i];
      gl_Position = gl_in[i].gl_Position; 
      gl_ClipDistance[0] = gl_in[i].gl_ClipDistance[0]; gl_ClipDistance[1] = gl_in[i].gl_ClipDistance[1];
      gl_ClipDistance[2] = gl_in[i].gl_ClipDistance[2]; gl_ClipDistance[3] = gl_in[i].gl_ClipDistance[3];
      EmitVertex ();
    }
  EndPrimitive ();
}  
