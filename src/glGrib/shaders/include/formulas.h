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

// Coordinates of a point p (radians); p need not be of norm 1. The latitude is
// computed with atan rather than with asin (p.z) : asin is inaccurate in float
// near the poles, and the asin of some GPU drivers is coarse (Mesa, Intel :
// 1e-4 rad, 1 to 2 km)

FORMULA float latOfPos (vec3 p)
{
  return atan (p.z, sqrt (p.x * p.x + p.y * p.y));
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

// Maps cut along the meridian opposite to the central one. dlon : longitude from the central
// meridian (it may go past +/-pi, for the objects which cross the cut), lat : latitude.
// par : parameters of the projection, computed by the C++ classes (Projection.cc)

// Pseudocylindrical projections : X = dlon * factor (lat), Y (lat)

// Mollweide (equal area). The auxiliary angle t verifies 2 t + sin (2 t) = pi sin (lat);
// d = pi - 2 |t| verifies d - sin (d) = pi (1 - |sin (lat)|), solved by Newton iterations from the
// first term of the series, or given by the next one near the poles
FORMULA float mollweideD (float lat)
{
  float h = sin (0.5f * (pi / 2.0f - abs (lat)));
  float c = 2.0f * pi * h * h;
  float d = pow (6.0f * c, 1.0f / 3.0f);
  if (d < 0.3f)
    return d * (1.0f + d * d / 60.0f);
  for (int i = 0; i < 4; i++)
    d = d - (d - sin (d) - c) / (1.0f - cos (d));
  return d;
}

FORMULA float mollweideFactor (float lat)
{
  return 0.90031632f * sin (0.5f * mollweideD (lat)); // 2 sqrt (2) / pi
}

FORMULA float mollweideY (float lat)
{
  float Y = 1.41421356f * cos (0.5f * mollweideD (lat));
  return lat < 0.0f ? -Y : Y;
}

// Robinson : polynomials fitted to the table of the projection (as interpolated by PROJ), within
// 0.0015 Earth radius
FORMULA float robinsonFactor (float lat)
{
  float x = lat * lat;
  return 0.84765926f + x * (-0.09107263f + x * (-0.13742323f + x * (0.11889818f 
       + x * (-0.05135455f + x * 0.00855686f))));
}

FORMULA float robinsonY (float lat)
{
  float x = lat * lat;
  return lat * (0.95763332f + x * (0.02614108f + x * (-0.04995019f + x * (0.02248556f - x * 0.00525551f))));
}

// Derivative of robinsonY
FORMULA float robinsonDY (float lat)
{
  float x = lat * lat;
  return 0.95763332f + x * (3.0f * 0.02614108f + x * (-5.0f * 0.04995019f 
       + x * (7.0f * 0.02248556f - x * 9.0f * 0.00525551f)));
}

// Square root of the ratio of the areas
FORMULA float robinsonScale (float lat)
{
  return sqrt (robinsonFactor (lat) * robinsonDY (lat) / max (cos (lat), 1.0e-2f));
}

// Collignon (equal area) : a triangle, whose top is the North Pole
FORMULA float collignonFactor (float lat)
{
  return 1.12837917f * 1.41421356f * abs (sin (0.5f * (pi / 2.0f - lat))); // 2 / sqrt (pi) * sqrt (1 - sin (lat))
}

FORMULA float collignonY (float lat)
{
  return 1.77245385f * (1.0f - 1.41421356f * abs (sin (0.5f * (pi / 2.0f - lat))));
}

// Bonne (equal area); par = (standard parallel, its cotangent, -, -); Y = 0 on the standard parallel
FORMULA vec2 bonneMap (float dlon, float lat, vec4 par)
{
  float rho = par.y + par.x - lat;
  if (abs (rho) < 1.0e-6f)
    return vec2 (0.0f, par.y);
  float t = dlon * cos (lat) / rho;
  return vec2 (rho * sin (t), par.y - rho * cos (t));
}

// Lambert conformal conic; par = (m, F, rho0, s), s = +1 : cone on the North Pole, -1 : South Pole,
// m : constant of the cone (> 0), rho0 : distance from the pole to Y = 0
FORMULA float lambertConicRho (float lat, vec4 par)
{
  float t = max (cos (lat), 0.0f) / max (1.0f + par.w * sin (lat), 1.0e-6f);
  return par.y * pow (t, par.x);
}

FORMULA vec2 lambertConicMap (float dlon, float lat, vec4 par)
{
  float rho = lambertConicRho (lat, par), t = par.x * dlon;
  return vec2 (rho * sin (t), par.w * (par.z - rho * cos (t)));
}

FORMULA float lambertConicScale (float lat, vec4 par)
{
  float l = clamp (lat, -1.5698f, +1.5698f);
  return par.x * lambertConicRho (l, par) / cos (l);
}

// Lambert azimuthal equal area; par = (sine, cosine of the latitude of the centre, -, -)

// Cosine of the angular distance to the centre
FORMULA float lambertAzimuthalCos (vec3 p, float lonc, vec4 par)
{
  return par.x * p.z + par.y * (p.x * cos (lonc) + p.y * sin (lonc));
}

FORMULA vec2 lambertAzimuthalMap (vec3 p, float lonc, vec4 par)
{
  float cosc = cos (lonc), sinc = sin (lonc);
  float pm = + p.x * cosc + p.y * sinc;
  float pe = - p.x * sinc + p.y * cosc;
  float k = sqrt (2.0f / max (1.0f + par.x * p.z + par.y * pm, 1.0e-6f));
  return vec2 (k * pe, k * (par.y * p.z - par.x * pm));
}

// Schmidt transform (stretching of a grid or of the view), c being the stretching
// factor : tan (pi / 4 - lat / 2) is divided by c; the inverse transform is
// obtained with 1 / c. This is the same as
//   sin (lat') = (omc2 + sin (lat) * opc2) / (opc2 + sin (lat) * omc2),
//   omc2 = 1 - 1 / c^2, opc2 = 1 + 1 / c^2
// but stays accurate in float near the poles, where the sine of the latitude
// is too close to 1 (sin/asin : up to 400 m on the first row of a T1198 c2.2
// grid; this form : 3 m)

FORMULA float schmidtLat (float lat, float c)
{
  if (c == 1.0f)
    return lat;
  return pi / 2.0f - 2.0f * atan (tan (pi / 4.0f - lat / 2.0f) / c);
}

#undef FORMULA

#endif
