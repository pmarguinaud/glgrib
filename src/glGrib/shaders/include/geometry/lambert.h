
#include "grids.h"

uniform float geometry_lambert_p_pj_ref_pt_lon;
uniform float geometry_lambert_p_pj_ref_pt_lat;
uniform float geometry_lambert_p_pj_pole;
uniform float geometry_lambert_p_pj_r_equateur;
uniform float geometry_lambert_p_pj_kl;
uniform int   geometry_lambert_Nx;
uniform int   geometry_lambert_Ny;
uniform int   geometry_lambert_Nux;
uniform int   geometry_lambert_Nuy;
uniform float geometry_lambert_DxInMetres;
uniform float geometry_lambert_DyInMetres;
uniform float geometry_lambert_center_xy_x;
uniform float geometry_lambert_center_xy_y;

vec2 getLambertVertexLonLat (int jglo)
{
  LambertProj p = LambertProj (geometry_lambert_p_pj_ref_pt_lon, geometry_lambert_p_pj_ref_pt_lat,
                               geometry_lambert_p_pj_pole, geometry_lambert_p_pj_r_equateur,
                               geometry_lambert_p_pj_kl);
  LambertGrid g = LambertGrid (geometry_lambert_Nx, geometry_lambert_Nux, geometry_lambert_Nuy,
                               geometry_lambert_DxInMetres, geometry_lambert_DyInMetres,
                               geometry_lambert_center_xy_x, geometry_lambert_center_xy_y);
  return lambertGridLonLat (p, g, jglo);
}  

