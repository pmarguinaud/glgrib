#include "glGrib/FieldVertical.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Contour.h"
#include "glGrib/Palette.h"

#include "shaders/include/vertical.h"

#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <cctype>
#include <functional>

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

  class vertical_helper
  {
  public:
    vertical_helper () 
    {
    }
    void init (const glm::vec3 & _xyz1, const glm::vec3 & _xyz2, const OptionsVertical & _opts)
    {
      xyz1 = _xyz1;
      xyz2 = _xyz2;
      glm::vec3 normal = glm::cross (xyz1, xyz2);
      normal = glm::normalize (normal);
      A = glm::inverse (glm::mat3 (xyz1, xyz2, normal));
      opts = &_opts;
    }
    void start ()
    {
      first = true;
      lastDx = 0.0f;
      skip = 0;
    }
    void push (const glm::vec3 & xyzA, const glm::vec3 & xyzB, const glm::vec3 & xyzC, 
               const int jgloA, const int jgloB, const int jgloC, const float a)
    {
      // Insert discontinuity marker
      if (first && (coords.size () > 0) && (! coords.back ().isNull ()))
        {
          if (opts->debug.on) printf (" first \n");
          coords.push_back (vertical_coords ());
	}

      // Interpolate point; use a linear approximation (easier & cheaper than real calculation)
      glm::vec3 xyz;
     
      if (opts->rough.on)
        {
          xyz = a > 0.5f ? xyzB : xyzA;
	}
      else
        {
          xyz = (1.0f - a) * xyzA + a * xyzB;
          xyz = xyz / glm::length (xyz);
        }

      // check vector is between xyz1 & xyz2
      glm::vec3 c12n = A * xyz;

      if ((c12n.x >= 0) && (c12n.y >= 0))
        {
          // First point : see whether starting/ending point of arc belong to this triangle
          if (first)
            look4end (xyzA, xyzB, xyzC, jgloA, jgloB, jgloC);
          if (opts->debug.on)
          printf (" %5d | %5d %5d | %12.4f | (%12.4f,%12.4f,%12.4f) - (%12.4f,%12.4f,%12.4f)\n",
                  static_cast<int>(coords.size ()), jgloA, jgloB, a, xyzA.x, xyzA.y, xyzA.z, xyzB.x, xyzB.y, xyzB.z);

	  // Distance to previous point
	  const float dx = [this,&xyz] ()
	  {
            if (coords.size () > 0)
              {
                const auto & XYZ = this->coords.back ().xyz;
	        return glm::distance (xyz, XYZ);
	      }
	    return 0.0f;
	  }();

	  // Current space is enough OR we already have skipped too many points
	  if ((dx >= lastDx * opts->contour.fracdx) || (skip > opts->contour.skipmax))
            {
              coords.push_back (vertical_coords (jgloA, jgloB, jgloC, a, xyz));
              lastDx = dx;
	      skip = 0;
	    }
	  else
            {
              skip++;
	    }

          first = false;
	}
      else
        {
          // Close section, reset
          if (! first)
            look4end (xyzA, xyzB, xyzC, jgloA, jgloB, jgloC);
          start ();
	}

    }
    void close (bool)
    {
      size_t n = coords.size ();
      if ((n > 0) && (coords[n-1].jgloA < 0))
        return;
      coords.push_back (vertical_coords ());
      if (opts->debug.on) printf ("----------------------------------------------------------------------------------\n");

    }
    const std::vector<vertical_coords> & getCoords () const
    {
      return coords;
    }
    const glm::vec3 & getXYZ1 () const
    {
      return xyz1;
    }
    const glm::vec3 & getXYZ2 () const
    {
      return xyz2;
    }
  private:
    // See whether the points starting/closing the arc belongs to the triangle
    // if so, add them to the list of points
    void look4end (const glm::vec3 & xyzA, const glm::vec3 & xyzB, const glm::vec3 & xyzC, 
		   const int jgloA, const int jgloB, const int jgloC) 
    {
      const glm::mat3 B = glm::inverse (glm::mat3 (xyzA, xyzB, xyzC));
      const auto c1ABC = B * xyz1;
      const auto c2ABC = B * xyz2;
      if ((c1ABC.x >= 0.0f) && (c1ABC.y >= 0.0f) && (c1ABC.z > 0.0f))
        {
          coords.push_back (vertical_coords (jgloA, jgloB, jgloC, -1.0f, xyz1));
          if (opts->debug.on) printf ("  Found #1 !\n");
	}
      if ((c2ABC.x >= 0.0f) && (c2ABC.y >= 0.0f) && (c2ABC.z > 0.0f))
        {
          coords.push_back (vertical_coords (jgloA, jgloB, jgloC, -1.0f, xyz2));
          if (opts->debug.on) printf ("  Found #2 !\n");
	}
    }
    glm::mat3 A;
    glm::vec3 xyz1, xyz2;
    std::vector<vertical_coords> coords;
    bool first;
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

  std::vector<vertical_helper> isoh (N);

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
  
  // Contouring on all sections
#pragma omp parallel for if (! dbg)
  for (int n = 0; n < N; n++)
    {
      if (dbg) printf (" n = %d\n", n);

      glm::vec3 xyz1 = lonlat2xyz (lon1[n], lat1[n]);
      glm::vec3 xyz2 = lonlat2xyz (lon2[n], lat2[n]);
      glm::vec3 normal = glm::cross (xyz1, xyz2);

      float length = glm::length (normal);
      if (length < std::sin (deg2rad * 1.0f)) // 1 degree
        continue;

      normal = normal / length;
     
      isoh[n].init (xyz1, xyz2, opts.vertical);
      
      // Scalar product with normal vector : subdivide the sphere in two parts
      auto val = [&normal,&geometry,this] (int jglo)
      {
        float lon, lat;
        geometry->index2latlon (jglo, &lat, &lon);
        glm::vec3 xyz = lonlat2xyz (lon, lat);
        return glm::dot (normal, xyz);
      };

      Contour::processTriangles (geometry, 0.0f, &isoh[n], val);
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
