#include "glGrib/GeometryProjected.h"
#include "glGrib/MD5.h"
#include "glGrib/Scanning.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace glGrib
{

namespace
{

const double PI = M_PI;

double radians (double x) { return x * PI / 180.0; }
double degrees (double x) { return x * 180.0 / PI; }

// Difference of longitudes in [-pi, pi]
double lonDiff (double a, double b) { return std::remainder (a - b, 2.0 * PI); }

glm::dvec3 lonlat2dxyz (const glm::dvec2 & p)
{
  return glm::dvec3 (std::cos (p.x) * std::cos (p.y), std::sin (p.x) * std::cos (p.y), std::sin (p.y));
}

glm::dvec2 dxyz2lonlat (const glm::dvec3 & p)
{
  return glm::dvec2 (std::atan2 (p.y, p.x), std::atan2 (p.z, std::sqrt (p.x * p.x + p.y * p.y)));
}

typedef GeometryProjected::Projection Projection;

// The formulas on the ellipsoid (eccentricity e, 0 for a sphere) are those of J. P. Snyder, Map
// projections : a working manual, USGS professional paper 1395, 1987; the numbers are his

// (15-9), as a function of the latitude; 0 at the North Pole, infinite at the South Pole
double tsfn (double lat, double e)
{
  const double s = e * std::sin (lat);
  return std::tan (PI / 4.0 - lat / 2.0) / std::pow ((1.0 - s) / (1.0 + s), e / 2.0);
}

// Inverse of tsfn (7-9)
double tsfnInv (double t, double e)
{
  double lat = PI / 2.0 - 2.0 * std::atan (t);
  if (e == 0.0)
    return lat;
  for (int i = 0; i < 8; i++)
    {
      const double s = e * std::sin (lat);
      const double l = PI / 2.0 - 2.0 * std::atan (t * std::pow ((1.0 - s) / (1.0 + s), e / 2.0));
      const bool done = std::abs (l - lat) < 1e-13;
      lat = l;
      if (done)
        break;
    }
  return lat;
}

// Radius of a parallel (14-15)
double msfn (double lat, double e)
{
  const double s = e * std::sin (lat);
  return std::cos (lat) / std::sqrt (1.0 - s * s);
}

// (3-12)
double qsfn (double lat, double e)
{
  const double s = std::sin (lat);
  if (e == 0.0)
    return 2.0 * s;
  return (1.0 - e * e) * (s / (1.0 - e * e * s * s) - std::log ((1.0 - e * s) / (1.0 + e * s)) / (2.0 * e));
}

// Lat/lon grid of a sphere whose South Pole is moved : x and y are the longitude and the latitude
// on this sphere
class RotatedLatLon : public Projection
{
public:
  RotatedLatLon (double latsp, double lonsp)
  {
    const double t = PI / 2.0 + latsp;
    // Columns
    const glm::dmat3 tilt (glm::dvec3 (std::cos (t), 0.0, std::sin (t)), glm::dvec3 (0.0, 1.0, 0.0), 
                           glm::dvec3 (- std::sin (t), 0.0, std::cos (t)));
    const glm::dmat3 turn (glm::dvec3 (std::cos (lonsp), std::sin (lonsp), 0.0), 
                           glm::dvec3 (- std::sin (lonsp), std::cos (lonsp), 0.0), glm::dvec3 (0.0, 0.0, 1.0));
    rot = turn * tilt;
    inv = glm::transpose (rot);
  }
  glm::dvec2 map   (const glm::dvec2 & p)  const override { return dxyz2lonlat (inv * lonlat2dxyz (p)); }
  glm::dvec2 unmap (const glm::dvec2 & xy) const override { return dxyz2lonlat (rot * lonlat2dxyz (xy)); }
  // Mercator; the poles, at infinity, are replaced by a close latitude
  glm::dvec2 conformal (const glm::dvec2 & xy) const override
  {
    const double latmax = PI / 2.0 - 1e-4;
    return glm::dvec2 (xy.x, - std::log (tsfn (std::max (- latmax, std::min (+ latmax, xy.y)), 0.0)));
  }
  glm::dvec2 unconformal (const glm::dvec2 & c) const override 
  { 
    return glm::dvec2 (c.x, tsfnInv (std::exp (- c.y), 0.0)); 
  }
  bool cylindrical () const override { return true; }
private:
  glm::dmat3 rot, inv;
};

// Mercator : x is the longitude, the scale is 1 at the equator
class Mercator : public Projection
{
public:
  explicit Mercator (double _e) : e (_e) {}
  glm::dvec2 map   (const glm::dvec2 & p)  const override { return glm::dvec2 (p.x, - std::log (tsfn (p.y, e))); }
  glm::dvec2 unmap (const glm::dvec2 & xy) const override { return glm::dvec2 (xy.x, tsfnInv (std::exp (- xy.y), e)); }
  bool cylindrical () const override { return true; }
private:
  double e;
};

// Polar stereographic, true at latitude latts; s = +1 : from the North Pole, -1 : from the South Pole
class PolarStereographic : public Projection
{
public:
  PolarStereographic (double latts, double _lon0, double _s, double _e) : lon0 (_lon0), s (_s), e (_e)
  {
    const double lat = std::abs (latts);
    if (std::abs (lat - PI / 2.0) < 1e-9)
      k = 2.0 / std::sqrt (std::pow (1.0 + e, 1.0 + e) * std::pow (1.0 - e, 1.0 - e)); // (21-33)
    else
      k = msfn (lat, e) / tsfn (lat, e);                                               // (21-34)
  }
  glm::dvec2 map (const glm::dvec2 & p) const override
  {
    const double r = k * tsfn (s * p.y, e), t = p.x - lon0;
    return glm::dvec2 (r * std::sin (t), - s * r * std::cos (t));
  }
  glm::dvec2 unmap (const glm::dvec2 & xy) const override
  {
    const double r = std::sqrt (xy.x * xy.x + xy.y * xy.y);
    const double t = r > 0.0 ? std::atan2 (xy.x, - s * xy.y) : 0.0;
    return glm::dvec2 (lon0 + t, s * tsfnInv (r / k, e));
  }
private:
  double lon0, s, e, k;
};

// Lambert conformal conic, with one or two standard parallels (15-1 to 15-11); the origin is the
// top of the cone
class LambertConic : public Projection
{
public:
  LambertConic (double lat1, double lat2, double _lon0, double _e) : lon0 (_lon0), e (_e)
  {
    const double m1 = msfn (lat1, e), m2 = msfn (lat2, e), t1 = tsfn (lat1, e), t2 = tsfn (lat2, e);
    n = std::abs (lat1 - lat2) < 1e-9 ? std::sin (lat1) : std::log (m1 / m2) / std::log (t1 / t2);
    if ((! std::isfinite (n)) || (std::abs (n) < 1e-6))
      throw std::runtime_error ("Lambert conformal grid : the standard parallels are not those of a cone");
    F = m1 / (n * std::pow (t1, n));
  }
  glm::dvec2 map (const glm::dvec2 & p) const override
  {
    const double r = F * std::pow (tsfn (p.y, e), n), t = n * lonDiff (p.x, lon0);
    return glm::dvec2 (r * std::sin (t), - r * std::cos (t));
  }
  glm::dvec2 unmap (const glm::dvec2 & xy) const override
  {
    const double s = n > 0.0 ? 1.0 : -1.0; // F and r have the sign of n
    const double r = std::sqrt (xy.x * xy.x + xy.y * xy.y);
    const double t = r > 0.0 ? std::atan2 (s * xy.x, - s * xy.y) : 0.0;
    return glm::dvec2 (lon0 + t / n, tsfnInv (std::pow (r / std::abs (F), 1.0 / n), e));
  }
private:
  double lon0, e, n, F;
};

// Lambert azimuthal equal area (24-17 to 24-28), through the authalic latitude
class LambertAzimuthal : public Projection
{
public:
  LambertAzimuthal (double lat1, double _lon0, double _e) : lon0 (_lon0), e (_e)
  {
    qp = qsfn (PI / 2.0, e);
    Rq = std::sqrt (qp / 2.0);
    const double beta = authalic (lat1);
    sinb1 = std::sin (beta);
    cosb1 = std::cos (beta);
    // 1 at the poles, where it is 0 / 0
    D = std::abs (cosb1) < 1e-9 ? 1.0 : msfn (lat1, e) / (Rq * cosb1);
  }
  glm::dvec2 map (const glm::dvec2 & p) const override
  {
    const double beta = authalic (p.y), sinb = std::sin (beta), cosb = std::cos (beta), l = p.x - lon0;
    const double B = Rq * std::sqrt (2.0 / (1.0 + sinb1 * sinb + cosb1 * cosb * std::cos (l)));
    return glm::dvec2 (B * D * cosb * std::sin (l), B / D * (cosb1 * sinb - sinb1 * cosb * std::cos (l)));
  }
  glm::dvec2 unmap (const glm::dvec2 & xy) const override
  {
    const glm::dvec2 u = unit (xy);
    const double r = glm::length (u);
    if (r > 2.0)
      return glm::dvec2 (NAN, NAN);
    const double c = 2.0 * std::asin (r / 2.0);
    return at (u, r, c);
  }
  // Oblique stereographic projection of the same centre
  glm::dvec2 conformal (const glm::dvec2 & xy) const override
  {
    const glm::dvec2 u = unit (xy);
    return u / std::sqrt (std::max (1e-12, 1.0 - glm::dot (u, u) / 4.0));
  }
  glm::dvec2 unconformal (const glm::dvec2 & c) const override
  {
    const glm::dvec2 u = c / std::sqrt (1.0 + glm::dot (c, c) / 4.0);
    return glm::dvec2 (u.x * Rq * D, u.y * Rq / D);
  }
  bool sameAxes () const override { return false; }
private:
  double authalic (double lat) const { return std::asin (std::max (-1.0, std::min (1.0, qsfn (lat, e) / qp))); }
  // Plane of the sphere of radius 1
  glm::dvec2 unit (const glm::dvec2 & xy) const { return glm::dvec2 (xy.x / (Rq * D), xy.y * D / Rq); }
  glm::dvec2 at (const glm::dvec2 & u, double r, double c) const
  {
    if (r == 0.0)
      return glm::dvec2 (lon0, geodetic (std::atan2 (sinb1, cosb1)));
    const double sinc = std::sin (c), cosc = std::cos (c);
    // Position on the authalic sphere; meridian lon0 at x > 0
    const glm::dvec3 p (cosc * cosb1 - u.y * sinc * sinb1 / r, u.x * sinc / r, cosc * sinb1 + u.y * sinc * cosb1 / r);
    const glm::dvec2 l = dxyz2lonlat (p);
    return glm::dvec2 (lon0 + l.x, geodetic (l.y));
  }
  // (3-18)
  double geodetic (double b) const
  {
    const double e2 = e * e, e4 = e2 * e2, e6 = e4 * e2;
    return b + (e2 / 3.0 + 31.0 * e4 / 180.0 + 517.0 * e6 / 5040.0) * std::sin (2.0 * b)
             + (23.0 * e4 / 360.0 + 251.0 * e6 / 3780.0) * std::sin (4.0 * b)
             + (761.0 * e6 / 45360.0) * std::sin (6.0 * b);
  }
  double lon0, e, qp, Rq, sinb1, cosb1, D;
};

}

bool GeometryProjected::handles (long int gridDefinitionTemplateNumber)
{
  switch (gridDefinitionTemplateNumber)
    {
      case 1: case 10: case 13: case 20: case 30: case 140:
        return true;
    }
  return false;
}

GeometryProjected::GeometryProjected (HandlePtr ghp)
{
  codes_handle * h = ghp->getCodesHandle ();

  auto getLong = [h] (const char * k)
  {
    long int val = 0;
    if ((codes_get_long (h, k, &val) != 0) || (val == CODES_MISSING_LONG))
      throw std::runtime_error (std::string ("The grid of the message has no value for ") + k);
    return val;
  };
  auto getDouble = [h] (const char * k)
  {
    double val = 0.0;
    int err = 0;
    if ((codes_get_double (h, k, &val) != 0) || codes_is_missing (h, k, &err))
      throw std::runtime_error (std::string ("The grid of the message has no value for ") + k);
    return val;
  };
  auto getAngle = [&getDouble] (const char * k) { return radians (getDouble (k)); };

  const long int type = getLong ("gridDefinitionTemplateNumber");

  Nx = getLong ("Ni");
  Ny = getLong ("Nj");
  if ((Nx < 2) || (Ny < 2))
    throw std::runtime_error ("The grid of the message has less than two rows or two columns");

  // Shape of the Earth : radius or semi-major axis (metres), eccentricity
  double a = 0.0, e = 0.0;
  long int oblate = 0;
  if ((codes_get_long (h, "earthIsOblate", &oblate) == 0) && oblate)
    {
      a = getDouble ("earthMajorAxisInMetres");
      const double b = getDouble ("earthMinorAxisInMetres");
      if (! ((a > 0.0) && (b > 0.0) && (b <= a)))
        throw std::runtime_error ("The axes of the Earth in the message are not valid");
      e = std::sqrt (1.0 - (b * b) / (a * a));
    }
  else
    {
      a = getDouble ("radius");
      if (! (a > 0.0))
        throw std::runtime_error ("The radius of the Earth in the message is not valid");
    }

  // First point, and projection
  glm::dvec2 first (getAngle ("longitudeOfFirstGridPointInDegrees"), getAngle ("latitudeOfFirstGridPointInDegrees"));

  const Scanning scanning (h);

  key = {double (type), double (Nx), double (Ny), a, e, first.x, first.y,
         double (scanning.westward ()), double (scanning.northward ())};
  auto param = [this] (double x) { key.push_back (x); return x; };

  if (type == 1)
    {
      const double latsp = param (getAngle ("latitudeOfSouthernPoleInDegrees"));
      const double lonsp = param (getAngle ("longitudeOfSouthernPoleInDegrees"));
      if (getDouble ("angleOfRotationInDegrees") != 0.0)
        throw std::runtime_error ("Rotated lat/lon grids are read only with angleOfRotation = 0");
      proj = std::make_shared<RotatedLatLon> (latsp, lonsp);

      // First and last points in rotated coordinates
      const double lat2 = param (getAngle ("latitudeOfLastGridPointInDegrees"));
      const double lon2 = param (getAngle ("longitudeOfLastGridPointInDegrees"));
      double width = scanning.westward () ? first.x - lon2 : lon2 - first.x;
      while (width <= 0.0)
        width += 2.0 * PI;
      while (width > 2.0 * PI)
        width -= 2.0 * PI;
      dx = width / (Nx - 1);
      dy = std::abs (lat2 - first.y) / (Ny - 1);
      x0 = first.x;
      y0 = first.y;
    }
  else
    {
      double scale = 1.0;
      switch (type)
        {
          case 10: case 13:
            proj = std::make_shared<Mercator> (e);
            // The mesh is given at latitude LaD
            scale = msfn (param (getAngle ("LaDInDegrees")), e);
            break;
          case 20:
            {
              const double s = param (getLong ("projectionCentreFlag") & 128 ? -1.0 : +1.0);
              const double lat = param (getAngle ("LaDInDegrees"));
              const double lon = param (getAngle ("orientationOfTheGridInDegrees"));
              proj = std::make_shared<PolarStereographic> (lat, lon, s, e);
            }
            break;
          case 30:
            {
              const double lat1 = param (getAngle ("Latin1InDegrees"));
              const double lat2 = param (getAngle ("Latin2InDegrees"));
              const double lon = param (getAngle ("LoVInDegrees"));
              proj = std::make_shared<LambertConic> (lat1, lat2, lon, e);
            }
            break;
          case 140:
            {
              const double lat = param (getAngle ("standardParallelInDegrees"));
              const double lon = param (getAngle ("centralLongitudeInDegrees"));
              proj = std::make_shared<LambertAzimuthal> (lat, lon, e);
            }
            break;
          default:
            throw std::runtime_error (std::string ("Unexpected gridDefinitionTemplateNumber ") + std::to_string (type));
        }

      const bool ij = (type == 10) || (type == 13);
      dx = param (std::abs (getDouble (ij ? "DiInMetres" : "DxInMetres"))) / (a * scale);
      dy = param (std::abs (getDouble (ij ? "DjInMetres" : "DyInMetres"))) / (a * scale);
      const glm::dvec2 xy = proj->map (first);
      x0 = xy.x;
      y0 = xy.y;
    }

  if (! ((dx > 0.0) && (dy > 0.0) && std::isfinite (x0) && std::isfinite (y0)))
    throw std::runtime_error ("The mesh or the first point of the grid of the message is not valid");

  // The loader gives the values from top to bottom, and by increasing x
  if (scanning.westward ())
    x0 -= (Nx - 1) * dx;
  if (scanning.northward ())
    y0 += (Ny - 1) * dy;

  periodic = proj->cylindrical () && (std::abs (Nx * dx - 2.0 * PI) < 1e-2 * dx);

  center = proj->conformal (gridXY ((Nx - 1) / 2.0, (Ny - 1) / 2.0));
}

glm::dvec3 GeometryProjected::gridXYZ (double i, double j) const
{
  return lonlat2dxyz (gridLonLat (i, j));
}

bool GeometryProjected::lonlat2ij (const glm::dvec2 & lonlat, double * i, double * j) const
{
  const glm::dvec2 xy = proj->map (lonlat);
  if (! (std::isfinite (xy.x) && std::isfinite (xy.y)))
    return false;
  *i = (xy.x - x0) / dx;
  *j = (y0 - xy.y) / dy;
  if (proj->cylindrical ())
    {
      // Closest turn to the centre of the grid
      const double ic = (Nx - 1) / 2.0;
      *i = ic + std::remainder (*i - ic, periodic ? Nx : 2.0 * PI / dx);
    }
  return true;
}

glm::dvec2 GeometryProjected::toConformal (const glm::dvec2 & xy) const
{
  return (proj->conformal (xy) - center) / dx;
}

glm::dvec2 GeometryProjected::fromConformal (const glm::dvec2 & c) const
{
  return proj->unconformal (c * dx + center);
}

int GeometryProjected::size () const
{
  return Nx * Ny;
}

void GeometryProjected::setup (HandlePtr, const OptionsGeometry & o)
{
  opts = o;

  grid.numberOfPoints = Nx * Ny;
  grid.numberOfTriangles = 2 * cells () * (Ny - 1);

  setupTriangles ();
  setupCoordinates ();

  if (opts.frame.on && (! periodic))
    setupFrame ();
}

void GeometryProjected::setupTriangles ()
{
  const int nc = cells ();

  if (! opts.triangle_strip.on)
    {
      grid.elementbuffer = OpenGLBufferPtr<unsigned int> (3 * grid.numberOfTriangles);
      auto ind = grid.elementbuffer->map ();
#pragma omp parallel for
      for (int j = 0; j < Ny - 1; j++)
        for (int i = 0; i < nc; i++)
          {
            const int i1 = (i + 1) % Nx;
            const int ind0 = j * Nx + i, ind1 = j * Nx + i1, ind2 = ind0 + Nx, ind3 = ind1 + Nx;
            const size_t t = 6 * (static_cast<size_t> (j) * nc + i);
            ind[t+0] = ind0; ind[t+1] = ind2; ind[t+2] = ind1;
            ind[t+3] = ind1; ind[t+4] = ind2; ind[t+5] = ind3;
          }
    }
  else
    {
      const int n = 2 * (nc + 1) + 1; // Indices of a row
      grid.ind_strip_size = n * (Ny - 1);
      grid.elementbuffer = OpenGLBufferPtr<unsigned int> (grid.ind_strip_size);
      auto ind = grid.elementbuffer->map ();
#pragma omp parallel for
      for (int j = 0; j < Ny - 1; j++)
        {
          size_t t = static_cast<size_t> (j) * n;
          for (int i = 0; i <= nc; i++)
            {
              ind[t++] = (j + 0) * Nx + i % Nx;
              ind[t++] = (j + 1) * Nx + i % Nx;
            }
          ind[t++] = OpenGL::restart;
        }
    }
}

void GeometryProjected::setupCoordinates ()
{
  crds.vertexbuffer = OpenGLBufferPtr<float> (2 * grid.numberOfPoints);
  auto lonlat = crds.vertexbuffer->map ();

#pragma omp parallel for
  for (int j = 0; j < Ny; j++)
    for (int i = 0; i < Nx; i++)
      {
        const glm::dvec2 p = gridLonLat (i, j);
        const size_t k = static_cast<size_t> (j) * Nx + i;
        lonlat[2*k+0] = p.x;
        lonlat[2*k+1] = p.y;
      }
}

void GeometryProjected::setupFrame ()
{
  frame.numberOfPoints = 2 * (Nx + Ny - 2);
  frame.vertexbuffer = OpenGLBufferPtr<float> (3 * (frame.numberOfPoints + 2));

  auto lonlat = frame.vertexbuffer->map ();

  int p = 0;
  auto push = [&] (int i, int j, float side)
  {
    const glm::dvec2 l = gridLonLat (i, j);
    lonlat[3*p+0] = l.x;
    lonlat[3*p+1] = l.y;
    lonlat[3*p+2] = side;
    p++;
  };

  for (int j = 0; j < Ny - 1; j++)
    push (0, j, 0.0f);
  for (int i = 0; i < Nx - 1; i++)
    push (i, Ny - 1, 1.0f);
  for (int j = Ny - 1; j >= 1; j--)
    push (Nx - 1, j, 0.0f);
  for (int i = Nx - 1; i >= 1; i--)
    push (i, 0, 1.0f);
  for (int j = 0; j < 2; j++)
    push (0, j, 0.0f);
}

int GeometryProjected::latlon2index (float lat, float lon) const
{
  double x, y;
  if (! lonlat2ij (glm::dvec2 (radians (lon), radians (lat)), &x, &y))
    return -1;

  x = std::floor (x + 0.5);
  y = std::floor (y + 0.5);
  if (periodic)
    x = x < 0.0 ? x + Nx : x >= Nx ? x - Nx : x;

  if ((x < 0.0) || (x >= Nx) || (y < 0.0) || (y >= Ny))
    return -1;

  return static_cast<int> (y) * Nx + static_cast<int> (x);
}

void GeometryProjected::index2latlon (int jglo, float * lat, float * lon) const
{
  const glm::dvec2 p = gridLonLat (jglo % Nx, jglo / Nx);
  *lon = p.x;
  *lat = p.y;
}

const std::string GeometryProjected::md5 () const
{
  glGrib::MD5 ctx;
  ctx.update (key.data (), key.size () * sizeof (key[0]));
  return ctx.asString ();
}

bool GeometryProjected::isEqual (const Geometry & geom) const
{
  const GeometryProjected * g = dynamic_cast<const GeometryProjected *> (&geom);
  return (g != nullptr) && (key == g->key);
}

// Add the angle (degrees) from the East to the axis of the first coordinate : of the plane, or of the 
// conformal coordinates
void GeometryProjected::applyAngle (BufferPtr<float> & angle, bool conformal) const
{
  const double eps = 1e-3;

#pragma omp parallel for
  for (int j = 0; j < Ny; j++)
    for (int i = 0; i < Nx; i++)
      {
        const glm::dvec2 l = gridLonLat (i, j);
        glm::dvec3 u;
        if (conformal)
          {
            const glm::dvec2 c = toConformal (gridXY (i, j)), d (eps, 0.0);
            u = lonlat2dxyz (proj->unmap (fromConformal (c + d))) - lonlat2dxyz (proj->unmap (fromConformal (c - d)));
          }
        else
          {
            u = gridXYZ (i + eps, j) - gridXYZ (i - eps, j);
          }
        const glm::dvec3 east (- std::sin (l.x), std::cos (l.x), 0.0);
        const glm::dvec3 north (- std::sin (l.y) * std::cos (l.x), - std::sin (l.y) * std::sin (l.x), std::cos (l.y));
        angle[static_cast<size_t> (j) * Nx + i] += degrees (std::atan2 (glm::dot (u, north), glm::dot (u, east)));
      }
}

void GeometryProjected::applyUVangle (BufferPtr<float> & angle) const
{
  applyAngle (angle, false);
}

void GeometryProjected::applyConformalAngle (BufferPtr<float> & angle) const
{
  applyAngle (angle, true);
}

void GeometryProjected::sampleStep (std::vector<int> & kept, const int step) const
{
  kept.clear ();
  for (int j = 0; j < Ny; j += step)
    for (int i = 0; i < Nx; i += step)
      kept.push_back (j * Nx + i);
}

namespace
{

// Angle between two unit vectors
double distance (const glm::dvec3 & a, const glm::dvec3 & b)
{
  return 2.0 * std::asin (std::min (1.0, glm::length (a - b) / 2.0));
}

}

float GeometryProjected::sample (std::vector<int> & kept, const int level) const
{
  kept.clear ();

  // Meshes on the sphere, at the centre and along each row
  const double ic = (Nx - 1) / 2.0, jc = (Ny - 1) / 2.0;
  const double my = distance (gridXYZ (ic, jc - 0.5), gridXYZ (ic, jc + 0.5));

  const int jstride = std::max (1, static_cast<int> (PI / (level * my)));

  for (int j = 0; j < Ny; j += jstride)
    {
      const double mx = distance (gridXYZ (ic - 0.5, j), gridXYZ (ic + 0.5, j));
      const int istride = std::max (1.0, std::min (double (Nx), std::round (jstride * my / std::max (mx, 1e-9))));
      for (int i = 0; i < Nx; i += istride)
        kept.push_back (j * Nx + i);
    }

  return jstride * my;
}

float GeometryProjected::resolution (int level) const
{
  // Length of the middle column
  double length = 0.0;
  const int n = std::min (Ny - 1, 64);
  for (int k = 0; k < n; k++)
    length += distance (gridXYZ ((Nx - 1) / 2.0, (Ny - 1) * double (k) / n), 
                        gridXYZ ((Nx - 1) / 2.0, (Ny - 1) * double (k + 1) / n));
  return length / (level == 0 ? Ny : level);
}

bool GeometryProjected::cell (int it, int * i, int * j, int ind[4]) const
{
  const int c = it / 2, nc = cells ();
  *i = c % nc;
  *j = c / nc;
  const int i1 = (*i + 1) % Nx;
  ind[0] = (*j + 0) * Nx + *i; ind[1] = (*j + 0) * Nx + i1;
  ind[2] = (*j + 1) * Nx + *i; ind[3] = (*j + 1) * Nx + i1;
  return (it % 2) == 0;
}

void GeometryProjected::getTriangleVertices (int it, int jglo[3]) const
{
  int i, j, ind[4];
  const bool first = cell (it, &i, &j, ind);
  jglo[0] = first ? ind[0] : ind[2]; 
  jglo[1] = first ? ind[2] : ind[3]; 
  jglo[2] = ind[1];
}

// I and J are the columns and the rows of the vertices; the column may be Nx on a periodic grid
void GeometryProjected::neighbours (int it, int jglo[3], int itri[3], int I[3], int J[3]) const
{
  int i, j, ind[4];
  const bool first = cell (it, &i, &j, ind);
  const int nc = cells (), nti = 2 * nc, row = j * nti;

  if (first)
    {
      jglo[0] = ind[0]; jglo[1] = ind[1]; jglo[2] = ind[2];
      I[0] = i; I[1] = i + 1; I[2] = i;
      J[0] = j; J[1] = j;     J[2] = j + 1;
      itri[0] = j > 0 ? it - nti + 1 : -1;
      itri[1] = it + 1;
      itri[2] = i > 0 ? it - 1 : periodic ? row + nti - 1 : -1;
    }
  else
    {
      jglo[0] = ind[2]; jglo[1] = ind[3]; jglo[2] = ind[1];
      I[0] = i;     I[1] = i + 1; I[2] = i + 1;
      J[0] = j + 1; J[1] = j + 1; J[2] = j;
      itri[0] = j < Ny - 2 ? it + nti - 1 : -1;
      itri[1] = i < nc - 1 ? it + 1 : periodic ? row : -1;
      itri[2] = it - 1;
    }
}

void GeometryProjected::getTriangleNeighbours (int it, int jglo[3], int itri[3], glm::vec3 xyz[3]) const
{
  int I[3], J[3];
  neighbours (it, jglo, itri, I, J);
  for (int k = 0; k < 3; k++)
    xyz[k] = glm::vec3 (gridXYZ (I[k], J[k]));
}

void GeometryProjected::getTriangleNeighbours (int it, int jglo[3], int itri[3], glm::vec2 P[3]) const
{
  int I[3], J[3];
  neighbours (it, jglo, itri, I, J);
  for (int k = 0; k < 3; k++)
    P[k] = glm::vec2 (toConformal (gridXY (I[k], J[k])));
}

bool GeometryProjected::triangleIsEdge (int it) const
{
  int i, j, ind[4];
  if (cell (it, &i, &j, ind))
    return (j == 0) || ((i == 0) && (! periodic));
  return (j == Ny - 2) || ((i == Nx - 2) && (! periodic));
}

void GeometryProjected::sampleTriangle (BufferPtr<unsigned char> & s, const unsigned char s0, const int level) const
{
  const int nc = cells (), stride = std::max (1, level);
  for (int j = 0; j < Ny - 1; j += stride)
    for (int i = 0; i < nc; i += stride)
      s[2 * (j * nc + i)] = s0;
}

int GeometryProjected::getTriangle (float lon, float lat) const
{
  double x, y;
  if (! lonlat2ij (glm::dvec2 (radians (lon), radians (lat)), &x, &y))
    return -1;

  const int nc = cells ();
  if (periodic && (x < 0.0))
    x += Nx;

  // First guess : the first triangle of the cell containing the point; points on the border
  // (within rounding) belong to the first or last cell
  auto cellOf = [] (double x, int n)
  {
    const double tol = 1e-3;
    if ((x < 0.0) && (x > - tol))
      x = 0.0;
    if ((x >= n) && (x < n + tol))
      x = n - 0.5;
    return ((x < 0.0) || (x >= n)) ? -1 : static_cast<int> (x);
  };

  const int i = cellOf (x, nc), j = cellOf (y, Ny - 1);
  if ((i < 0) || (j < 0))
    return -1;

  return locateTriangle (2 * (j * nc + i), lonlat2xyz (lon * deg2rad, lat * deg2rad));
}

const glm::vec2 GeometryProjected::xyz2conformal (const glm::vec3 & xyz) const
{
  return glm::vec2 (toConformal (proj->map (dxyz2lonlat (glm::dvec3 (xyz)))));
}

const glm::vec3 GeometryProjected::conformal2xyz (const glm::vec2 & c) const
{
  return glm::vec3 (lonlat2dxyz (proj->unmap (fromConformal (glm::dvec2 (c)))));
}

const glm::vec2 GeometryProjected::conformal2latlon (const glm::vec2 & c) const
{
  const glm::dvec2 p = proj->unmap (fromConformal (glm::dvec2 (c)));
  return glm::vec2 (degrees (p.x), degrees (p.y));
}

void GeometryProjected::fixPeriodicity (const glm::vec2 & M, glm::vec2 * P, int n) const
{
  if (! periodic)
    return;
  for (int k = 0; k < n; k++)
    P[k].x = M.x + std::remainder (P[k].x - M.x, static_cast<float> (Nx));
}

void GeometryProjected::getPointNeighbours (int jglo, std::vector<int> * neigh) const
{
  neigh->resize (0);

  if ((jglo < 0) || (grid.numberOfPoints <= jglo))
    return;

  const int i = jglo % Nx, j = jglo / Nx;

  const int iijj[16] = {-1, +1, +0, +1, +1, +1, +1, +0, 
                        +1, -1, +0, -1, -1, -1, -1, +0};

  for (int k = 0; k < 8; k++)
    {
      int i_ = i + iijj[2*k+0], j_ = j + iijj[2*k+1];
      if (periodic)
        i_ = (i_ + Nx) % Nx;
      if ((j_ < 0) || (j_ >= Ny) || (i_ < 0) || (i_ >= Nx))
        continue;
      neigh->push_back (j_ * Nx + i_);
    }
}

float GeometryProjected::getLocalMeshSize (int jglo) const
{
  const int i = jglo % Nx, j = jglo / Nx;
  return std::max (distance (gridXYZ (i - 0.5, j), gridXYZ (i + 0.5, j)), 
                   distance (gridXYZ (i, j), j > 0 ? gridXYZ (i, j - 1) : gridXYZ (i, j + 1)));
}

void GeometryProjected::getView (View * view) const
{
  if (periodic)
    return;

  OptionsView view_opts = view->getOptions ();

  const glm::dvec2 c = gridLonLat ((Nx - 1) / 2.0, (Ny - 1) / 2.0);
  view_opts.lon = degrees (c.x);
  view_opts.lat = degrees (c.y);

  double angle = 0.0;
  for (int k = 0; k < 4; k++)
    angle = std::max (angle, distance (lonlat2dxyz (c), gridXYZ (k % 2 ? Nx - 1 : 0, k / 2 ? Ny - 1 : 0)));

  view_opts.fov = degrees (std::min (2.0 * angle, PI)) / view_opts.distance;

  view->setOptions (view_opts);
}

LonLatBox GeometryProjected::computeLonLatBox () const
{
  if (periodic)
    return LonLatBox ();

  // The extreme latitudes and longitudes are on the boundary, but for the poles
  std::vector<float> lon, lat;
  auto add = [&] (int i, int j)
  {
    const glm::dvec2 p = gridLonLat (i, j);
    lon.push_back (degrees (p.x));
    lat.push_back (degrees (p.y));
  };

  for (int i = 0; i < Nx; i++)
    {
      add (i, 0);
      add (i, Ny - 1);
    }
  for (int j = 1; j < Ny - 1; j++)
    {
      add (0, j);
      add (Nx - 1, j);
    }

  return LonLatBox::fromPoints (lon, lat, latlon2index (90.0f, 0.0f) >= 0, latlon2index (-90.0f, 0.0f) >= 0);
}

}
