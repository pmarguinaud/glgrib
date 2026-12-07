#include "version.h"
#include "vertical.h"


layout (std430, binding=verticalLonLat_idx) buffer verticalLonLat
{
  float lonlat[];
};

layout (std430, binding=verticalValues_idx) buffer verticalValues
{
  float values[];
};

layout (std430, binding=verticalHeight_idx) buffer verticalHeight
{
  float height[];
};

#include "schmidt.h"
#include "projection.h"
#include "scale.h"
#include "unpack.h"

out 
#include "SCALAR_VS.h"

uniform mat4 MVP;
uniform int Nx, Nz;
uniform float dz = 0.05f;
uniform bool luniformz = true;
uniform bool lconstantz = false;

void main()
{
  int i = gl_InstanceID % (Nx - 1);
  int j = gl_VertexID;
  int k = gl_InstanceID / (Nx - 1);

  float val = 0.0f;

  int di = 0, dk = 0;

  if (j == 0)
    {
      di = 0; dk = 0;
    }
  else if (j == 1)
    {
      di = 1; dk = 0;
    }
  else if (j == 2)
    {
      di = 0; dk = 1;
    }
  else if (j == 3)
    {
      di = 1; dk = 1;
    }

  int ixz = Nx*(k + dk)+(i + di);

  float z;
 
  if (luniformz)
    z = (k + dk) * dz;
  else if (lconstantz)
    z = height[k+dk];
  else
    z = height[ixz];


  // Values are normalised to [0, 1], missing values are -1; enlightFragment expects
  // values packed into (0, 1] on Nmax levels
  float u = values[ixz];
  bool missing = u < -0.5f;
  val = missing ? 0.0f : (1.0f + clamp (u, 0.0f, 1.0f) * float (Nmax - 1)) / float (Nmax);

  scalar_vs.fragmentValFlat = val;
  scalar_vs.fragmentMPIFlat = 0.0f;

  float lon = lonlat[2*(i+di)+0];
  float lat = lonlat[2*(i+di)+1];


  // A quad between two pieces of a section (a column of markers, latitude 2 pi) : its four
  // vertices are put outside the clip volume, so that nothing of it is drawn
  if ((lonlat[2*i+1] > pi) || (lonlat[2*i+3] > pi))
    {
      scalar_vs.missingFlag = 1.0f;
      gl_Position = vec4 (0.0f, 0.0f, 2.0f, 1.0f);
    }
  else
    {
      vec3 vertexPos = posFromLonLat (vec2 (lon, lat));
      vec3 normedPos = compNormedPos (vertexPos);
      vec3 pos = compProjedPos (vertexPos, normedPos);
      pos = scalePosition (pos, normedPos, scale0 * (1 + z));
      scalar_vs.missingFlag = missing ? 1.0f : 0.0f;
      // Normal of the wall (light) : normal of the plane of the quad, from its two columns
      vec3 p0 = posFromLonLat (vec2 (lonlat[2*i+0], lonlat[2*i+1]));
      vec3 p1 = posFromLonLat (vec2 (lonlat[2*i+2], lonlat[2*i+3]));
      vec3 n = cross (p0, p1);
      scalar_vs.fragmentPos = length (n) > 0.0f ? normalize (n) : normedPos;
      scalar_vs.fragmentVal = val;
      scalar_vs.fragmentMPI = 0.0f;
      gl_Position = MVP * vec4 (pos, 1);
    }

}
