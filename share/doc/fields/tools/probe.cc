// Probe of the code shared by all field types (Field, FieldPacked, Loader).
// Usage : probe CASE ARGS... ; see tools/run.sh
//
//   pack    BITS FILE            : packing error of a SCALAR field
//   load    SLOT DIFF FILE...    : Loader::load with a slot (interpolation) or diff
//   missing VALUE EPS FILE       : Loader::load with --missing
//   hilo    RADIUS FILE [OPT...] : number of H and L labels, time of setupHilo
//   normed  TYPE FILE...         : palette range at setup and after setPaletteOptions
//   height  TYPE BITS FILE...    : packing of the height buffer
//   value   TYPE FILE...         : getValue at the point of the minimum and at a missing point
//   scale   S OPT...             : getScale and scale of the contour labels after setScale (S)
//   pref    OPT...               : type and palette of the field created (preferences of glGrib.db)
//   save    OPT...               : Field::saveOptions, as Ctrl-S (Window::saveCurrentPalette) does
//   vdiff   TYPE U1 V1 U2 V2     : norm and direction of a vector field with diff.on, against
//                                  the difference computed here at a few points

#include <iostream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <set>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <list>
#include <memory>
#include <functional>
#include <limits>
#include <stdexcept>
#include <thread>
#include <mutex>
#include <atomic>
#include <type_traits>
#include <unordered_map>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define private public
#define protected public
#include "glGrib/Field.h"
#include "glGrib/FieldScalar.h"
#include "glGrib/FieldVector.h"
#include "glGrib/FieldStream.h"
#include "glGrib/FieldParticle.h"
#include "glGrib/FieldContour.h"
#include "glGrib/Batch.h"
#undef protected
#undef private
#include "glGrib/Backend.h"

namespace
{

glGrib::OptionsField parse (std::vector<std::string> args)
{
  glGrib::OptionsField opts;
  std::vector<const char *> argv {"probe"};
  for (const auto & a : args)
    argv.push_back (a.c_str ());
  glGrib::OptionsParser p;
  opts.traverse ("", &p);
  if (! p.parse (argv.size (), argv.data ()))
    throw std::runtime_error ("bad options");
  // Options given, as Options::parse records them : they win over the preferences
  opts.seen = p.getSeenOptions ();
  return opts;
}

std::vector<std::string> pathArgs (int argc, const char * argv[], int i0)
{
  std::vector<std::string> a {"--path"};
  for (int i = i0; i < argc; i++)
    a.push_back (argv[i]);
  return a;
}

template <int N>
void packError (glGrib::Loader * ld, const std::string & file)
{
  auto opts = parse ({"--path", file, "--user_pref.off", "--scalar.pack.bits", std::to_string (N)});
  auto * f = dynamic_cast<glGrib::FieldScalar<N> *> (glGrib::Field::create (opts, ld));
  const auto & meta = f->meta[0];
  const int n = f->getGeometry ()->getNumberOfPoints ();
  glGrib::BufferPtr<float> u (n);
  f->unpack (u, n, meta.valmin, meta.valmax, meta.valmis, f->colorbuffer);
  const auto & v = f->values[0];
  double emax = 0;
  std::set<float> levels;
  int nmis = 0;
  for (int i = 0; i < n; i++)
    {
      if (v[i] == meta.valmis)
        {
          nmis++;
          continue;
        }
      emax = std::max (emax, std::abs (double (u[i]) - double (v[i])));
      levels.insert (u[i]);
    }
  std::cout << std::setprecision (6)
            << "  bits=" << N << " points=" << n << " missing=" << nmis
            << " min=" << meta.valmin << " max=" << meta.valmax
            << " levels=" << levels.size ()
            << " max error=" << emax << " (" << 100.0 * emax / (meta.valmax - meta.valmin)
            << " % of the range)" << std::endl;
  delete f;
}

void load (glGrib::Loader * ld, float slot, bool diff, const std::vector<std::string> & files)
{
  std::vector<glGrib::OptionFieldRef> path (files.begin (), files.end ());
  glGrib::OptionsGeometry og;
  glGrib::FieldMetadata meta;
  glGrib::BufferPtr<float> data;
  ld->load (&data, glGrib::Loader::Request (path, slot).setDiff (diff), og, &meta);
  const int n = data->size ();
  int nmis = 0, nzero = 0;
  for (int i = 0; i < n; i++)
    {
      if (data[i] == meta.valmis)
        nmis++;
      if (data[i] == 0.0f)
        nzero++;
    }
  std::cout << "  slot=" << slot << " diff=" << diff << " points=" << n
            << " min=" << meta.valmin << " max=" << meta.valmax << " valmis=" << meta.valmis
            << " points equal to valmis=" << nmis << " points equal to 0=" << nzero << std::endl;
}

void missing (glGrib::Loader * ld, float value, float eps, const std::string & file)
{
  glGrib::OptionsMissing om;
  om.on = true;
  om.value = value;
  om.epsilon = eps;
  glGrib::OptionsGeometry og;
  glGrib::FieldMetadata meta, meta0;
  glGrib::BufferPtr<float> data;
  ld->load (&data, glGrib::OptionFieldRef (file), og, &meta, om);
  ld->load (nullptr, glGrib::OptionFieldRef (file), og, &meta0, om);
  int nmis = 0;
  for (size_t i = 0; i < data->size (); i++)
    if (data[i] == meta.valmis)
      nmis++;
  std::cout << "  missing.value=" << value << " epsilon=" << eps
            << " -> min=" << meta.valmin << " max=" << meta.valmax << " valmis=" << meta.valmis
            << " missing points=" << nmis << "/" << data->size ()
            << "; metadata only (no values): min=" << meta0.valmin << " max=" << meta0.valmax << std::endl;
}

void hilo (glGrib::Loader * ld, float radius, const std::string & file, std::vector<std::string> extra)
{
  std::vector<std::string> a {"--path", file, "--user_pref.off", "--hilo.on", "--hilo.radius", std::to_string (radius)};
  a.insert (a.end (), extra.begin (), extra.end ());
  auto opts = parse (a);
  auto t0 = std::chrono::steady_clock::now ();
  auto * f = glGrib::Field::create (opts, ld);
  auto t1 = std::chrono::steady_clock::now ();
  int nh = 0, nl = 0;
  for (const auto & s : f->hilo.str.d.data)
    {
      if (s == "H") nh++;
      if (s == "L") nl++;
    }
  // Labels at a missing point, or at a point whose value is the minimum or the maximum
  const auto & m = f->meta[0];
  int nmis = 0;
  for (size_t i = 0; i < f->hilo.collision.X.size (); i++)
    {
      float lat = std::asin (f->hilo.collision.Z[i]);
      float lon = std::atan2 (f->hilo.collision.Y[i], f->hilo.collision.X[i]);
      int j = f->getGeometry ()->latlon2index (lat * 180.0f / M_PI, lon * 180.0f / M_PI);
      if ((j >= 0) && (f->values[0][j] == m.valmis))
        nmis++;
    }
  std::cout << "  radius=" << radius << " points=" << f->getGeometry ()->getNumberOfPoints ()
            << " H=" << nh << " L=" << nl << " labels on missing points=" << nmis
            << " setup " << std::chrono::duration<double> (t1 - t0).count () << " s" << std::endl;
  delete f;
}

void normed (glGrib::Loader * ld, const std::string & type, const std::vector<std::string> & files)
{
  std::vector<std::string> a {"--user_pref.off", "--type", type, "--path"};
  a.insert (a.end (), files.begin (), files.end ());
  auto opts = parse (a);
  auto * f = glGrib::Field::create (opts, ld);
  std::cout << "  " << type << " setup: palette " << f->getPalette ().getMin () << " .. " << f->getPalette ().getMax ();
  f->setPaletteOptions (opts.palette);
  std::cout << "; after setPaletteOptions (same options): " << f->getPalette ().getMin () << " .. "
            << f->getPalette ().getMax () << std::endl;
  delete f;
}

void value (glGrib::Loader * ld, const std::string & type, const std::vector<std::string> & files)
{
  std::vector<std::string> a {"--user_pref.off", "--type", type, "--path"};
  a.insert (a.end (), files.begin (), files.end ());
  auto * f = glGrib::Field::create (parse (a), ld);
  const auto & v = f->values[0];
  int jmis = -1, jmax = 0;
  for (size_t i = 0; i < v->size (); i++)
    {
      if ((jmis < 0) && (v[i] == f->meta[0].valmis))
        jmis = i;
      if (v[i] > v[jmax])
        jmax = i;
    }
  std::cout << "  " << type << " valmis=" << f->meta[0].valmis << " max=" << f->meta[0].valmax;
  if (jmis >= 0)
    {
      std::cout << "; getValue (missing point " << jmis << ") =";
      for (auto x : f->getValue (jmis))
        std::cout << " " << x;
    }
  std::cout << "; point of the largest value (as 'goto max' does): " << jmax << " value " << v[jmax]
            << (v[jmax] == f->meta[0].valmis ? " = valmis" : "") << std::endl;
  delete f;
}

}

void scale (glGrib::Loader * ld, float sc, const std::vector<std::string> & a)
{
  auto opts = parse (a);
  auto * f = glGrib::Field::create (opts, ld);
  std::cout << "  " << opts.type << " getScale " << f->getScale ();
  f->setScale (sc);
  std::cout << "; after setScale (" << sc << "): getScale " << f->getScale ();
  if (auto * c = dynamic_cast<glGrib::FieldContour *> (f))
    {
      float lmin = 1e9, lmax = -1e9;
      for (const auto & is : c->iso)
        {
          lmin = std::min (lmin, is.d.labels.getScale ());
          lmax = std::max (lmax, is.d.labels.getScale ());
        }
      std::cout << ", labels " << lmin << " .. " << lmax;
    }
  std::cout << std::endl;
  delete f;
}

void pref (glGrib::Loader * ld, const std::vector<std::string> & a)
{
  auto * f = glGrib::Field::create (parse (a), ld);
  const auto & p = f->opts.palette;
  std::cout << "type=" << f->opts.type << " palette=" << p.name << " min=" << p.min << " max=" << p.max
            << " colors=" << p.colors.size () << " triangle_strip=" << f->opts.geometry.triangle_strip.on
            << " arrow=" << f->opts.vector.arrow.color.asString () << std::endl;
  delete f;
}

void save (glGrib::Loader * ld, const std::vector<std::string> & a)
{
  auto * f = glGrib::Field::create (parse (a), ld);
  f->saveOptions ();
  delete f;
}

void vdiff (glGrib::Loader * ld, const std::string & type, const std::vector<std::string> & files)
{
  auto * f = glGrib::Field::create (parse ({"--type", type, "--user_pref.off", "--diff.on",
                                            "--path", files[0], files[1], files[2], files[3]}), ld);
  glGrib::OptionsGeometry og;
  std::vector<glGrib::BufferPtr<float>> w (4);
  std::vector<glGrib::FieldMetadata> m (4);
  for (int k = 0; k < 4; k++)
    ld->load (&w[k], glGrib::OptionFieldRef (files[k]), og, &m[k]);
  const int n = f->getGeometry ()->getNumberOfPoints ();
  double enorm = 0, edir = 0, nmax = 0;
  int np = 0;
  for (int k = 1; k <= 7; k++)
    {
      int i = static_cast<int> ((static_cast<long> (n) * k) / 8);
      double du = double (w[0][i]) - double (w[2][i]), dv = double (w[1][i]) - double (w[3][i]);
      double N = std::sqrt (du * du + dv * dv);
      double D = 180.0 / M_PI * std::atan2 (dv, du);
      double gN = f->values[0][i], gD = f->values[1][i];
      double dd = std::abs (std::remainder (gD - D, 360.0));
      std::cout << "  point " << i << " : expected norm " << N << " direction " << D
                << ", field " << gN << " " << gD << std::endl;
      enorm = std::max (enorm, std::abs (gN - N));
      edir = std::max (edir, N > 0.1 ? dd : 0.0);
      nmax = std::max (nmax, N);
      np++;
    }
  std::cout << type << " points=" << np << " max norm error=" << (enorm < 1e-3 ? "<1e-3" : std::to_string (enorm))
            << " max direction error=" << (edir < 1e-2 ? "<1e-2" : std::to_string (edir)) << std::endl;
  delete f;
}

int main (int argc, const char * argv[])
{
  std::string which = argc > 1 ? argv[1] : "";

  glGrib::Options opts;
  opts.render.width = 64;
  opts.render.height = 64;
  opts.render.backend = "egl";
  glGrib::glStart (opts.render);
  glGrib::Batch batch (opts);
  auto ctx = batch.getContext ();
  glGrib::Loader ld;

  try
    {
      if (which == "pack")
        {
          int bits = std::stoi (argv[2]);
          if (bits ==  8) packError< 8> (&ld, argv[3]);
          if (bits == 16) packError<16> (&ld, argv[3]);
          if (bits == 32) packError<32> (&ld, argv[3]);
        }
      else if (which == "load")
        {
          std::vector<std::string> files (argv + 4, argv + argc);
          load (&ld, std::stof (argv[2]), std::stoi (argv[3]) != 0, files);
        }
      else if (which == "missing")
        missing (&ld, std::stof (argv[2]), std::stof (argv[3]), argv[4]);
      else if (which == "hilo")
        hilo (&ld, std::stof (argv[2]), argv[3], std::vector<std::string> (argv + 4, argv + argc));
      else if (which == "normed")
        normed (&ld, argv[2], std::vector<std::string> (argv + 3, argv + argc));
      else if (which == "scale")
        scale (&ld, std::stof (argv[2]), std::vector<std::string> (argv + 3, argv + argc));
      else if (which == "pref")
        pref (&ld, std::vector<std::string> (argv + 2, argv + argc));
      else if (which == "save")
        save (&ld, std::vector<std::string> (argv + 2, argv + argc));
      else if (which == "vdiff")
        vdiff (&ld, argv[2], std::vector<std::string> (argv + 3, argv + argc));
      else if (which == "value")
        value (&ld, argv[2], std::vector<std::string> (argv + 3, argv + argc));
      else
        std::cerr << "unknown case " << which << std::endl;
    }
  catch (const std::exception & e)
    {
      std::cout << "  exception : " << e.what () << std::endl;
    }

  return 0;
}
