// gridcheck : compare the coordinates of the grid points computed by the C++
// code and by the shaders (formulas of src/glGrib/shaders/include/grids.h)
//
// For each GRIB file given, the geometry is loaded twice :
//  - with --geometry.gencoords.on false : the C++ code fills the vertex buffer;
//  - with --geometry.gencoords.on true  : the shader GRIDCHECK computes the
//    coordinates of every point (getVertexLonLat) and writes them to a buffer.
// The C++ coordinates are also compared with Geometry::index2latlon, a second
// C++ path. Gaps are given in metres on the Earth.
//
// For the position p of each point, the shader also computes the latitude with
// asin (p.z) (the former latOfPos) and with latOfPos (p) (atan); both are
// compared with the latitude of p computed in double. Last, the shader applies
// the Schmidt transform of the view (view.zoom, stretch 0.2 as in the test
// zoomschmidt1, pole at the North Pole) to p, with applySchmidt and with the
// former formula (asin); both are compared with the transform computed in double.
//
// Build and run with gridcheck.sh. Options :
//   --fit       : guess the row of a Gaussian grid point with the polynomial fit
//                 (--geometry.gaussian.fit.on)
//   --dump DIR  : write the coordinates (float, radians, lon/lat pairs) to
//                 DIR/<n>.cpu and DIR/<n>.gpu, n being the rank of the file

#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Batch.h"
#include "glGrib/Loader.h"
#include "glGrib/Geometry.h"
#include "glGrib/Program.h"
#include "glGrib/Trigonometry.h"

#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <cmath>
#include <stdexcept>
#include <limits>
#include <fstream>

namespace
{

const double radius = 6371229.0;
const int gridcheck_idx = 7; // As in GRIDCHECK.vs
const int gridcheck_lat_idx = 8;
const int gridcheck_schmidt_idx = 9;
const float zoom_stretch = 0.2f;

// Distance in metres between two points given in radians
double gap (double lon1, double lat1, double lon2, double lat2)
{
  double x1 = std::cos (lon1) * std::cos (lat1), y1 = std::sin (lon1) * std::cos (lat1), z1 = std::sin (lat1);
  double x2 = std::cos (lon2) * std::cos (lat2), y2 = std::sin (lon2) * std::cos (lat2), z2 = std::sin (lat2);
  return radius * std::sqrt ((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2) + (z1 - z2) * (z1 - z2));
}

class stats_t
{
public:
  void add (int jglo, double g)
  {
    if (std::isnan (g))
      {
        nan++;
        return;
      }
    sum += g;
    count++;
    if (g > max)
      {
        max = g;
        jmax = jglo;
      }
  }
  void print (const std::string & name, const std::vector<float> & ref) const
  {
    std::cout << "  " << std::left << std::setw (24) << name << std::right
              << " max " << std::setw (10) << std::setprecision (4) << max << " m"
              << "   mean " << std::setw (10) << std::setprecision (4) << (count > 0 ? sum / count : 0.0) << " m";
    if (jmax >= 0)
      std::cout << "   (point " << jmax << " : " << std::setprecision (6)
                << glGrib::rad2deg * ref[2*jmax+0] << ", " << glGrib::rad2deg * ref[2*jmax+1] << ")";
    if (nan > 0)
      std::cout << "   NaN : " << nan;
    std::cout << std::endl;
  }
private:
  double sum = 0.0, max = 0.0;
  int count = 0, jmax = -1, nan = 0;
};

std::vector<float> loadCPU (glGrib::Loader & ld, const std::string & file, glGrib::OptionsGeometry og,
                            glGrib::GeometryPtr & geom)
{
  og.gencoords.on = false;
  glGrib::Geometry::clearCache ();
  geom = glGrib::Geometry::load (&ld, file, og);

  int n = geom->getNumberOfPoints ();
  std::vector<float> lonlat (2 * n);
  auto buf = geom->getVertexBuffer ();
  auto map = buf->map ();
  for (int i = 0; i < 2 * n; i++)
    lonlat[i] = map[i];
  return lonlat;
}

std::vector<float> loadGPU (glGrib::Loader & ld, const std::string & file, glGrib::OptionsGeometry og,
                            std::vector<float> & lat, std::vector<float> & sch)
{
  og.gencoords.on = true;
  glGrib::Geometry::clearCache ();
  auto geom = glGrib::Geometry::load (&ld, file, og);

  int n = geom->getNumberOfPoints ();

  // NaN until written by the shader
  std::vector<float> nan (2 * n, std::numeric_limits<float>::quiet_NaN ());
  glGrib::OpenGLBufferPtr<float> out (2 * n, nan.data ());
  std::vector<float> nan5 (5 * n, std::numeric_limits<float>::quiet_NaN ());
  glGrib::OpenGLBufferPtr<float> outlat (5 * n, nan5.data ());
  std::vector<float> nan6 (6 * n, std::numeric_limits<float>::quiet_NaN ());
  glGrib::OpenGLBufferPtr<float> outsch (6 * n, nan6.data ());

  glGrib::Program * program = glGrib::Program::load ("GRIDCHECK");
  program->use ();
  geom->setProgramParameters (program);
  out->bind (GL_SHADER_STORAGE_BUFFER, gridcheck_idx);
  outlat->bind (GL_SHADER_STORAGE_BUFFER, gridcheck_lat_idx);
  outsch->bind (GL_SHADER_STORAGE_BUFFER, gridcheck_schmidt_idx);
  program->set ("schmidt_apply", true);
  program->set ("schmidt_rotd", glm::mat3 (1.0f));
  program->set ("schmidt_roti", glm::mat3 (1.0f));
  program->set ("schmidt_stretch", zoom_stretch);

  // The context has no surface : draw into a 1x1 framebuffer
  GLuint fbo, rbo, vao;
  glGenFramebuffers (1, &fbo);
  glBindFramebuffer (GL_FRAMEBUFFER, fbo);
  glGenRenderbuffers (1, &rbo);
  glBindRenderbuffer (GL_RENDERBUFFER, rbo);
  glRenderbufferStorage (GL_RENDERBUFFER, GL_RGBA8, 1, 1);
  glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbo);
  glGenVertexArrays (1, &vao);
  glBindVertexArray (vao);

  glEnable (GL_RASTERIZER_DISCARD);
  glDrawArrays (GL_POINTS, 0, n);
  glDisable (GL_RASTERIZER_DISCARD);
  glMemoryBarrier (GL_ALL_BARRIER_BITS);
  glFinish ();

  GLenum err = glGetError ();
  if (err != GL_NO_ERROR)
    throw std::runtime_error ("OpenGL error " + std::to_string (err));

  glBindVertexArray (0);
  glDeleteVertexArrays (1, &vao);
  glBindFramebuffer (GL_FRAMEBUFFER, 0);
  glDeleteRenderbuffers (1, &rbo);
  glDeleteFramebuffers (1, &fbo);

  sch.resize (6 * n);
  {
    auto map = outsch->map ();
    for (int i = 0; i < 6 * n; i++)
      sch[i] = map[i];
  }

  lat.resize (5 * n);
  {
    auto map = outlat->map ();
    for (int i = 0; i < 5 * n; i++)
      lat[i] = map[i];
  }

  std::vector<float> lonlat (2 * n);
  auto map = out->map ();
  for (int i = 0; i < 2 * n; i++)
    lonlat[i] = map[i];
  return lonlat;
}

}

int main (int argc, const char * argv[])
{
  glGrib::Options opts;
  glGrib::OptionsGeometry og;
  opts.render.width = 64;
  opts.render.height = 64;

  std::vector<std::string> files;
  std::string dump;
  for (int i = 1; i < argc; i++)
    {
      std::string arg = argv[i];
      if (arg == "--fit")
        og.gaussian.fit.on = true;
      else if ((arg == "--dump") && (i + 1 < argc))
        dump = argv[++i];
      else
        files.push_back (arg);
    }

  glGrib::glStart (opts.render);

  int status = 0;

  {
    glGrib::Batch batch (opts);
    auto cg = batch.getContext ();

    for (size_t rank = 0; rank < files.size (); rank++)
      {
        const auto & file = files[rank];
        glGrib::Loader ld;
        glGrib::GeometryPtr geom;

        std::vector<float> cpu = loadCPU (ld, file, og, geom);
        std::vector<float> lat5, sch6;
        std::vector<float> gpu = loadGPU (ld, file, og, lat5, sch6);

        int n = cpu.size () / 2;

        if (dump != "")
          {
            std::string base = dump + "/" + std::to_string (rank);
            std::ofstream (base + ".cpu", std::ios::binary).write ((const char *)cpu.data (), cpu.size () * sizeof (float));
            std::ofstream (base + ".gpu", std::ios::binary).write ((const char *)gpu.data (), gpu.size () * sizeof (float));
          }

        stats_t sgpu, sidx, sasin, satan, sschasin, sschatan;

        for (int jglo = 0; jglo < n; jglo++)
          {
            sgpu.add (jglo, gap (cpu[2*jglo+0], cpu[2*jglo+1], gpu[2*jglo+0], gpu[2*jglo+1]));
            float lat, lon;
            geom->index2latlon (jglo, &lat, &lon);
            sidx.add (jglo, gap (cpu[2*jglo+0], cpu[2*jglo+1], lon, lat));
            const float * q = &lat5[5*jglo];
            double ref = std::atan2 (double (q[2]), std::hypot (double (q[0]), double (q[1])));
            sasin.add (jglo, radius * std::abs (double (q[3]) - ref));
            satan.add (jglo, radius * std::abs (double (q[4]) - ref));
            // Schmidt transform of the view, in double
            double lonp = std::atan2 (double (q[1]), double (q[0]));
            double latp = M_PI / 2.0 - 2.0 * std::atan (std::tan (M_PI / 4.0 - ref / 2.0) / double (zoom_stretch));
            const float * s = &sch6[6*jglo];
            auto dist = [&] (const float * v)
            {
              double nv = std::sqrt (double (v[0]) * v[0] + double (v[1]) * v[1] + double (v[2]) * v[2]);
              double dx = v[0] / nv - std::cos (lonp) * std::cos (latp);
              double dy = v[1] / nv - std::sin (lonp) * std::cos (latp);
              double dz = v[2] / nv - std::sin (latp);
              return radius * std::sqrt (dx * dx + dy * dy + dz * dz);
            };
            sschasin.add (jglo, dist (&s[0]));
            sschatan.add (jglo, dist (&s[3]));
          }

        std::cout << file << " : " << n << " points" << std::endl;
        sgpu.print ("shader - C++", cpu);
        sidx.print ("index2latlon - C++", cpu);
        sasin.print ("GPU asin (z) - exact", gpu);
        satan.print ("GPU latOfPos - exact", gpu);
        sschasin.print ("GPU zoom, asin - exact", gpu);
        sschatan.print ("GPU zoom, atan - exact", gpu);
      }

    glGrib::Geometry::clearCache ();
    glGrib::Program::clearCache ();
  }

  glGrib::glStop ();

  return status;
}
