
#include "version.h"

out
#include "GRID_VS.h"

uniform mat4 MVP;
uniform float scale = 1.005;
uniform int resolution = 10;
uniform int nn = 100;
uniform int do_lat = 0;
uniform int interval = 4;
uniform float dlat = 0.0f;   // Degrees; 0 : use resolution
uniform float dlon = 0.0f;
uniform int klat0 = 0;       // Index of the first parallel, of the first meridian
uniform int klon0 = 0;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

void main()
{
  vec3 pos;

  int ilat, ilon, nlat, nlon;
  if (do_lat == 0)
    {
      nlat = resolution;
      nlon = nn;
      ilat = gl_VertexID / (nn + 1) + 1;
      ilon = gl_VertexID % (nn + 1);

      int jlat = nlat / 2;
      if ((2 * (nlat / 2) != nlat) && (ilat > nlat / 2))
        jlat = jlat + 1;

      grid_vs.dashed = (abs (ilat - jlat) % interval) != 0 ? 1.0f : 0.0f;
    }
  else
    {
      nlon = resolution * 2;
      nlat = nn / 2;
      ilon = gl_VertexID / (nn / 2 + 1);
      ilat = gl_VertexID % (nn / 2 + 1);
      grid_vs.dashed = (ilon % interval) != 0 ? 1.0f : 0.0f;
    }


  float lon = 2.0f * pi * float (ilon) / float (nlon);
  float lat = 0.5f * pi * float (ilat) / float (nlat / 2.0f) - 0.5 * pi;

  // Parallels at multiples of dlat
  if ((do_lat == 0) && (dlat > 0.0f))
    {
      int k = klat0 + gl_VertexID / (nn + 1);
      lat = radians (float (k) * dlat);
      grid_vs.dashed = (abs (k) % interval) != 0 ? 1.0f : 0.0f;
    }

  // Meridians at multiples of dlon
  if ((do_lat == 1) && (dlon > 0.0f))
    {
      int k = klon0 + gl_VertexID / (nn / 2 + 1);
      lon = radians (float (k) * dlon);
      grid_vs.dashed = (abs (k) % interval) != 0 ? 1.0f : 0.0f;
    }

  grid_vs.vertexPos = posFromLonLat (vec2 (lon, lat));

  if (proj == XYZ)
    {
      pos = scale * applySchmidt (grid_vs.vertexPos);
    }
  else
    {
      vec3 normedPos = compNormedPos (grid_vs.vertexPos);
      pos = compProjedPos (grid_vs.vertexPos, normedPos);
      pos = scalePosition (pos, normedPos, scale);
    }

  gl_Position =  MVP * vec4 (pos, 1.);


}
