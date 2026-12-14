#include "glGrib/Projection.h"
#include "glGrib/Trigonometry.h"
#include "Formulas.h"

#include <cmath>
#include <cctype>
#include <stdexcept>


namespace glGrib
{

namespace
{

// X in [-pi,pi[
float wrapPi (float x)
{
  return glm::mod (x + pi, 2.0f * pi) - pi;
}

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
  float lat = formulas::latOfPos (p);
  float lon = formulas::lonOfPos (p);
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
  float lat = formulas::latOfPos (p);
  float lon = formulas::lonOfPos (p);
  lat = glm::clamp (lat, -formulas::mercatorLatMax, +formulas::mercatorLatMax);
  return glm::vec2 (wrapPi (lon - lonc), formulas::mercatorY (lat));
}

bool ProjectionMercator::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  if (std::abs (xy.x) > pi)
    return false;
  float lat = formulas::mercatorLat (xy.y);
  *p = lonlat2xyz (xy.x + lonc, lat);
  return true;
}

float ProjectionMercator::scale (const glm::vec3 & p) const
{
  return formulas::mercatorScale (p);
}

// Stereographic projection from the opposite pole, scale 1 at the pole;
// the central meridian points downwards from the pole

const glm::vec2 ProjectionPolar::map (const glm::vec3 & p, float lonc) const
{
  return formulas::polarMap (p, lonc, sign ());
}

bool ProjectionPolar::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  *p = formulas::polarUnmap (xy, lonc, sign ());
  return true;
}

float ProjectionPolar::scale (const glm::vec3 & p) const
{
  return formulas::polarScale (p, sign ());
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
  throw std::runtime_error ("Unknown projection `" + str
                          + "' : valid projections are XYZ, LATLON, MERCATOR, POLAR_NORTH, POLAR_SOUTH");
}

}
