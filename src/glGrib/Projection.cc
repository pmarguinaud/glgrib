#include "glGrib/Projection.h"
#include "glGrib/Trigonometry.h"
#include "Formulas.h"

#include <algorithm>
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

// The cone is almost a cylinder when its standard parallels are close to the equator
const float latParMin = 5.0f * deg2rad, latParMax = 89.0f * deg2rad;

float adjustParallel (float lat)
{
  return (lat < 0.0f ? -1.0f : +1.0f) * glm::clamp (std::abs (lat), latParMin, latParMax);
}

// Range of X of the corners of a window
void xRange (const glm::vec2 corner[4], float * xmin, float * xmax)
{
  *xmin = +1.0e+6f; *xmax = -1.0e+6f;
  for (int i = 0; i < 4; i++)
    {
      *xmin = std::min (*xmin, corner[i].x);
      *xmax = std::max (*xmax, corner[i].x);
    }
}

// Closed lines : edges of the maps

std::vector<glm::vec2> rectangle (float x, float y)
{
  return {glm::vec2 (-x, -y), glm::vec2 (+x, -y), glm::vec2 (+x, +y), glm::vec2 (-x, +y), glm::vec2 (-x, -y)};
}

const int nOutline = 360; // Segments of a circle, or of a side of the map

std::vector<glm::vec2> circle (float r)
{
  std::vector<glm::vec2> xy;
  for (int i = 0; i <= nOutline; i++)
    {
      const float a = twopi * static_cast<float> (i % nOutline) / static_cast<float> (nOutline);
      xy.push_back (r * glm::vec2 (std::cos (a), std::sin (a)));
    }
  return xy;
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

void ProjectionLatLon::getLonRange (const glm::vec2 corner[4], float * dlonmin, float * dlonmax) const
{
  xRange (corner, dlonmin, dlonmax);
}

void ProjectionMercator::getLonRange (const glm::vec2 corner[4], float * dlonmin, float * dlonmax) const
{
  xRange (corner, dlonmin, dlonmax);
}

const glm::vec2 ProjectionCut::map (const glm::vec3 & p, float lonc) const
{
  return forward (wrapPi (formulas::lonOfPos (p) - lonc), formulas::latOfPos (p));
}

bool ProjectionCut::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  float dlon, lat;
  if ((! inverse (xy, &dlon, &lat)) || (! (std::abs (dlon) <= pi)))
    return false;
  *p = lonlat2xyz (dlon + lonc, lat);
  return true;
}

bool ProjectionPseudoCylindrical::inverse (const glm::vec2 & xy, float * dlon, float * lat) const
{
  if ((xy.y < ordinate (-halfpi)) || (xy.y > ordinate (+halfpi)))
    return false;
  *lat = latitude (xy.y);
  const float f = factor (*lat);
  if (std::abs (xy.x) > pi * f)
    return false;
  *dlon = f > 0.0f ? xy.x / f : 0.0f;
  return true;
}

void ProjectionPseudoCylindrical::getLonRange (const glm::vec2 corner[4], float * dlonmin, float * dlonmax) const
{
  float xmin, xmax;
  xRange (corner, &xmin, &xmax);

  // Range of latitudes
  const float Ymin = ordinate (-halfpi), Ymax = ordinate (+halfpi);
  float latmin = +halfpi, latmax = -halfpi;
  for (int i = 0; i < 4; i++)
    {
      const float lat = latitude (glm::clamp (corner[i].y, Ymin, Ymax));
      latmin = std::min (latmin, lat);
      latmax = std::max (latmax, lat);
    }

  // The factor has no minimum inside a range of latitudes, and its maximum is at the
  // equator or at the ends
  const float f1 = factor (latmin), f2 = factor (latmax);
  const float fmin = std::max (std::min (f1, f2), 1.0e-4f);
  float fmax = std::max (f1, f2);
  if ((latmin < 0.0f) && (latmax > 0.0f))
    fmax = std::max (fmax, factor (0.0f));
  fmax = std::max (fmax, fmin);

  *dlonmin = xmin / (xmin < 0.0f ? fmin : fmax);
  *dlonmax = xmax / (xmax > 0.0f ? fmin : fmax);
}

float ProjectionMollweide::factor (float lat) const
{
  return formulas::mollweideFactor (lat);
}

float ProjectionMollweide::ordinate (float lat) const
{
  return formulas::mollweideY (lat);
}

float ProjectionMollweide::latitude (float Y) const
{
  const float t = std::asin (glm::clamp (Y / std::sqrt (2.0f), -1.0f, +1.0f));
  return std::asin (glm::clamp ((2.0f * t + std::sin (2.0f * t)) / pi, -1.0f, +1.0f));
}

float ProjectionRobinson::factor (float lat) const
{
  return formulas::robinsonFactor (lat);
}

float ProjectionRobinson::ordinate (float lat) const
{
  return formulas::robinsonY (lat);
}

float ProjectionRobinson::latitude (float Y) const
{
  // Y increases with the latitude, with a slope between 0.4 and 1
  float lat = Y;
  for (int i = 0; i < 8; i++)
    lat = glm::clamp (lat - (formulas::robinsonY (lat) - Y) / formulas::robinsonDY (lat), -halfpi, +halfpi);
  return lat;
}

float ProjectionRobinson::scale (const glm::vec3 & p) const
{
  return formulas::robinsonScale (formulas::latOfPos (p));
}

float ProjectionCollignon::factor (float lat) const
{
  return formulas::collignonFactor (lat);
}

float ProjectionCollignon::ordinate (float lat) const
{
  return formulas::collignonY (lat);
}

float ProjectionCollignon::latitude (float Y) const
{
  // 1 - sin (lat) = 2 sin^2 (pi / 4 - lat / 2)
  const float s = (1.0f - Y / std::sqrt (pi)) / std::sqrt (2.0f);
  return halfpi - 2.0f * std::asin (glm::clamp (s, 0.0f, 1.0f));
}

void ProjectionBonne::setParallels (float lat1, float, bool adjust)
{
  if (adjust)
    lat1 = adjustParallel (lat1);
  if (! ((std::abs (lat1) >= 0.99f * latParMin) && (std::abs (lat1) <= halfpi)))
    throw std::runtime_error ("Projection BONNE : the standard parallel must be at least 5 degrees from the equator");
  par = glm::vec4 (lat1, std::cos (lat1) / std::sin (lat1), 0.0f, 0.0f);
}

const glm::vec2 ProjectionBonne::forward (float dlon, float lat) const
{
  return formulas::bonneMap (dlon, lat, par);
}

bool ProjectionBonne::inverse (const glm::vec2 & xy, float * dlon, float * lat) const
{
  const float s = par.x < 0.0f ? -1.0f : +1.0f;
  const float y = par.y - xy.y;
  const float rho = s * std::sqrt (xy.x * xy.x + y * y);
  *lat = par.y + par.x - rho;
  if (std::abs (*lat) > halfpi)
    return false;
  const float coslat = std::cos (*lat);
  *dlon = coslat > 1.0e-6f ? rho * std::atan2 (s * xy.x, s * y) / coslat : 0.0f;
  return true;
}

void ProjectionLambert::setParallels (float lat1, float lat2, bool adjust)
{
  if (adjust)
    lat1 = lat2 = adjustParallel (lat1);

  // Constant of the cone, in double precision : the two parallels may be close to each other
  const double l1 = lat1, l2 = lat2;
  auto t = [] (double lat) { return std::tan (M_PI / 4.0 - lat / 2.0); };
  double n = std::sin (l1);
  if (std::abs (l1 - l2) > 1.0e-5)
    n = std::log (std::cos (l1) / std::cos (l2)) / std::log (t (l1) / t (l2));

  if (! ((std::abs (n) >= 0.99 * std::sin (latParMin)) && (std::abs (l1) < 1.5706) && (std::abs (l2) < 1.5706)))
    throw std::runtime_error ("Projection LAMBERT : the standard parallels must be on the same side of the equator, "
                              "at least 5 degrees from it, and not at a pole");

  const double s = n < 0.0 ? -1.0 : +1.0, m = std::abs (n);
  const double F = std::cos (l1) / (m * std::pow (t (s * l1), m));
  // Y = 0 half way between the parallels
  const double rho0 = F * std::pow (t (s * 0.5 * (l1 + l2)), m);
  par = glm::vec4 (float (m), float (F), float (rho0), float (s));
}

const glm::vec2 ProjectionLambert::forward (float dlon, float lat) const
{
  return formulas::lambertConicMap (dlon, lat, par);
}

bool ProjectionLambert::inverse (const glm::vec2 & xy, float * dlon, float * lat) const
{
  const float y = par.z - par.w * xy.y;
  const float rho = std::sqrt (xy.x * xy.x + y * y);
  *dlon = std::atan2 (xy.x, y) / par.x;
  *lat = par.w * (halfpi - 2.0f * std::atan (std::pow (rho / par.y, 1.0f / par.x)));
  return true;
}

float ProjectionLambert::scale (const glm::vec3 & p) const
{
  return formulas::lambertConicScale (formulas::latOfPos (p), par);
}

void ProjectionLambert::getLonRange (const glm::vec2 corner[4], float * dlonmin, float * dlonmax) const
{
  // Angles of the corners seen from the pole. When the window holds the pole or the cut, they
  // span more than half a turn
  float tmin = +pi, tmax = -pi;
  for (int i = 0; i < 4; i++)
    {
      const float t = std::atan2 (corner[i].x, par.z - par.w * corner[i].y);
      tmin = std::min (tmin, t);
      tmax = std::max (tmax, t);
    }
  if (tmax - tmin >= 0.99f * pi)
    return Projection::getLonRange (corner, dlonmin, dlonmax);
  *dlonmin = tmin / par.x;
  *dlonmax = tmax / par.x;
}

void ProjectionLambertAzimuthal::setParallels (float lat1, float, bool)
{
  par = glm::vec4 (std::sin (lat1), std::cos (lat1), 0.0f, 0.0f);
}

const glm::vec2 ProjectionLambertAzimuthal::map (const glm::vec3 & p, float lonc) const
{
  return formulas::lambertAzimuthalMap (p, lonc, par);
}

bool ProjectionLambertAzimuthal::unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const
{
  // r = 2 sin (c / 2), c = angular distance to the centre
  const float r2 = glm::dot (xy, xy);
  if (r2 >= 4.0f)
    return false;
  const float k = std::sqrt (1.0f - r2 / 4.0f), cosd = 1.0f - r2 / 2.0f; // sin (c) / r, cos (c)
  const float pe = k * xy.x, pn = k * xy.y;
  const float pm = par.y * cosd - par.x * pn, z = par.x * cosd + par.y * pn;
  const float cosc = std::cos (lonc), sinc = std::sin (lonc);
  *p = glm::vec3 (pm * cosc - pe * sinc, pm * sinc + pe * cosc, z);
  return true;
}

std::vector<glm::vec2> ProjectionLatLon::outline (float latmax, float) const
{
  return rectangle (pi, latmax);
}

std::vector<glm::vec2> ProjectionMercator::outline (float latmax, float) const
{
  return rectangle (pi, formulas::mercatorY (std::min (latmax, formulas::mercatorLatMax)));
}

std::vector<glm::vec2> ProjectionPolar::outline (float, float latpolar) const
{
  // r = 2 tan (c / 2), c = angular distance to the pole
  return circle (2.0f * std::tan (0.5f * (halfpi + latpolar)));
}

std::vector<glm::vec2> ProjectionLambertAzimuthal::outline (float, float latpolar) const
{
  // r = 2 sin (c / 2), c = angular distance to the centre
  return circle (2.0f * std::sin (0.5f * (halfpi + latpolar)));
}

void ProjectionCut::getLatRange (float, float * latmin, float * latmax) const
{
  *latmin = -halfpi;
  *latmax = +halfpi;
}

void ProjectionLambert::getLatRange (float latpolar, float * latmin, float * latmax) const
{
  // From the pole of the cone to latitude latpolar of the other hemisphere
  *latmin = par.w > 0.0f ? -latpolar : -halfpi;
  *latmax = par.w > 0.0f ? +halfpi : +latpolar;
}

std::vector<glm::vec2> ProjectionCut::outline (float, float latpolar) const
{
  // Along the two sides of the cut and the two ends (which may be points)
  float latmin, latmax;
  getLatRange (latpolar, &latmin, &latmax);

  std::vector<glm::vec2> xy;
  auto side = [this, &xy] (float dlon1, float lat1, float dlon2, float lat2)
  {
    for (int i = 0; i < nOutline; i++)
      {
        const float a = static_cast<float> (i) / static_cast<float> (nOutline);
        xy.push_back (forward (dlon1 + a * (dlon2 - dlon1), lat1 + a * (lat2 - lat1)));
      }
  };

  side (-pi, latmin, +pi, latmin);
  side (+pi, latmin, +pi, latmax);
  side (+pi, latmax, -pi, latmax);
  side (-pi, latmax, -pi, latmin);
  xy.push_back (xy[0]);

  return xy;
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
  if_type (MOLLWEIDE);
  if_type (ROBINSON);
  if_type (COLLIGNON);
  if_type (BONNE);
  if_type (LAMBERT);
  if_type (LAMBERT_AZIMUTHAL);
#undef if_type
  throw std::runtime_error ("Unknown projection `" + str
                          + "' : valid projections are XYZ, LATLON, MERCATOR, POLAR_NORTH, POLAR_SOUTH, "
                            "MOLLWEIDE, ROBINSON, COLLIGNON, BONNE, LAMBERT, LAMBERT_AZIMUTHAL");
}

}
