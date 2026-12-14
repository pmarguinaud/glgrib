// Formulas shared by the shaders and the C++ code : this file is included by
// the shaders (#include "formulas.h") and by the C++ code (src/glGrib/Formulas.h,
// which defines GLGRIB_CXX). It is written in the subset common to GLSL and to
// C++ with glm : float literals with the f suffix, vec2 and vec3, no swizzles,
// no references, two-argument atan (defined as std::atan2 in C++)

#ifndef GLGRIB_FORMULAS_H
#define GLGRIB_FORMULAS_H

#ifdef GLGRIB_CXX
#define FORMULA inline
#else
#define FORMULA
const float pi = 3.1415926;  // C++ : glGrib::pi
#endif

// Coordinates of a point p of the unit sphere (radians)

FORMULA float latOfPos (vec3 p)
{
  return asin (clamp (p.z, -1.0f, +1.0f));
}

FORMULA float lonOfPos (vec3 p)
{
  return atan (p.y, p.x);
}

// Mercator

const float mercatorLatMax = 1.5690f; // Max latitude drawn

// Ordinate of latitude lat
FORMULA float mercatorY (float lat)
{
  return log (tan (pi / 4.0f + lat / 2.0f));
}

// Latitude of ordinate Y
FORMULA float mercatorLat (float Y)
{
  return 2.0f * atan (exp (Y)) - pi / 2.0f;
}

// Scale factor at p
FORMULA float mercatorScale (vec3 p)
{
  return 1.0f / max (sqrt (1.0f - p.z * p.z), 1.0e-6f);
}

// Polar stereographic projections, from the opposite pole, scale 1 at the pole;
// the central meridian lonc points downwards from the pole. s = +1 : North, -1 : South

FORMULA vec2 polarMap (vec3 p, float lonc, float s)
{
  float cosc = cos (lonc), sinc = sin (lonc);
  float pm = + p.x * cosc + p.y * sinc;
  float pe = - p.x * sinc + p.y * cosc;
  float d = max (1.0f + s * p.z, 1.0e-6f);
  return vec2 (s * 2.0f * pe / d, -2.0f * pm / d);
}

FORMULA vec3 polarUnmap (vec2 xy, float lonc, float s)
{
  float cosc = cos (lonc), sinc = sin (lonc);
  // r = 2 tan (c / 2), c = angular distance to the pole
  float pe = s * xy.x / 2.0f, pm = - xy.y / 2.0f;
  float r2 = pe * pe + pm * pm;       // tan^2 (c / 2)
  float d = 2.0f / (1.0f + r2);       // 1 + s * z
  float z = s * (d - 1.0f);
  pe *= d; pm *= d;
  return vec3 (pm * cosc - pe * sinc, pm * sinc + pe * cosc, z);
}

FORMULA float polarScale (vec3 p, float s)
{
  return 2.0f / max (1.0f + s * p.z, 1.0e-6f);
}

// Schmidt transform (stretching of a grid or of the view) : sine of the transformed
// latitude; omc2 = 1 - 1 / c^2, opc2 = 1 + 1 / c^2, c being the stretching factor.
// The inverse transform is obtained with -omc2

FORMULA float schmidtSinLat (float sinlat, float omc2, float opc2)
{
  return (omc2 + sinlat * opc2) / (opc2 + sinlat * omc2);
}

#undef FORMULA

#endif
