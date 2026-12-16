// Coordinates of the points of the data grids, shared by the shaders and the
// C++ code : this file is included by the shaders (through geometry/*.h) and by
// the C++ code (src/glGrib/Formulas.h, which defines GLGRIB_CXX). It is written
// in the same subset as formulas.h. The parameters of a grid are passed as a
// struct; the shaders build it from their uniforms, the C++ code from the
// geometry. All angles in radians

#ifndef GLGRIB_GRIDS_H
#define GLGRIB_GRIDS_H

#ifndef GLGRIB_CXX
#include "formulas.h"
#endif

#ifdef GLGRIB_CXX
#define FORMULA inline
#else
#define FORMULA
#endif

// Regular lat/lon grid; rows go southwards from lat0, columns eastwards from lon0

struct LatLonGrid
{
  float lat0, lon0, dlat, dlon;
  int Ni;
};

FORMULA float latlonGridLat (LatLonGrid g, int j)
{
  return g.lat0 - g.dlat * float (j);
}

FORMULA float latlonGridLon (LatLonGrid g, int i)
{
  return g.lon0 + g.dlon * float (i);
}

FORMULA vec2 latlonGridLonLat (LatLonGrid g, int jglo)
{
  return vec2 (latlonGridLon (g, jglo % g.Ni), latlonGridLat (g, jglo / g.Ni));
}

// Gaussian grid, possibly stretched (Schmidt) and rotated : coordy is the
// latitude of the row on the unstretched grid, pl the number of points of the row,
// c the stretching factor

FORMULA float gaussianGridLon (int jlon, int pl)
{
  return 2.0f * pi * float (jlon) / float (pl);
}

// Schmidt transform : tan (pi / 4 - lat / 2) is divided by c. This is the
// transform of schmidtSinLat, written so that it stays accurate in float near
// the poles, where the sine of the latitude is too close to 1 (sin/asin : up
// to 400 m on the first row of a T1198 c2.2 grid; this form : 3 m)
FORMULA float gaussianGridLat (float coordy, float c)
{
  if (c == 1.0f)
    return coordy;
  return pi / 2.0f - 2.0f * atan (tan (pi / 4.0f - coordy / 2.0f) / c);
}

// Position on the unit sphere after the rotation of the pole; coslat and sinlat
// are passed so that they are computed once for a whole row
FORMULA vec3 gaussianGridPos (float lon, float coslat, float sinlat, mat3 rot)
{
  return rot * vec3 (cos (lon) * coslat, sin (lon) * coslat, sinlat);
}

// Longitude and latitude after the rotation of the pole. The latitude is computed
// with atan rather than with asin (latOfPos) : asin (z) is inaccurate in float
// when z is close to 1 (1 km at the pole for a T1198 c2.2 grid), and the asin of
// the GPU drivers can be coarse (Mesa, Intel : 1 to 2 km on that grid)
FORMULA vec2 gaussianGridRotate (float lon, float coslat, float sinlat, mat3 rot)
{
  vec3 p = gaussianGridPos (lon, coslat, sinlat, rot);
  return vec2 (lonOfPos (p), atan (p.z, sqrt (p.x * p.x + p.y * p.y)));
}

// Lambert conformal conic grid (Météo-France definition : tangent cone,
// grid centred on the reference point of the projection)

struct LambertProj
{
  float refLon, refLat; // Reference point
  float pole;           // +1 : North, -1 : South
  float rEquateur;      // Radius of the equator on the cone (metres)
  float kl;             // Cone constant
};

struct LambertGrid
{
  int Nx, Nux, Nuy;     // Points per row; size of the centred grid
  float Dx, Dy;         // Mesh size (metres)
  float centerX, centerY; // Position of the centre of the grid (metres)
};

FORMULA float lambertSign (float a, float b)
{
  return b > 0.0f ? abs (a) : -abs (a);
}

// Position of point (i, j) on the cone (metres)
FORMULA vec2 lambertGridXY (LambertGrid g, int i, int j)
{
  return vec2 (float (i - g.Nux / 2) * g.Dx + g.centerX,
               float (j - g.Nuy / 2) * g.Dy + g.centerY);
}

// Longitude and latitude of a position on the cone
FORMULA vec2 lambertLonLat (LambertProj p, vec2 xy)
{
  float r = sqrt (xy.x * xy.x + xy.y * xy.y);
  float tatng;

  if (xy.y == 0.0f)
    tatng = (xy.x == 0.0f) ? pi : lambertSign (pi / 2.0f, -p.pole * xy.x);
  else
    tatng = atan (-p.pole * (xy.x / xy.y));

  float theta = pi * lambertSign (1.0f, xy.x) * (lambertSign (0.5f, p.pole * xy.y) + 0.5f) + tatng;

  return vec2 (p.refLon + theta / p.kl,
               p.pole * (pi / 2.0f - 2.0f * atan (pow (r / p.rEquateur, 1.0f / p.kl))));
}

FORMULA vec2 lambertGridLonLat (LambertProj p, LambertGrid g, int jglo)
{
  return lambertLonLat (p, lambertGridXY (g, jglo % g.Nx, jglo / g.Nx));
}

#undef FORMULA

#endif
