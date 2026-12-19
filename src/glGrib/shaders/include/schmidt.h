
#include "formulas.h"

uniform mat3 schmidt_rotd;
uniform mat3 schmidt_roti;
uniform float schmidt_stretch = 2.0;
uniform bool schmidt_apply = false;

vec3 applySchmidt (vec3 pos)
{
  if (! schmidt_apply)
    return pos;

  vec3 XYZ = schmidt_roti * pos;
  XYZ = XYZ / length (XYZ);
  
  float lon = lonOfPos (XYZ);
  float lat = schmidtLat (latOfPos (XYZ), schmidt_stretch);

  float coslat = cos (lat), sinlat = sin (lat);
  float coslon = cos (lon), sinlon = sin (lon);
  
  XYZ = vec3 (coslon * coslat, sinlon * coslat, sinlat);
  XYZ = schmidt_rotd * XYZ;
  XYZ = XYZ / length (XYZ);
  
  return XYZ;
}


