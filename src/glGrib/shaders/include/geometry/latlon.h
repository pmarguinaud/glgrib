
#include "grids.h"

uniform float geometry_latlon_lat0;
uniform float geometry_latlon_lon0;
uniform float geometry_latlon_dlat;
uniform float geometry_latlon_dlon;
uniform int   geometry_latlon_Ni;
uniform int   geometry_latlon_Nj;

vec2 getLatLonVertexLonLat (int jglo)
{
  LatLonGrid g = LatLonGrid (geometry_latlon_lat0, geometry_latlon_lon0,
                             geometry_latlon_dlat, geometry_latlon_dlon,
                             geometry_latlon_Ni);
  return latlonGridLonLat (g, jglo);
}  

