#include "glGrib/FieldVertical.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Palette.h"
#include "glGrib/GeometryGaussian.h"

#include "shaders/include/vertical.h"

#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <cctype>
#include <functional>
#include <limits>
#include <memory>
#include <unordered_set>
#include <string>

namespace glGrib
{

namespace
{

// Levels of the packing of values expected by enlightFragment (VERTICAL.vs packs the
// normalised values with the same number)
const int packLevels = 65535;

const float earthRadius = 6371000.0f; // m
const float gravity = 9.80665f;       // m/s2

// Geopotential height (m) of the pressure p (hPa) in the ICAO standard atmosphere
float standardAtmosphereHeight (const double p)
{
  const double R = 287.05287, g = gravity;
  // Layers : base height (m), lapse rate (K/m)
  const double H[] = {0.0, 11000.0, 20000.0, 32000.0}, L[] = {-0.0065, 0.0, 0.001, 0.0028};
  double Hb = 0.0, Tb = 288.15, pb = 1013.25;
  for (int i = 0; i < 4; i++)
    {
      const bool last = (i == 3);
      // Pressure at the top of the layer
      double pt = 0.0;
      if (! last)
        {
          const double dH = H[i+1] - H[i], Tt = Tb + L[i] * dH;
          pt = L[i] == 0.0 ? pb * std::exp (-g * dH / (R * Tb)) : pb * std::pow (Tt / Tb, -g / (L[i] * R));
        }
      if (last || (p >= pt))
        {
          if (L[i] == 0.0)
            return Hb + R * Tb / g * std::log (pb / p);
          return Hb + Tb / L[i] * (std::pow (p / pb, -L[i] * R / g) - 1.0);
        }
      Tb = Tb + L[i] * (H[i+1] - H[i]);
      Hb = H[i+1];
      pb = pt;
    }
  return Hb;
}

// Pressure (hPa) of the height z (m) in the ICAO standard atmosphere
double standardAtmospherePressure (const double z)
{
  double a = std::log (1.0e-3), b = std::log (2000.0); // Heights decrease from a to b
  for (int i = 0; i < 40; i++)
    {
      const double c = 0.5 * (a + b);
      if (standardAtmosphereHeight (std::exp (c)) > z)
        a = c;
      else
        b = c;
    }
  return std::exp (0.5 * (a + b));
}

// Level in the name of a FA field (P85000TEMPERATURE, H00020TEMPERATURE), or -1
double levelOfName (const FieldMetadata & meta, const char type)
{
  const std::string & n = meta.CLNOMA;
  if ((n.size () > 6) && (n[0] == type)
   && std::all_of (n.begin () + 1, n.begin () + 6, [] (char c) { return std::isdigit (c); }))
    return std::stod (n.substr (1, 5));
  return -1.0;
}

// Pressure (hPa) of an isobaric level, or -1. The name of a FA field comes first : the GRIB2 message
// of some files has 850 Pa for P85000. P00000 is 1000 hPa
double isobaricLevel (const FieldMetadata & meta)
{
  const double p = levelOfName (meta, 'P');
  if (p >= 0.0)
    return p == 0.0 ? 1000.0 : p / 100.0;
  if (meta.typeOfLevel == "isobaricInhPa")
    return meta.level;
  if (meta.typeOfLevel == "isobaricInPa")
    return meta.level / 100.0;
  return -1.0;
}

// Pressure (Pa) of hybrid level L (1 .. number of half levels - 1), for the surface pressure ps (Pa) :
// mean of the pressures of the half levels L - 1 and L, p = A + B ps
double hybridPressure (const FieldMetadata & meta, const double ps)
{
  const int nh = meta.pv.size () / 2; // Number of half levels
  const int L = static_cast<int> (meta.level);
  if ((nh < 2) || (L < 1) || (L >= nh))
    throw std::runtime_error ("vertical : no hybrid coefficients (pv) for level " + std::to_string (L) + 
                              " of " + meta.getName () + "; use vertical.height.path");
  const auto & A = meta.pv;
  const double * B = &meta.pv[nh];
  return 0.5 * (A[L-1] + B[L-1] * ps + A[L] + B[L] * ps);
}

// Height (m) of the level of a field, from its GRIB (or FA) metadata. ps : surface pressure (Pa);
// ground : height of the ground (m)
float levelHeight (const FieldMetadata & meta, const double ps = 101325.0, const double ground = 0.0)
{
  const std::string & t = meta.typeOfLevel;

  const double p = isobaricLevel (meta);
  if (p > 0.0)
    return standardAtmosphereHeight (p);
  if (t == "heightAboveGround")
    return ground + meta.level;
  if (t == "heightAboveSea")
    return meta.level;
  if ((t == "hybridPressure") || (t == "hybrid"))
    return standardAtmosphereHeight (hybridPressure (meta, ps) / 100.0);
  if (t == "surface")
    return ground;
  if (t == "meanSea")
    return 0.0f;

  // FA names : H00020TEMPERATURE (m)
  const double v = levelOfName (meta, 'H');
  if (v >= 0.0)
    return ground + v;

  throw std::runtime_error ("vertical.height.level.on : no height for level type '" + t + 
                            (meta.CLNOMA != "" ? "' (" + meta.CLNOMA + ")" : "'") + "; use vertical.height.path");
}

// Is the level given by a pressure ?
bool isPressureLevel (const FieldMetadata & meta)
{
  const std::string & t = meta.typeOfLevel;
  return (isobaricLevel (meta) > 0.0) || (t == "hybridPressure") || (t == "hybrid") || (t == "surface") || (t == "meanSea");
}

// Pressure (hPa) of the level of a field; ps and ground : as levelHeight
double levelPressure (const FieldMetadata & meta, const double ps, const double ground)
{
  const double p = isobaricLevel (meta);
  if (p > 0.0)
    return p;
  if ((meta.typeOfLevel == "hybridPressure") || (meta.typeOfLevel == "hybrid"))
    return hybridPressure (meta, ps) / 100.0;
  if (meta.typeOfLevel == "surface")
    return ps / 100.0;
  return standardAtmospherePressure (levelHeight (meta, ps, ground));
}

// Factor converting a height field to metres; fallback (if positive) for unknown units
float heightFactor (const FieldMetadata & meta, const float fallback = 0.0f)
{
  if (isGeopotential (meta))
    return 1.0f / gravity;
  if ((meta.units == "m") || (meta.units == "gpm"))
    return 1.0f;
  if (fallback > 0.0f)
    return fallback;
  throw std::runtime_error ("Height field in unknown units '" + meta.units + "'; use vertical.height.factor");
}

}

FieldVertical * FieldVertical::clone () const
{
  FieldVertical * fld = new FieldVertical (Field::Privatizer ());
  *fld = *this;
  return fld;
}

void FieldVertical::render (const View & view, const OptionsLight & light) const
{
  renderFrame (view);

  // Plane projections : the wall would collapse to a line
  if ((Nx < 0) || (Nz < 0) || view.isPlane ())
    return;

  const auto & palette = this->palette;

  Program * program = Program::load ("VERTICAL");
  program->use (); 

  view.setMVP (program);
  palette.set (program);
  program->set ("Nx", Nx);

  program->set ("valmin", meta[0].valmin);
  program->set ("valmax", meta[0].valmax);
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());

  program->set ("dz", dz);
  program->set ("luniformz", heightMode == HEIGHT_UNIFORM);
  program->set ("lconstantz", (heightMode == HEIGHT_CONSTANT) || (heightMode == HEIGHT_LEVEL));
  program->set ("scale0", opts.scale);
  program->set ("Nmax", static_cast<float> (packLevels));
  program->set (light);
    
  glDisable (GL_CULL_FACE);

  if (opts.vertical.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_LINE);

  d.VAID.bind ();

  d.elements.drawInstanced (GL_TRIANGLES, (Nz - 1) * (Nx - 1));

  d.VAID.unbind ();

  if (opts.vertical.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_FILL);

  glEnable (GL_CULL_FACE);

  view.delMVP (program);

}

void FieldVertical::vertical_vaid::setupVertexAttributes () const
{
  lonlatbuffer->bind (GL_SHADER_STORAGE_BUFFER, verticalLonLat_idx);
  valuesbuffer->bind (GL_SHADER_STORAGE_BUFFER, verticalValues_idx);
  if (heightbuffer->size () > 0)
    heightbuffer->bind (GL_SHADER_STORAGE_BUFFER, verticalHeight_idx);
  elements.bind ();
}

void FieldVertical::setup (const Field::Privatizer, Loader * ld, const OptionsField & o)
{

  // Helper class for contouring
  class vertical_coords
  {
  public:
    vertical_coords (int _jgloA, int _jgloB, int _jgloC, float _a, const glm::vec3 & _xyz) 
      : jgloA (_jgloA), jgloB (_jgloB), jgloC (_jgloC), a (_a), xyz (_xyz)
    {
    }
    vertical_coords () 
    {
    }
    bool isNull () const
    {
      return (jgloA < 0) && (jgloB < 0);
    }
    int jgloA = -1, jgloB = -1, jgloC = -1;
    float a;
    glm::vec3 xyz;
  };

  // Points of a section : walk from triangle to triangle along the arc from xyz1 to xyz2.
  // The arc is the set of points of the great circle of normal n, at angle t from xyz1, 0 <= t <= T.
  // A triangle crossed by the plane of the arc has two edges whose vertices lie on either side
  // of the plane : the arc enters by one and leaves by the other.
  class vertical_walk
  {
  public:
    // False for a degenerate section : end points identical or antipodal
    bool init (const glm::dvec3 & _xyz1, const glm::dvec3 & _xyz2, const OptionsVertical & _opts)
    {
      opts = &_opts;
      xyz1 = _xyz1;
      xyz2 = _xyz2;
      const glm::dvec3 nn = glm::cross (xyz1, xyz2);
      const double len = glm::length (nn);
      if (len < 1e-6) // About 6 m
        return false;
      n = nn / len;
      e1 = xyz1;
      e2 = glm::cross (n, e1);
      T = param (xyz2);
      return true;
    }

    // h : step of the search for a triangle on the arc, half a mesh; boundary : triangles with an edge
    // on the edge of the domain, where the arc enters the domain; bridge : the holes of the grid (polar
    // caps of Gaussian grids) are crossed by joining the points on either side, and an end point in a
    // hole takes its value from the nearest triangle. Holes smaller than a mesh are always bridged.
    void walk (const const_GeometryPtr & geometry, const double h, const std::vector<int> & boundary, 
               const bool bridge)
    {
      std::unordered_set<int> seen;
      const double eps = 1e-9;
      const int maxsteps = geometry->getNumberOfTriangles () + 1;
      double t0 = 0.0;

      // The arc enters the domain by its edge, unless xyz1 is inside the domain
      bool entry = ! inside (geometry, xyz1);
      bool first = true;

      // Last triangle of the previous piece (bridge)
      triangle last;
      bool haveLast = false, done = false;

      while (t0 <= T)
        {
          // 1. A triangle on the arc, after t0 : where the arc enters the domain, or near t0
          int it = -1;
          if (entry && (boundary.size () > 0))
            it = enter (geometry, boundary, seen, t0);
          else
            it = search (geometry, h, seen, t0);

          if (it < 0)
            break;

          // 2. Walk forward
          start ();

          triangle tri (geometry, it, *this);

          // Separate this piece from the previous one, unless the hole between them is bridged,
          // or is smaller than a mesh of the grid
          if ((! first) && (! bridge) && (coords.size () > 0) && (! coords.back ().isNull ())
           && (glm::distance (glm::dvec3 (coords.back ().xyz), tri.c[0].p) >= 2.0 * h))
            close ();

          if (first && ((! entry) || (tri.c[0].t <= eps)))
            {
              pushEnd (tri, xyz1, 1);
            }
          else
            {
              if (first && bridge)
                pushEnd (tri, xyz1, 1);
              pushEdge (tri, tri.c[0]);
            }

          first = false;

          for (int step = 0; step < maxsteps; step++)
            {
              seen.insert (it);

              // The arc goes forward : t of the exit is above t of the entry (modulo 2 pi)
              while (tri.c[1].t < tri.c[0].t - pi)
                tri.c[1].t += 2.0 * pi;
              if (tri.c[1].t < tri.c[0].t - 1e-6)
                {
                  t0 = tri.c[0].t + 1e-9;
                  entry = false;
                  break;
                }

              if (tri.c[1].t >= T)
                {
                  pushEnd (tri, xyz2, 2);
                  done = true;
                  break;
                }

              pushEdge (tri, tri.c[1]);

              const int prev = it;
              const double texit = tri.c[1].t;
              it = tri.itri[tri.c[1].k];
              if ((it < 0) || (seen.count (it) > 0))
                {
                  // Out of the domain : the next piece enters by its edge
                  entry = it < 0;
                  t0 = tri.c[1].t + 1e-9;
                  last = tri;
                  haveLast = true;
                  break;
                }

              tri = triangle (geometry, it, *this);

              // c[0] : the edge shared with the previous triangle, where t is known
              if (tri.itri[tri.c[0].k] != prev)
                std::swap (tri.c[0], tri.c[1]);
              tri.c[0].t = texit;
            }

          if (done)
            break;
        }

      // xyz2 in a hole of the grid : value of the last triangle
      if (bridge && haveLast && (! done) && (coords.size () > 0) && (! coords.back ().isNull ()))
        pushEnd (last, xyz2, 2);

      close ();
    }

    // Length of the arc (radians), and angle from its beginning to a point
    double getLength () const
    {
      return T;
    }
    double getAngle (const glm::vec3 & p) const
    {
      const glm::dvec3 q (p);
      return std::max (0.0, std::min (T, std::atan2 (glm::dot (q, e2), glm::dot (q, e1))));
    }
    const std::vector<vertical_coords> & getCoords () const
    {
      return coords;
    }

  private:

    // Crossing of the plane of the arc with edge k (k, k+1) of a triangle, at weight a of vertex k+1
    struct crossing
    {
      int k = -1;
      double t = 0.0, a = 0.0;
      glm::dvec3 p;
    };

    // A triangle, and the crossings of its edges with the plane of the arc, by increasing t
    struct triangle
    {
      triangle () {}
      triangle (const const_GeometryPtr & geometry, int it, const vertical_walk & w)
      {
        geometry->getTriangleNeighbours (it, jglo, itri, xyz);
        double s[3];
        for (int i = 0; i < 3; i++)
          s[i] = glm::dot (w.n, glm::dvec3 (xyz[i]));
        for (int k = 0; k < 3; k++)
          {
            const int kk = (k + 1) % 3;
            if ((s[k] >= 0.0) == (s[kk] >= 0.0))
              continue;
            if (nc < 2)
              {
                crossing & x = c[nc];
                x.k = k;
                x.a = s[k] / (s[k] - s[kk]);
                x.p = glm::normalize ((1.0 - x.a) * glm::dvec3 (xyz[k]) + x.a * glm::dvec3 (xyz[kk]));
                x.t = w.param (x.p);
              }
            nc++;
          }
        if ((nc == 2) && (c[1].t < c[0].t))
          std::swap (c[0], c[1]);
      }
      int jglo[3], itri[3];
      glm::vec3 xyz[3];
      crossing c[2];
      int nc = 0;
    };

    static bool inside (const const_GeometryPtr & geometry, const glm::dvec3 & p)
    {
      return geometry->getTriangle (std::atan2 (p.y, p.x) * rad2deg, 
                                    std::asin (std::max (-1.0, std::min (1.0, p.z))) * rad2deg) >= 0;
    }

    // Where the arc enters the domain, after t0 : the first crossing of the arc with an edge
    // of the domain, at the entry of a triangle of the boundary
    int enter (const const_GeometryPtr & geometry, const std::vector<int> & boundary, 
               const std::unordered_set<int> & seen, const double t0) const
    {
      int itmin = -1;
      double tmin = 0.0;
      for (const int ib : boundary)
        {
          if (seen.count (ib) > 0)
            continue;
          const triangle tri (geometry, ib, *this);
          if ((tri.nc != 2) || (tri.itri[tri.c[0].k] >= 0))
            continue;
          if ((tri.c[1].t <= tri.c[0].t) || (tri.c[1].t - tri.c[0].t >= pi))
            continue;
          if ((tri.c[0].t < t0 - 1e-9) || (tri.c[0].t > T))
            continue;
          if ((itmin < 0) || (tri.c[0].t < tmin))
            {
              itmin = ib;
              tmin = tri.c[0].t;
            }
        }
      return itmin;
    }

    // A triangle on the arc, near t0 : search along the arc, just after t0, then by steps of h,
    // then walk back to where the arc enters the domain, or to the triangle of t0.
    // Starting just after t0 sets the direction of the walk when the arc starts at a vertex of
    // the grid : all the triangles around that vertex have a crossing at t0.
    int search (const const_GeometryPtr & geometry, const double h, 
                const std::unordered_set<int> & seen, const double t0) const
    {
      const double eps = 1e-9;
      const int maxsteps = geometry->getNumberOfTriangles () + 1;
      int it = -1;
      for (double ts = t0 + std::min (0.1 * h, 0.5 * (T - t0)); ; ts += h)
        {
          ts = std::min (ts, T);
          const glm::dvec3 p = std::cos (ts) * e1 + std::sin (ts) * e2;
          const float lat = std::asin (std::max (-1.0, std::min (1.0, p.z))) * rad2deg;
          const float lon = std::atan2 (p.y, p.x) * rad2deg;
          it = locate (geometry, geometry->getTriangle (lon, lat), ts);
          if ((it >= 0) && (seen.count (it) == 0))
            break;
          it = -1;
          if (ts >= T)
            break;
        }

      if (it < 0)
        return -1;

      for (int step = 0; step < maxsteps; step++)
        {
          triangle tri (geometry, it, *this);
          if (tri.c[0].t <= t0 + eps)
            break;
          const int nb = tri.itri[tri.c[0].k];
          if ((nb < 0) || (seen.count (nb) > 0))
            break;
          it = nb;
        }

      return it;
    }

    // From triangle it (from Geometry::getTriangle), a triangle whose crossings with the plane are
    // on either side of t. Near a vertex or an edge of the grid, the point at t may be found in a
    // neighbour of the right triangle : search the neighbours, breadth first.
    int locate (const const_GeometryPtr & geometry, const int it, const double t) const
    {
      if (it < 0)
        return -1;
      std::vector<int> queue (1, it);
      std::unordered_set<int> visited (queue.begin (), queue.end ());
      for (size_t q = 0; (q < queue.size ()) && (q < 64); q++)
        {
          const triangle tri (geometry, queue[q], *this);
          if ((tri.nc == 2) && (tri.c[1].t - tri.c[0].t < pi) && (tri.c[0].t <= t) && (t <= tri.c[1].t)
           && (tri.c[1].t > tri.c[0].t))
            return queue[q];
          for (int k = 0; k < 3; k++)
            if ((tri.itri[k] >= 0) && (visited.count (tri.itri[k]) == 0))
              {
                visited.insert (tri.itri[k]);
                queue.push_back (tri.itri[k]);
              }
        }
      return -1;
    }

    double param (const glm::dvec3 & p) const
    {
      return std::atan2 (glm::dot (p, e2), glm::dot (p, e1));
    }

    void start ()
    {
      if (opts->debug.on) 
        printf (" first \n");
    }

    void close ()
    {
      if ((coords.size () > 0) && (! coords.back ().isNull ()))
        {
          coords.push_back (vertical_coords ());
          if (opts->debug.on) 
            printf (" separator \n");
        }
    }

    // End point of the arc, from triangle tri (inside, or nearest when bridging a hole)
    void pushEnd (const triangle & tri, const glm::dvec3 & p, int rank)
    {
      coords.push_back (vertical_coords (tri.jglo[0], tri.jglo[1], tri.jglo[2], -1.0f, glm::vec3 (p)));
      if (opts->debug.on) 
        printf ("  Found #%d !\n", rank);
    }

    // Point where the arc crosses an edge; points closer to the previous one than 1 % of the
    // length of the edge are dropped (the arc goes through a vertex)
    void pushEdge (const triangle & tri, const crossing & x)
    {
      int iA = x.k, iB = (x.k + 1) % 3, iC = (x.k + 2) % 3;
      float a = x.a;
      if (tri.jglo[iA] > tri.jglo[iB])
        {
          std::swap (iA, iB);
          a = 1.0f - a;
        }

      const glm::vec3 xyz = opts->rough.on ? (a > 0.5f ? tri.xyz[iB] : tri.xyz[iA]) : glm::vec3 (x.p);

      if (opts->debug.on)
        printf (" %5d | %5d %5d | %12.7f | (%12.9f,%12.9f,%12.9f) - (%12.9f,%12.9f,%12.9f) | t = %.9f / %.9f\n",
                static_cast<int>(coords.size ()), tri.jglo[iA], tri.jglo[iB], a, 
                tri.xyz[iA].x, tri.xyz[iA].y, tri.xyz[iA].z, tri.xyz[iB].x, tri.xyz[iB].y, tri.xyz[iB].z, x.t, T);

      if ((coords.size () > 0) && (! coords.back ().isNull ()))
        {
          const float dx = glm::distance (xyz, coords.back ().xyz);
          if (dx < 0.01f * glm::distance (tri.xyz[iA], tri.xyz[iB]))
            return;
        }

      coords.push_back (vertical_coords (tri.jglo[iA], tri.jglo[iB], tri.jglo[iC], a, xyz));
    }

    glm::dvec3 xyz1, xyz2, n, e1, e2;
    double T = 0.0;
    std::vector<vertical_coords> coords;
    const OptionsVertical * opts = nullptr;
  };

  // Start here
  opts = o;

  const float skip = 4 * 360.f;

  const int n = std::min (opts.vertical.lon.size (), opts.vertical.lat.size ());

  meta.resize (1);

  std::vector<float> lat1, lat2, lon1, lon2;
  std::vector<int> leg; // Rank of the first point of each leg, in the options

  lat1.reserve (n); lat2.reserve (n); lon1.reserve (n); lon2.reserve (n);

  for (int i = 0; i < n-1; i++)
    {
      const int i1 = i+0;
      const int i2 = i+1;
      const bool ok1 = opts.vertical.lat[i1] < skip;
      const bool ok2 = opts.vertical.lat[i2] < skip;
      if (ok1 && ok2)
        {
          lat1.push_back (opts.vertical.lat[i1] * deg2rad); lon1.push_back (opts.vertical.lon[i1] * deg2rad);
          lat2.push_back (opts.vertical.lat[i2] * deg2rad); lon2.push_back (opts.vertical.lon[i2] * deg2rad);
          leg.push_back (i);
	}
    }

  const int N = lat1.size ();

  if (N < 1)
    return;

  std::vector<vertical_walk> isoh (N);

  bool dbg = opts.vertical.debug.on;

  if (dbg)
  {
  printf (" N = %d\n", N);
  printf (" %5s | %5s %5s | %12s | (%12s,%12s,%12s) - (%12s,%12s,%12s)\n",
          "rank", "jgloA", "jgloB", "a", "xyzA.x", "xyzA.y", "xyzA.z", "xyzB.x", "xyzB.y", "xyzB.z");
  }

  const OptionsGeometry & opts_geom = opts.geometry;
  auto geometry = Geometry::load (ld, opts.path[0], opts_geom);
  setGeometry (geometry);

  // Step of the search for triangles along an arc : half the median edge length
  const double h = [&geometry] ()
  {
    const int nt = geometry->getNumberOfTriangles ();
    const int ns = std::min (nt, 1000);
    std::vector<double> len;
    len.reserve (3 * ns);
    for (int i = 0; i < ns; i++)
      {
        int jglo[3], itri[3];
        glm::vec3 xyz[3];
        geometry->getTriangleNeighbours (static_cast<int> ((static_cast<long> (i) * nt) / ns), jglo, itri, xyz);
        for (int k = 0; k < 3; k++)
          {
            const double l = glm::distance (glm::dvec3 (xyz[k]), glm::dvec3 (xyz[(k+1)%3]));
            if (l > 0.0)
              len.push_back (l);
          }
      }
    if (len.size () == 0)
      return 1e-3;
    std::nth_element (len.begin (), len.begin () + len.size () / 2, len.end ());
    return std::max (0.5 * len[len.size () / 2], 1e-6);
  }();

  // Triangles with an edge on the edge of the domain (limited-area grids; polar caps of Gaussian grids) :
  // a section enters the domain through one of them
  std::vector<int> boundary;
  {
    const int nt = geometry->getNumberOfTriangles ();
#pragma omp parallel
    {
      std::vector<int> b;
#pragma omp for schedule (static) nowait
      for (int it = 0; it < nt; it++)
        if (geometry->triangleIsEdge (it))
          {
            int jglo[3], itri[3];
            glm::vec3 xyz[3];
            geometry->getTriangleNeighbours (it, jglo, itri, xyz);
            if ((itri[0] < 0) || (itri[1] < 0) || (itri[2] < 0))
              b.push_back (it);
          }
#pragma omp critical
      boundary.insert (boundary.end (), b.begin (), b.end ());
    }
    std::sort (boundary.begin (), boundary.end ());
  }

  // Gaussian grids cover the globe, but for the polar caps : bridge them
  const bool bridge = dynamic_cast<const GeometryGaussian *> (geometry.get ()) != nullptr;

  if (dbg)
    printf (" boundary = %d triangles, bridge = %d\n", static_cast<int> (boundary.size ()), bridge);

  auto dxyz = [] (float lon, float lat)
  {
    return glm::dvec3 (std::cos (lon) * std::cos (lat), std::sin (lon) * std::cos (lat), std::sin (lat));
  };

  // Points of all sections
#pragma omp parallel for if (! dbg)
  for (int n = 0; n < N; n++)
    {
      if (dbg) printf (" n = %d\n", n);

      const glm::dvec3 xyz1 = dxyz (lon1[n], lat1[n]);
      const glm::dvec3 xyz2 = dxyz (lon2[n], lat2[n]);

      if (! isoh[n].init (xyz1, xyz2, opts.vertical))
        {
#pragma omp critical
          fprintf (stderr, "Warning: vertical section (%g, %g) - (%g, %g) ignored : %s end points\n",
                   lon1[n] * rad2deg, lat1[n] * rad2deg, lon2[n] * rad2deg, lat2[n] * rad2deg,
                   glm::dot (xyz1, xyz2) > 0.0 ? "identical" : "antipodal");
          continue;
        }

      isoh[n].walk (geometry, h, boundary, bridge);
    }

  int Nx_offset[N];
  Nx = 0;
  for (int n = 0; n < N; n++)
    {
      Nx_offset[n] = Nx;
      Nx += isoh[n].getCoords ().size ();
      if (dbg) printf (" Nx = %d\n", Nx);
    }

  if (Nx < 2)
    {
      Nx = -1;
      return;
    }

  d.lonlatbuffer = OpenGLBufferPtr<float> (2 * Nx);
  auto lonlat = d.lonlatbuffer->map ();

  if (dbg) printf (" (%12s,%12s)\n", "lon", "lat");

  // Setup coordinates
#pragma omp parallel for if (! dbg)
  for (int n = 0; n < N; n++)
    {
      const auto & coords = isoh[n].getCoords ();
      const int nx = coords.size ();
      for (int i = 0; i < nx; i++)
        {
          int j = 2*(Nx_offset[n]+i);

          // Discontinuity : skip point
          if (coords[i].isNull ())
            {
              lonlat[j+0] = 0.0f;
              lonlat[j+1] = 2.0f * pi;
            }
          else
            {
              float lon, lat;
              xyz2lonlat (coords[i].xyz, &lon, &lat);
              lonlat[j+0] = lon;
              lonlat[j+1] = lat;
              if (dbg) printf (" (%12.4f,%12.4f)\n", lon * rad2deg, lat * rad2deg);
            }    
        }
     }

  // A single file : a ribbon of two levels with the same values
  const int Nf = opts.path.size ();
  Nz = std::max (Nf, 2);

  const auto & hopts = opts.vertical.height;
  const auto & ropts = opts.geometry.height;

  // Relief under the wall : the bottom of the wall is drawn on the relief, as fields with geometry.height.on
  const bool relief = ropts.on;
  if (relief && (ropts.path == ""))
    throw std::runtime_error ("vertical : geometry.height.on needs geometry.height.path (the relief)");

  // Source of the heights : height fields, GRIB levels, list of heights, uniform step
  enum { SRC_UNIFORM, SRC_CONSTANT, SRC_LEVEL, SRC_FIELD } src = SRC_UNIFORM;
  if (Nf < 2)
    src = SRC_UNIFORM;
  else if (hopts.path.size () > 0)
    src = SRC_FIELD;
  else if (hopts.level.on)
    src = SRC_LEVEL;
  else if (hopts.constant.on)
    src = SRC_CONSTANT;

  // Heights in metres (SRC_FIELD, SRC_LEVEL) vary with the point when they come from height fields,
  // from the surface pressure or from the relief
  const bool lsurf = (src == SRC_LEVEL) && (hopts.surface.path != "");
  const bool metres = (src == SRC_FIELD) || (src == SRC_LEVEL);
  const bool perPoint = (src == SRC_FIELD) || (lsurf) || (relief && (src == SRC_LEVEL));

  if (relief || perPoint)
    heightMode = HEIGHT_FIELD;
  else if (src == SRC_LEVEL)
    heightMode = HEIGHT_LEVEL;
  else if (src == SRC_CONSTANT)
    heightMode = HEIGHT_CONSTANT;
  else
    heightMode = HEIGHT_UNIFORM;

  // Uniform step : given, or the top of the wall at height.top
  dz = hopts.uniform.dz > 0.0f ? hopts.uniform.dz : hopts.top / (Nz - 1);

  if ((src == SRC_FIELD) && (static_cast<int> (hopts.path.size ()) < Nf))
    throw std::runtime_error ("vertical.height.path : one height file per level is needed");

  d.valuesbuffer = OpenGLBufferPtr<float> (Nx * Nz);

  if (heightMode == HEIGHT_FIELD)
    d.heightbuffer = OpenGLBufferPtr<float> (Nx * Nz);
  else if ((heightMode == HEIGHT_CONSTANT) || (heightMode == HEIGHT_LEVEL))
    d.heightbuffer = OpenGLBufferPtr<float> (Nz);
  else
    d.heightbuffer = OpenGLBufferPtr<float> (0);

  auto values = d.valuesbuffer->map ();
  auto height = d.heightbuffer->map ();

  OptionsMissing opts_missing;
  opts_missing.on = true;
  opts_missing.value = +std::numeric_limits<float>::max ();
  const float valmis = opts_missing.value;
  const float nan = std::numeric_limits<float>::quiet_NaN ();

  auto jglo2xyz = [&geometry] (const int jglo)
  {
    float lat, lon;
    geometry->index2latlon (jglo, &lat, &lon);
    return lonlat2xyz (lon, lat);
  };

  // Value of a field at a point of a section; vmis if a vertex is missing
  auto interp = [&] (const BufferPtr<float> & data, const float vmis, const vertical_coords & c)
  {
    // End point (begin or end of arc) : barycentric weights in its triangle; outside the triangle
    // (a hole of the grid), the negative weights are set to zero
    if (c.a < 0.0f)
      {
        const auto B = glm::inverse (glm::mat3 (jglo2xyz (c.jgloA), jglo2xyz (c.jgloB), jglo2xyz (c.jgloC)));
        auto cABC = glm::max (B * c.xyz, glm::vec3 (0.0f));
        const float sum = cABC.x + cABC.y + cABC.z;
        cABC = sum > 0.0f ? cABC / sum : glm::vec3 (1.0f / 3.0f);
        if ((data[c.jgloA] == vmis) || (data[c.jgloB] == vmis) || (data[c.jgloC] == vmis))
          return valmis;
        return cABC.x * data[c.jgloA] + cABC.y * data[c.jgloB] + cABC.z * data[c.jgloC];
      }

    // Regular point, on edge AB
    float aA, aB;
    if (opts.vertical.rough.on)
      {
        aA = c.a > 0.5f ? 0.f : 1.f;
        aB = c.a > 0.5f ? 1.f : 0.f;
      }
    else
      {
        aA = 1.0f - c.a;
        aB = c.a;
      }
    if ((data[c.jgloA] == vmis) || (data[c.jgloB] == vmis))
      return valmis;
    return aA * data[c.jgloA] + aB * data[c.jgloB];
  };

  // Apply f (c, j) to every point c of every section; j is its rank in the array of points
  auto forEachPoint = [&] (const std::function<void (const vertical_coords &, int)> & f)
  {
#pragma omp parallel for if (! dbg)
    for (int n = 0; n < N; n++)
      {
        const auto & coords = isoh[n].getCoords ();
        const int nx = coords.size ();
        for (int i = 0; i < nx; i++)
          f (coords[i], Nx_offset[n] + i);
      }
  };

  // Load level k of a list of files, on the grid of the values
  auto loadLevel = [&] (const std::vector<OptionFieldRef> & path, int k, BufferPtr<float> * data, FieldMetadata * meta_k,
                        const OptionsUnits & units = OptionsUnits ())
  {
    ld->load (data, Loader::Request (path, k).setMissing (opts_missing).setUnits (units), opts_geom, meta_k);
    const auto geometry_k = Geometry::load (ld, path[k], opts_geom);
    if (! geometry->isEqual (*geometry_k))
      throw std::runtime_error (std::string ("Geometry mismatch : ") + path[k]);
  };

  // A field at every point of the sections; missing : valmis
  auto loadPoints = [&] (const OptionFieldRef & path, std::vector<float> * v, FieldMetadata * meta_p)
  {
    BufferPtr<float> data;
    loadLevel (std::vector<OptionFieldRef> {path}, 0, &data, meta_p);
    v->assign (Nx, valmis);
    forEachPoint ([&] (const vertical_coords & c, int j)
    {
      if (! c.isNull ())
        (*v)[j] = interp (data, meta_p->valmis, c);
    });
  };

  // Relief : height in metres at each point (as drawn by fields with geometry.height.on :
  // scale x h / a Earth radii, GP11)
  std::vector<float> ground;
  if (relief)
    {
      FieldMetadata rmeta;
      loadPoints (ropts.path, &ground, &rmeta);
      const float factor = heightFactor (rmeta, hopts.factor > 0.0f ? hopts.factor : 1.0f);
      for (auto & g : ground)
        g = g == valmis ? 0.0f : g * factor;
    }

  // Surface pressure (Pa) at each point; its logarithm is recognised by its values
  std::vector<float> ps;
  if (lsurf)
    {
      FieldMetadata smeta;
      loadPoints (hopts.surface.path, &ps, &smeta);
      const bool logp = smeta.valmax < 100.0f;
      for (auto & p : ps)
        if (p != valmis)
          p = logp ? std::exp (p) : p;
      // Without relief, the ground is where the surface pressure is, in the standard atmosphere
      if (! relief)
        {
          ground.assign (Nx, 0.0f);
          for (int j = 0; j < Nx; j++)
            ground[j] = ps[j] == valmis ? 0.0f : standardAtmosphereHeight (ps[j] / 100.0);
        }
    }

  // Heights in metres (SRC_FIELD, SRC_LEVEL) : per point, or per level
  std::vector<float> hm;
  if (metres)
    hm.resize (perPoint ? Nx * Nz : Nz, 0.0f);

  // Height of each level with the standard surface pressure : order of the levels (SRC_LEVEL)
  std::vector<float> href (Nz, 0.0f);

  // Values for the panel : those below the ground too, which is drawn over them
  auto sdata = std::make_shared<SectionData> ();
  sdata->Nx = Nx;
  sdata->Nz = Nf;
  sdata->values.resize (static_cast<size_t> (Nx) * Nf);
  std::vector<FieldMetadata> smeta (Nf);

  // Setup values & heights
  for (int k = 0; k < Nf; k++)
    {
      FieldMetadata meta_k;
      BufferPtr<float> data_k;
      loadLevel (opts.path, k, &data_k, &meta_k, opts.units);

      if (k == 0)
        {
          meta[0] = meta_k;
        }
      else
        {
          meta[0].valmin = std::min (meta_k.valmin, meta[0].valmin);
          meta[0].valmax = std::max (meta_k.valmax, meta[0].valmax);
        }

      forEachPoint ([&] (const vertical_coords & c, int j)
      {
        values[Nx*k+j] = c.isNull () ? valmis : interp (data_k, meta_k.valmis, c);
        sdata->values[static_cast<size_t> (Nx)*k+j] = values[Nx*k+j] == valmis ? nan : values[Nx*k+j];
      });
      smeta[k] = meta_k;

      if (src == SRC_LEVEL)
        {
          href[k] = levelHeight (meta_k);
          if (dbg)
            printf (" level %d : %s %s %g : %g m (standard surface pressure)\n", k, meta_k.getName ().c_str (), 
                    meta_k.typeOfLevel.c_str (), meta_k.level, href[k]);
          if (perPoint)
            {
              forEachPoint ([&] (const vertical_coords & c, int j)
              {
                if (c.isNull ())
                  return;
                if (lsurf && (ps[j] == valmis))
                  {
                    values[Nx*k+j] = valmis;
                    return;
                  }
                hm[Nx*k+j] = levelHeight (meta_k, lsurf ? ps[j] : 101325.0, relief || lsurf ? ground[j] : 0.0);
                // Below the ground (pressure above the surface pressure) : hidden
                if (hm[Nx*k+j] < ground[j] - 1.0f)
                  values[Nx*k+j] = valmis;
              });
            }
          else
            {
              hm[k] = href[k];
            }
        }
      else if (src == SRC_FIELD)
        {
          FieldMetadata hmeta_k;
          BufferPtr<float> hdata_k;
          loadLevel (hopts.path, k, &hdata_k, &hmeta_k);
          const float factor = hopts.factor > 0.0f ? hopts.factor : heightFactor (hmeta_k);
          forEachPoint ([&] (const vertical_coords & c, int j)
          {
            float h = c.isNull () ? 0.0f : interp (hdata_k, hmeta_k.valmis, c);
            if (h == valmis)
              {
                // Unknown height : hide the point
                values[Nx*k+j] = valmis;
                h = 0.0f;
              }
            hm[Nx*k+j] = h * factor;
          });
        }
    }

  // Panel : distances, and pressure and height of each point, when they are known
  {
    std::vector<int> part (N, 0);
    for (int n = 0; n < N; n++)
      {
        SectionData::leg_t l;
        l.lon1 = lon1[n]; l.lat1 = lat1[n]; l.lon2 = lon2[n]; l.lat2 = lat2[n];
        l.length = isoh[n].getLength () * earthRadius / 1000.0;
        const bool follows = (n > 0) && (leg[n] == leg[n-1] + 1);
        l.start = follows ? sdata->legs[n-1].start + sdata->legs[n-1].length : 0.0;
        l.part = n == 0 ? 0 : sdata->legs[n-1].part + (follows ? 0 : 1);
        sdata->legs.push_back (l);
      }

    sdata->leg.assign (Nx, -1);
    sdata->x.assign (Nx, nan);
    for (int n = 0; n < N; n++)
      {
        const auto & coords = isoh[n].getCoords ();
        for (size_t i = 0; i < coords.size (); i++)
          if (! coords[i].isNull ())
            {
              sdata->leg[Nx_offset[n]+i] = n;
              sdata->x[Nx_offset[n]+i] = sdata->legs[n].start + isoh[n].getAngle (coords[i].xyz) * earthRadius / 1000.0;
            }
      }

    // Ground : height (m) and surface pressure (Pa) at each point, when they are given
    std::vector<float> gz = ground, gp = ps;
    if ((hopts.surface.path != "") && gp.empty ())
      {
        FieldMetadata m;
        loadPoints (hopts.surface.path, &gp, &m);
        const bool logp = m.valmax < 100.0f;
        for (auto & p : gp)
          p = p == valmis ? valmis : logp ? std::exp (p) : p;
      }
    if (hopts.ground.path != "")
      {
        FieldMetadata m;
        loadPoints (hopts.ground.path, &gz, &m);
        const float factor = heightFactor (m, hopts.factor);
        for (auto & z : gz)
          z = z == valmis ? valmis : z * factor;
      }
    const bool haveZ = ! gz.empty (), haveP = ! gp.empty ();

    // Pressures and heights of the levels; a level whose type is not known has none
    std::vector<float> & P = sdata->pressure, & H = sdata->height;
    P.assign (static_cast<size_t> (Nx) * Nf, nan);
    H.assign (static_cast<size_t> (Nx) * Nf, nan);
    sdata->pressureLevels = true;
    for (int k = 0; k < Nf; k++)
      {
        sdata->pressureLevels = sdata->pressureLevels && isPressureLevel (smeta[k]);
        // The level is the same at all the points, unless it depends on the ground
        const bool varies = (haveZ || haveP) && (isobaricLevel (smeta[k]) < 0.0);
        float p0 = nan, h0 = nan;
        try
          {
            p0 = levelPressure (smeta[k], 101325.0, 0.0);
            h0 = levelHeight (smeta[k]);
          }
        catch (const std::runtime_error &)
          {
            if (src != SRC_FIELD)
              continue;
          }
#pragma omp parallel for
        for (int j = 0; j < Nx; j++)
          {
            const size_t i = static_cast<size_t> (Nx) * k + j;
            if (sdata->leg[j] < 0)
              continue;
            P[i] = p0;
            H[i] = h0 / 1000.0f;
            if (varies && std::isfinite (p0))
              {
                const bool z = haveZ && (gz[j] != valmis), p = haveP && (gp[j] != valmis);
                const double psj = p ? gp[j] : z ? 100.0 * standardAtmospherePressure (gz[j]) : 101325.0;
                const double zj = z ? gz[j] : p ? standardAtmosphereHeight (gp[j] / 100.0) : 0.0;
                P[i] = levelPressure (smeta[k], psj, zj);
                H[i] = levelHeight (smeta[k], psj, zj) / 1000.0f;
              }
            // Height fields : the height is exact, or unknown
            if (src == SRC_FIELD)
              H[i] = values[Nx*k+j] == valmis ? nan : hm[Nx*k+j] / 1000.0f;
          }
      }

    // Ground : its height gives its pressure, and the reverse, from the levels at the same point if
    // their heights are given, from the standard atmosphere otherwise
    if (haveZ || haveP)
      {
        sdata->gheight.assign (Nx, nan);
        sdata->gpressure.assign (Nx, nan);
#pragma omp parallel for
        for (int j = 0; j < Nx; j++)
          {
            if (sdata->leg[j] < 0)
              continue;
            const bool z = haveZ && (gz[j] != valmis), p = haveP && (gp[j] != valmis);

            std::vector<std::pair<double,double>> column; // Height (km), logarithm of the pressure (hPa)
            if (src == SRC_FIELD)
              for (int k = 0; k < Nf; k++)
                {
                  const size_t i = static_cast<size_t> (Nx) * k + j;
                  if (std::isfinite (H[i]) && (P[i] > 0.0f))
                    column.push_back (std::make_pair (H[i], std::log (P[i])));
                }
            std::sort (column.begin (), column.end ());
            const bool levels = (column.size () > 1) && (column.front ().first < column.back ().first)
                             && (column.front ().second > column.back ().second);

            if (z)
              sdata->gheight[j] = gz[j] / 1000.0f;
            else if (p && levels)
              {
                const double lp = std::log (gp[j] / 100.0);
                size_t i = 1;
                while ((i + 1 < column.size ()) && (column[i].second > lp))
                  i++;
                const auto & a = column[i-1], & b = column[i];
                if (a.second != b.second)
                  sdata->gheight[j] = a.first + (b.first - a.first) * (lp - a.second) / (b.second - a.second);
              }
            else if (p)
              sdata->gheight[j] = standardAtmosphereHeight (gp[j] / 100.0) / 1000.0f;

            if (p)
              sdata->gpressure[j] = gp[j] / 100.0f;
            else if (z && levels)
              {
                const double h = gz[j] / 1000.0;
                size_t i = 1;
                while ((i + 1 < column.size ()) && (column[i].first < h))
                  i++;
                const auto & a = column[i-1], & b = column[i];
                if (a.first != b.first)
                  sdata->gpressure[j] = std::exp (a.second + (b.second - a.second) * (h - a.first) / (b.first - a.first));
              }
            else if (z)
              sdata->gpressure[j] = standardAtmospherePressure (gz[j]);
          }
      }

    // Levels from the ground to the top, whatever the order of the files
    std::vector<int> rank (Nf);
    std::vector<double> mean (Nf, 0.0);
    for (int k = 0; k < Nf; k++)
      {
        long int count = 0;
        rank[k] = k;
        for (int j = 0; j < Nx; j++)
          {
            const float y = H[static_cast<size_t> (Nx)*k+j];
            if (std::isfinite (y))
              {
                mean[k] += y;
                count++;
              }
          }
        // Levels without a height keep their place at the end
        mean[k] = count > 0 ? mean[k] / count : std::numeric_limits<double>::max ();
      }
    std::stable_sort (rank.begin (), rank.end (), [&mean] (int a, int b) { return mean[a] < mean[b]; });
    for (auto v : {&sdata->values, &P, &H})
      {
        const std::vector<float> w = *v;
        for (int k = 0; k < Nf; k++)
          std::copy (w.begin () + static_cast<size_t> (Nx) * rank[k], w.begin () + static_cast<size_t> (Nx) * (rank[k] + 1), 
                     v->begin () + static_cast<size_t> (Nx) * k);
      }

    // Levels of several types may cross : 950 hPa is above or under the level at 20 m
#pragma omp parallel for
    for (int j = 0; j < Nx; j++)
      {
        auto at = [&] (int k) { return static_cast<size_t> (Nx) * k + j; };
        bool known = true, sorted = true;
        for (int k = 0; k < Nf; k++)
          {
            known = known && std::isfinite (H[at (k)]);
            sorted = sorted && ((k == 0) || (H[at (k)] >= H[at (k-1)]));
          }
        if ((! known) || sorted)
          continue;
        std::vector<int> order (Nf);
        for (int k = 0; k < Nf; k++)
          order[k] = k;
        std::stable_sort (order.begin (), order.end (), [&] (int a, int b) { return H[at (a)] < H[at (b)]; });
        for (auto v : {&sdata->values, &P, &H})
          {
            std::vector<float> w (Nf);
            for (int k = 0; k < Nf; k++)
              w[k] = (*v)[at (order[k])];
            for (int k = 0; k < Nf; k++)
              (*v)[at (k)] = w[k];
          }
      }

    // A single file : a ribbon
    if (Nf == 1)
      {
        for (auto v : {&sdata->values, &P, &H})
          {
            const std::vector<float> w = *v;
            v->insert (v->end (), w.begin (), w.end ());
          }
        sdata->Nz = 2;
      }

    section = sdata;
  }

  // A single file : the second level of the ribbon has the same values
  if (Nf < Nz)
    std::copy (&values[0], &values[0] + Nx, &values[0] + Nx);

  // Levels given in any order : sort them by height
  if (src == SRC_LEVEL)
    {
      std::vector<int> rank (Nz);
      for (int k = 0; k < Nz; k++)
        rank[k] = k;
      std::stable_sort (rank.begin (), rank.end (), [&href] (int a, int b) { return href[a] < href[b]; });
      const int Np = perPoint ? Nx : 1;
      std::vector<float> v (&values[0], &values[0] + Nx * Nz), hh = hm;
      for (int k = 0; k < Nz; k++)
        {
          std::copy (v.begin () + Nx * rank[k], v.begin () + Nx * (rank[k] + 1), &values[0] + Nx * k);
          std::copy (hh.begin () + Np * rank[k], hh.begin () + Np * (rank[k] + 1), hm.begin () + Np * k);
        }
    }

  if (metres)
    {
      // Points below the ground are hidden
      if (hopts.ground.path != "")
        {
          FieldMetadata gmeta;
          std::vector<float> g;
          loadPoints (hopts.ground.path, &g, &gmeta);
          const float factor = heightFactor (gmeta);
          for (int j = 0; j < Nx; j++)
            {
              if (g[j] == valmis)
                continue;
              for (int k = 0; k < Nz; k++)
                {
                  const float h = perPoint ? hm[Nx*k+j] : hm[k];
                  if (h < g[j] * factor)
                    values[Nx*k+j] = valmis;
                }
            }
        }

      // Metres to Earth radii : with relief, the scale of the relief (heights above its minimum);
      // otherwise, the exaggeration, or the top of the wall at height.top
      float exaggeration = hopts.exaggeration, hbase = 0.0f;
      if (relief)
        {
          exaggeration = ropts.scale;
        }
      else if (exaggeration <= 0.0f)
        {
          const float hmax = *std::max_element (hm.begin (), hm.end ());
          exaggeration = hmax > 0.0f ? hopts.top * earthRadius / hmax : 1.0f;
        }

      // Never below the surface of the globe
      for (size_t i = 0; i < hm.size (); i++)
        height[i] = std::max (0.0f, exaggeration * (hm[i] - hbase) / earthRadius);

      if (dbg)
        printf (" exaggeration = %f\n", exaggeration);
    }
  else
    {
      // Heights in Earth radii of the levels
      std::vector<float> hl (Nz);
      for (int k = 0; k < Nz; k++)
        {
          const int l = hopts.constant.levels.size ();
          if (src == SRC_UNIFORM)
            hl[k] = k * dz;
          else if (k < l)
            hl[k] = hopts.constant.levels[k];
          else if (l >= 2)
            hl[k] = 2 * hopts.constant.levels[l-1] - hopts.constant.levels[l-2];
          else
            hl[k] = k * 0.05f;
        }

      if (heightMode == HEIGHT_FIELD)
        {
          // On the relief
          for (int k = 0; k < Nz; k++)
            for (int j = 0; j < Nx; j++)
              height[Nx*k+j] = hl[k] + ropts.scale * ground[j] / earthRadius;
        }
      else if (heightMode == HEIGHT_CONSTANT)
        {
          for (int k = 0; k < Nz; k++)
            height[k] = hl[k];
        }
    }

  palette = Palette (opts.palette, meta[0].valmin, meta[0].valmax);

  // Values normalised to [0, 1] (interpolation may go slightly out of it); missing values : -1
  const float vmin = meta[0].valmin, vrange = meta[0].valmax - meta[0].valmin;
#pragma omp parallel for 
  for (int i = 0; i < Nx * Nz; i++)
    {
      if (values[i] == valmis)
        values[i] = -1.0f;
      else
        values[i] = vrange > 0.0f ? std::max (0.0f, std::min (1.0f, (values[i] - vmin) / vrange)) : 0.0f;
    }

  setReady ();
}

}
