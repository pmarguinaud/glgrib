#include "glGrib/FieldVertical.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Palette.h"

#include "shaders/include/vertical.h"

#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <cctype>
#include <functional>
#include <unordered_set>

namespace glGrib
{

namespace
{

template <int N>
int intPow (int x)
{
  return x * intPow<N-1> (x);
}

template <>
int intPow<0> (int x)
{
  return 1;
}

const int bits = 16;
const int Nmax = intPow<bits> (2);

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

// Height (m) of the level of a field, from its GRIB (or FA) metadata
float levelHeight (const FieldMetadata & meta)
{
  const std::string & t = meta.typeOfLevel;
  const std::string & n = meta.CLNOMA;

  if ((t == "heightAboveGround") || (t == "heightAboveSea"))
    return meta.level;
  if (t == "isobaricInhPa")
    return standardAtmosphereHeight (meta.level);
  if (t == "isobaricInPa")
    return standardAtmosphereHeight (meta.level / 100.0);
  if ((t == "surface") || (t == "meanSea"))
    return 0.0f;

  // FA names : P00500TEMPERATURE (hPa), H00020TEMPERATURE (m)
  if ((n.size () > 6) && ((n[0] == 'P') || (n[0] == 'H'))
   && std::all_of (n.begin () + 1, n.begin () + 6, [] (char c) { return std::isdigit (c); }))
    {
      const double v = std::stod (n.substr (1, 5));
      return n[0] == 'P' ? standardAtmosphereHeight (v) : v;
    }

  throw std::runtime_error ("vertical.height.level.on : no height for level type '" + t + 
                            (n != "" ? "' (" + n + ")" : "'") + "; use vertical.height.path");
}

// Factor converting a height field to metres
float heightFactor (const FieldMetadata & meta)
{
  if ((meta.units == "m**2 s**-2") || (meta.CLNOMA.find ("GEOPOTENTIEL") != std::string::npos))
    return 1.0f / gravity;
  if ((meta.units == "m") || (meta.units == "gpm"))
    return 1.0f;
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
  if ((Nx < 0) || (Nz < 0))
    return;

  const auto & palette = this->palette;

  Program * program = Program::load ("VERTICAL");
  program->use (); 

  view.setMVP (program);
  palette.set (program);
  program->set ("Nx", Nx);
  program->set ("Nz", Nz);

  program->set ("valmin", meta[0].valmin);
  program->set ("valmax", meta[0].valmax);
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());

  program->set ("dz", dz);
  program->set ("luniformz", heightMode == HEIGHT_UNIFORM);
  program->set ("lconstantz", (heightMode == HEIGHT_CONSTANT) || (heightMode == HEIGHT_LEVEL));
  program->set ("scale0", opts.scale);
  program->set ("Nmax", Nmax-1);
    
  glDisable (GL_CULL_FACE);

  if (opts.vertical.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_LINE);

  unsigned int ind[6] = {0, 1, 2, 1, 2, 3};

  d.VAID.bind ();

  glDrawElementsInstanced (GL_TRIANGLES, 6, GL_UNSIGNED_INT, ind, (Nz - 1) * (Nx - 1));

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

    void walk (const const_GeometryPtr & geometry, const double h)
    {
      std::unordered_set<int> seen;
      const double eps = 1e-9;
      const int maxsteps = geometry->getNumberOfTriangles () + 1;
      double t0 = 0.0;

      // The first piece starts at xyz1 when xyz1 is inside the domain
      const glm::dvec3 & p1 = xyz1;
      const bool in1 = geometry->getTriangle (std::atan2 (p1.y, p1.x) * rad2deg, 
                                              std::asin (std::max (-1.0, std::min (1.0, p1.z))) * rad2deg) >= 0;

      while (t0 <= T)
        {
          // 1. Find a triangle on the arc, just after t0, then by steps of h. Starting just after t0
          //    sets the direction of the walk when the arc starts at a vertex of the grid : all the
          //    triangles around that vertex have a crossing at t0.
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
            break;

          // 2. Walk back to where the arc enters the domain, or to the triangle of xyz1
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

          // 3. Walk forward
          start ();

          triangle tri (geometry, it, *this);

          if ((t0 == 0.0) && (in1 || (tri.c[0].t <= eps)))
            pushEnd (tri, xyz1, 1);
          else
            pushEdge (tri, tri.c[0]);

          bool done = false;
          for (int step = 0; step < maxsteps; step++)
            {
              seen.insert (it);

              // The arc goes forward : t of the exit is above t of the entry (modulo 2 pi)
              while (tri.c[1].t < tri.c[0].t - pi)
                tri.c[1].t += 2.0 * pi;
              if (tri.c[1].t < tri.c[0].t - 1e-6)
                {
                  t0 = tri.c[0].t + 1e-9;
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
                  t0 = tri.c[1].t + 1e-9;
                  break;
                }

              tri = triangle (geometry, it, *this);

              // c[0] : the edge shared with the previous triangle, where t is known
              if (tri.itri[tri.c[0].k] != prev)
                std::swap (tri.c[0], tri.c[1]);
              tri.c[0].t = texit;
            }

          close ();

          if (done)
            break;
        }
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
      lastDx = 0.0f;
      skip = 0;
      if (opts->debug.on) 
        printf (" first \n");
    }

    void close ()
    {
      if ((coords.size () > 0) && (! coords.back ().isNull ()))
        coords.push_back (vertical_coords ());
    }

    // End point of the arc, inside triangle tri
    void pushEnd (const triangle & tri, const glm::dvec3 & p, int rank)
    {
      coords.push_back (vertical_coords (tri.jglo[0], tri.jglo[1], tri.jglo[2], -1.0f, glm::vec3 (p)));
      if (opts->debug.on) 
        printf ("  Found #%d !\n", rank);
    }

    // Point where the arc crosses an edge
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

      // Distance to previous point
      const float dx = ((coords.size () > 0) && (! coords.back ().isNull ())) 
                     ? glm::distance (xyz, coords.back ().xyz) : 0.0f;

      // Current space is enough OR we already have skipped too many points
      if ((dx >= lastDx * opts->contour.fracdx) || (skip > opts->contour.skipmax))
        {
          coords.push_back (vertical_coords (tri.jglo[iA], tri.jglo[iB], tri.jglo[iC], a, xyz));
          lastDx = dx;
          skip = 0;
        }
      else
        {
          skip++;
        }
    }

    glm::dvec3 xyz1, xyz2, n, e1, e2;
    double T = 0.0;
    std::vector<vertical_coords> coords;
    float lastDx = 0.0f;
    int skip = 0;
    const OptionsVertical * opts = nullptr;
  };

  // Start here
  opts = o;

  const float skip = 4 * 360.f;

  const int n = std::min (opts.vertical.lon.size (), opts.vertical.lat.size ());

  meta.resize (1);

  std::vector<float> lat1, lat2, lon1, lon2;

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

  const OptionsGeometry opts_geom;
  auto geometry = Geometry::load (ld, opts.path[0], opts_geom);
  setGeometry (geometry);

  // Step of the search for triangles along an arc (entering the domain) : half the median edge length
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

      isoh[n].walk (geometry, h);
    }

  int Nx_offset[N];
  Nx = 0;
  for (int n = 0; n < N; n++)
    {
      Nx_offset[n] = Nx;
      Nx += isoh[n].getCoords ().size ();
      if (dbg) printf (" Nx = %d\n", Nx);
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

  Nz = opts.path.size ();

  const auto & hopts = opts.vertical.height;

  // Source of the heights : height fields, GRIB levels, list of heights, uniform step
  if (hopts.path.size () > 0)
    heightMode = HEIGHT_FIELD;
  else if (hopts.level.on)
    heightMode = HEIGHT_LEVEL;
  else if (hopts.constant.on)
    heightMode = HEIGHT_CONSTANT;
  else
    heightMode = HEIGHT_UNIFORM;

  // Uniform step : given, or the top of the wall at height.top
  dz = hopts.uniform.dz > 0.0f ? hopts.uniform.dz : hopts.top / std::max (Nz - 1, 1);

  if ((heightMode == HEIGHT_FIELD) && (static_cast<int> (hopts.path.size ()) < Nz))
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

  auto jglo2xyz = [&geometry] (const int jglo)
  {
    float lat, lon;
    geometry->index2latlon (jglo, &lat, &lon);
    return lonlat2xyz (lon, lat);
  };

  // Value of a field at a point of a section; vmis if a vertex is missing
  auto interp = [&] (const BufferPtr<float> & data, const float vmis, const vertical_coords & c)
  {
    // End point (begin or end of arc) : barycentric weights in its triangle
    if (c.a < 0.0f)
      {
        const auto B = glm::inverse (glm::mat3 (jglo2xyz (c.jgloA), jglo2xyz (c.jgloB), jglo2xyz (c.jgloC)));
        auto cABC = B * c.xyz;
        cABC = cABC / (cABC.x + cABC.y + cABC.z);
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

  // Apply f (n, i, j) to every point i of every section n; j is its rank in the array of points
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
  auto loadLevel = [&] (const std::vector<OptionFieldRef> & path, int k, BufferPtr<float> * data, FieldMetadata * meta_k)
  {
    ld->load (data, path, opts_geom, k, meta_k, 1, 0, false, opts_missing);
    const auto geometry_k = Geometry::load (ld, path[k], opts_geom);
    if (! geometry->isEqual (*geometry_k))
      throw std::runtime_error (std::string ("Geometry mismatch : ") + path[k]);
  };

  // Heights in metres (HEIGHT_FIELD : per point; HEIGHT_LEVEL : per level)
  std::vector<float> hm;
  if (heightMode == HEIGHT_FIELD)
    hm.resize (Nx * Nz, 0.0f);
  else if (heightMode == HEIGHT_LEVEL)
    hm.resize (Nz, 0.0f);

  // Setup values & heights
  for (int k = 0; k < Nz; k++)
    {
      FieldMetadata meta_k;
      BufferPtr<float> data_k;
      loadLevel (opts.path, k, &data_k, &meta_k);

      if (k == 0)
        {
          meta[0] = meta_k;
        }
      else
        {
          meta[0].valmin = std::min (meta_k.valmin, meta[0].valmin);
          meta[0].valmax = std::max (meta_k.valmax, meta[0].valmax);
        }

      if (heightMode == HEIGHT_CONSTANT)
        {
          const int l = hopts.constant.levels.size ();
          if (k < l)
            height[k] = hopts.constant.levels[k];
          else if (l >= 2)
            height[k] = 2 * hopts.constant.levels[l-1] - hopts.constant.levels[l-2];
          else
            height[k] = k * 0.05f;
        }
      else if (heightMode == HEIGHT_LEVEL)
        {
          hm[k] = levelHeight (meta_k);
        }

      forEachPoint ([&] (const vertical_coords & c, int j)
      {
        values[Nx*k+j] = c.isNull () ? 0.0f : interp (data_k, meta_k.valmis, c);
      });

      if (heightMode == HEIGHT_FIELD)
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

  if ((heightMode == HEIGHT_FIELD) || (heightMode == HEIGHT_LEVEL))
    {
      // Levels given in any order : sort them by height
      if (heightMode == HEIGHT_LEVEL)
        {
          std::vector<int> rank (Nz);
          for (int k = 0; k < Nz; k++)
            rank[k] = k;
          std::stable_sort (rank.begin (), rank.end (), [&hm] (int a, int b) { return hm[a] < hm[b]; });
          std::vector<float> v (&values[0], &values[0] + Nx * Nz), h = hm;
          for (int k = 0; k < Nz; k++)
            {
              hm[k] = h[rank[k]];
              std::copy (v.begin () + Nx * rank[k], v.begin () + Nx * (rank[k] + 1), &values[0] + Nx * k);
            }
        }

      // Points below the ground are hidden
      if (hopts.ground.path != "")
        {
          FieldMetadata gmeta;
          BufferPtr<float> gdata;
          loadLevel (std::vector<OptionFieldRef> {hopts.ground.path}, 0, &gdata, &gmeta);
          const float factor = heightFactor (gmeta);
          forEachPoint ([&] (const vertical_coords & c, int j)
          {
            if (c.isNull ())
              return;
            const float g = interp (gdata, gmeta.valmis, c);
            if (g == valmis)
              return;
            for (int k = 0; k < Nz; k++)
              {
                const float h = heightMode == HEIGHT_FIELD ? hm[Nx*k+j] : hm[k];
                if (h < g * factor)
                  values[Nx*k+j] = valmis;
              }
          });
        }

      // Never below the surface of the globe
      for (auto & h : hm)
        h = std::max (h, 0.0f);

      // Metres to Earth radii
      float exaggeration = hopts.exaggeration;
      if (exaggeration <= 0.0f)
        {
          const float hmax = *std::max_element (hm.begin (), hm.end ());
          exaggeration = hmax > 0.0f ? hopts.top * earthRadius / hmax : 1.0f;
        }

      for (size_t i = 0; i < hm.size (); i++)
        height[i] = exaggeration * hm[i] / earthRadius;

      if (dbg)
        printf (" exaggeration = %f\n", exaggeration);
    }

  palette = Palette (opts.palette, meta[0].valmin, meta[0].valmax);

#pragma omp parallel for 
  for (int i = 0; i < Nx * Nz; i++)
    {
      if (values[i] == meta[0].valmis)
        {
          values[i] = 0.0f;
	}
      else
        {
          float val = (values[i] - meta[0].valmin) / (meta[0].valmax - meta[0].valmin);
          values[i] = (1.0f + val * static_cast<float>(Nmax - 1)) / static_cast<float> (Nmax);
	}
    }


  setReady ();
}

}
