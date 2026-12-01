#include "glGrib/Projection.h"
#include "glGrib/Trigonometry.h"

#include <cmath>
#include <cctype>


namespace glGrib
{

namespace
{

// X in [-pi,pi[
float wrapPi (float x)
{
  return glm::mod (x + pi, 2.0f * pi) - pi;
}

// Max latitude of the Mercator projection (same value as in projection.h)
const float mercatorLatMax = 1.5690f;

}

int ProjectionXYZ::unproject
(const glm::vec3 & xa, const glm::vec3 & xb, glm::vec3 * xyz) const
{
  // Intersection of the line (xa, xb) with the unit sphere
  // Same arithmetic (double literals) as the original code, so that results are unchanged
  glm::vec3 u = xb - xa;
  glm::vec3 dx = xa;
  float r = 1.0f;

  float A = glm::dot (u, u);
  float B = 2. * glm::dot (dx, u);
  float C = dot (dx, dx) - r * r;
  float Delta = B * B - 4. * A * C;

  if (Delta < 0)
    return 0;

  float lambda = (-B + std::sqrt (Delta)) / (2. * A);

  *xyz = xa + lambda * u;

  return 1;
}

const glm::vec2 ProjectionLatLon::map (const glm::vec3 & p, float lonc) const
{
  float lat = std::asin (glm::clamp (p.z, -1.0f, +1.0f));
  float lon = std::atan2 (p.y, p.x);
  return glm::vec2 (wrapPi (lon - lonc), lat);
}

bool ProjectionLatLon::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  if ((std::abs (xy.x) > pi) || (std::abs (xy.y) > halfpi))
    return false;
  *p = lonlat2xyz (xy.x + lonc, xy.y);
  return true;
}

const glm::vec2 ProjectionMercator::map (const glm::vec3 & p, float lonc) const
{
  float lat = std::asin (glm::clamp (p.z, -1.0f, +1.0f));
  float lon = std::atan2 (p.y, p.x);
  lat = glm::clamp (lat, -mercatorLatMax, +mercatorLatMax);
  return glm::vec2 (wrapPi (lon - lonc), std::log (std::tan (pi / 4.0f + lat / 2.0f)));
}

bool ProjectionMercator::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  if (std::abs (xy.x) > pi)
    return false;
  float lat = 2.0f * std::atan (std::exp (xy.y)) - halfpi;
  *p = lonlat2xyz (xy.x + lonc, lat);
  return true;
}

float ProjectionMercator::scale (const glm::vec3 & p) const
{
  return 1.0f / std::max (std::sqrt (1.0f - p.z * p.z), 1.0e-6f);
}

// Stereographic projection from the opposite pole, scale 1 at the pole;
// the central meridian points downwards from the pole

const glm::vec2 ProjectionPolar::map (const glm::vec3 & p, float lonc) const
{
  const float s = sign ();
  const float cosc = std::cos (lonc), sinc = std::sin (lonc);
  float pm = + p.x * cosc + p.y * sinc;
  float pe = - p.x * sinc + p.y * cosc;
  float d = std::max (1.0f + s * p.z, 1.0e-6f);
  return glm::vec2 (s * 2.0f * pe / d, -2.0f * pm / d);
}

bool ProjectionPolar::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  const float s = sign ();
  const float cosc = std::cos (lonc), sinc = std::sin (lonc);
  // r = 2 tan (c / 2), c = angular distance to the pole
  float pe = s * xy.x / 2.0f, pm = - xy.y / 2.0f;
  float r2 = pe * pe + pm * pm;       // tan^2 (c / 2)
  float d = 2.0f / (1.0f + r2);       // 1 + s * z
  float z = s * (d - 1.0f);
  pe *= d; pm *= d;
  *p = glm::vec3 (pm * cosc - pe * sinc, pm * sinc + pe * cosc, z);
  return true;
}

float ProjectionPolar::scale (const glm::vec3 & p) const
{
  return 2.0f / std::max (1.0f + sign () * p.z, 1.0e-6f);
}

Projection::type Projection::typeFromString (std::string str)
{
  for (size_t i = 0; i < str.length (); i++)
    str[i] = std::toupper (str[i]);
#define if_type(x) if (str == #x) return x
  if_type (XYZ);
  if_type (POLAR_NORTH);
  if_type (POLAR_SOUTH);
  if_type (MERCATOR);
  if_type (LATLON);
#undef if_type
  return XYZ;
}

}
