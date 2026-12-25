// Probe of glGrib::Loader and glGrib::Container: metadata, timings, diff and
// time interpolation, file descriptors, iteration over the messages of a file.
// Usage : probe CASE ARGS... ; see tools/run.sh

#include <sstream>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <set>
#include <list>
#include <memory>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <type_traits>
#include <dirent.h>
#include <sys/resource.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "glGrib/Loader.h"
#include "glGrib/Container.h"
#include "glGrib/Geometry.h"
#include "glGrib/Batch.h"
#include "glGrib/Backend.h"
#include "glGrib/Grok.h"
#include "glGrib/Resolve.h"
#include "glGrib/MD5.h"

namespace
{

double now ()
{
  return std::chrono::duration<double> (std::chrono::steady_clock::now ().time_since_epoch ()).count ();
}

int countFd ()
{
  int n = 0;
  DIR * d = opendir ("/proc/self/fd");
  while (readdir (d))
    n++;
  closedir (d);
  return n;
}

std::string date (const glGrib::OptionDate & d)
{
  char tmp[64];
  snprintf (tmp, sizeof (tmp), "%04ld-%02ld-%02ld %02ld:%02ld", d.year, d.month, d.day, d.hour, d.minute);
  return tmp;
}

void showMeta (const std::string & file)
{
  glGrib::Loader ld;
  glGrib::OptionsGeometry og;
  glGrib::FieldMetadata meta;
  glGrib::BufferPtr<float> val;
  ld.load (&val, glGrib::OptionFieldRef (file), og, &meta);
  std::cout << file.substr (file.find_last_of ('/') + 1) << std::endl
            << "  name '" << meta.getName () << "' CLNOMA '" << meta.CLNOMA << "' shortName '" << meta.shortName << "'"
            << " d/c/n " << meta.discipline << "/" << meta.parameterCategory << "/" << meta.parameterNumber << std::endl
            << "  base " << date (meta.base) << " term " << date (meta.term) << std::endl
            << "  min " << meta.valmin << " max " << meta.valmax << std::endl;
  glGrib::HandlePtr ghp = ld.handleFromFile (file);
  codes_handle * h = ghp->getCodesHandle ();
  long vd = 0, vt = 0;
  codes_get_long (h, "validityDate", &vd);
  codes_get_long (h, "validityTime", &vt);
  char sr[64] = "";
  size_t len = sizeof (sr);
  codes_get_string (h, "stepRange", sr, &len);
  std::cout << "  ecCodes : stepRange " << sr << " validityDate " << vd << " validityTime " << vt << std::endl;
}

void timing (const std::string & file)
{
  // Each step is run once to warm up, then n times
  glGrib::OptionsGeometry og;
  glGrib::Loader ld;
  ld.setSize (1);
  glGrib::HandlePtr ghp = ld.handleFromFile (file);
  codes_handle * h = ghp->getCodesHandle ();
  size_t len = 0;
  codes_get_size (h, "values", &len);
  std::vector<double> v (len);
  glGrib::FieldMetadata meta;
  glGrib::BufferPtr<float> val;

  auto time = [] (std::function<void ()> f)
  {
    const int n = 5;
    f ();
    double t0 = now ();
    for (int i = 0; i < n; i++)
      f ();
    return 1000 * (now () - t0) / n;
  };

  double tmeta = time ([&] () { ld.load (nullptr, glGrib::OptionFieldRef (file), og, &meta); });
  double tload = time ([&] () { ld.load (&val, glGrib::OptionFieldRef (file), og, &meta); });
  double tdeco = time ([&] () { size_t l = len; codes_get_double_array (h, "values", v.data (), &l); });
  double tfresh = time ([&] () { size_t l = len; std::vector<double> w (len); codes_get_double_array (h, "values", w.data (), &l); });
  double tstat = time ([&] () { double x; codes_get_double (h, "minimum", &x); codes_get_double (h, "maximum", &x); });
  // Without the cache of the loader : read the message, then load its metadata only
  double topen = time ([&] () { glGrib::Loader l; l.handleFromFile (file); });
  double tcold = time ([&] () { glGrib::Loader l; l.load (nullptr, glGrib::OptionFieldRef (file), og, &meta); });
  std::cout << std::fixed << std::setprecision (1)
            << file.substr (file.find_last_of ('/') + 1) << " (" << len << " points) : "
            << "read message " << topen << " ms, read + load (nullptr) " << tcold << " ms ; cached handle : "
            << "load (nullptr) " << tmeta << " ms, load (values) " << tload << " ms ; "
            << "ecCodes : values " << tdeco << " ms (new array : " << tfresh << " ms), minimum + maximum " << tstat << " ms" << std::endl;
}

void fdleak (const std::string & file)
{
  glGrib::Loader ld;
  glGrib::OptionsGeometry og;
  int n0 = countFd ();
  std::string msg;
  for (int i = 0; i < 20; i++)
    {
      try
        {
          glGrib::FieldMetadata meta;
          ld.load (nullptr, glGrib::OptionFieldRef (file), og, &meta);
        }
      catch (const std::exception & e)
        {
          msg = e.what ();
        }
    }
  std::cout << "20 failed loads of " << file.substr (file.find_last_of ('/') + 1) << " : '" << msg << "' ; open file descriptors "
            << n0 << " -> " << countFd () << std::endl;
}

void iterate (const std::string & file)
{
  // Walk by position (Container::size, getExt)
  glGrib::Container * cont = glGrib::Container::create (file, true);
  cont->buildIndex ();
  std::cout << "walk over " << file.substr (file.find_last_of ('/') + 1) << " : " << cont->size () << " messages" << std::endl;
  for (size_t i = 0; i < cont->size (); i++)
    std::cout << "  " << i << " " << cont->getExt (i) << std::endl;
  std::cout << "  end" << std::endl;
}

void combine (const std::string & f1, const std::string & f2, float slot, bool diff)
{
  glGrib::Loader ld;
  glGrib::OptionsGeometry og;
  glGrib::FieldMetadata meta;
  glGrib::BufferPtr<float> val;
  std::vector<glGrib::OptionFieldRef> path = {glGrib::OptionFieldRef (f1), glGrib::OptionFieldRef (f2)};
  ld.load (&val, glGrib::Loader::Request (path, slot).setDiff (diff), og, &meta);
  const int size = val->size ();
  int nmis = 0;
  for (int i = 0; i < size; i++)
    if (val[i] == meta.valmis)
      nmis++;
  std::cout << (diff ? "diff" : "interpolation") << " of " << f1.substr (f1.find_last_of ('/') + 1)
            << " and " << f2.substr (f2.find_last_of ('/') + 1) << " : min " << meta.valmin << " max " << meta.valmax
            << " valmis " << meta.valmis << " ; " << nmis << " of " << size << " points equal valmis" << std::endl;
}

// Write OUT.a : the field of IN, and OUT.b : the same plus 2 east of longitude 2
// (missing values kept); both in IEEE packing, so that the values are exact
void shift (const std::string & in, const std::string & out)
{
  FILE * fp = fopen (in.c_str (), "r");
  int err = 0;
  codes_handle * h = codes_handle_new_from_file (nullptr, fp, PRODUCT_GRIB, &err);
  fclose (fp);
  size_t len = 0;
  codes_get_size (h, "values", &len);
  std::vector<double> lat (len), lon (len), val (len);
  codes_grib_get_data (h, lat.data (), lon.data (), val.data ());
  double vmis;
  codes_get_double (h, "missingValue", &vmis);
  size_t l = 10;
  codes_set_string (h, "packingType", "grid_ieee", &l);
  codes_set_double_array (h, "values", val.data (), len);
  codes_write_message (h, (out + ".a").c_str (), "w");
  for (size_t i = 0; i < len; i++)
    {
      double x = lon[i] > 180 ? lon[i] - 360 : lon[i];
      if ((val[i] != vmis) && (x > 2))
        val[i] += 2;
    }
  codes_set_double_array (h, "values", val.data (), len);
  codes_write_message (h, (out + ".b").c_str (), "w");
  codes_handle_delete (h);
}

// Values loaded by the loader (float decoding) against codes_get_double_array : extrema,
// means, largest relative difference, growth of the peak memory per point during the
// first load of the values
void decode (const std::string & file)
{
  glGrib::Loader ld;
  ld.setSize (4);
  glGrib::OptionsGeometry og;
  glGrib::FieldMetadata meta;
  glGrib::BufferPtr<float> val;
  ld.load (nullptr, glGrib::OptionFieldRef (file), og, &meta);
  struct rusage r0, r1;
  getrusage (RUSAGE_SELF, &r0);
  ld.load (&val, glGrib::OptionFieldRef (file), og, &meta);
  getrusage (RUSAGE_SELF, &r1);
  codes_handle * h = ld.handleFromFile (file)->getCodesHandle ();
  size_t len = 0;
  codes_get_size (h, "values", &len);
  std::vector<double> v (len);
  codes_get_double_array (h, "values", v.data (), &len);
  double maxrel = 0.0, vmean = 0.0, dmean = 0.0;
  float vmin = +std::numeric_limits<float>::max (), vmax = -std::numeric_limits<float>::max ();
  float dmin = vmin, dmax = vmax;
  for (size_t i = 0; i < len; i++)
    {
      const float d = v[i];
      if (d != val[i])
        maxrel = std::max (maxrel, std::abs (double (val[i]) - v[i]) / std::abs (v[i]));
      vmin = std::min (vmin, val[i]); vmax = std::max (vmax, val[i]);
      dmin = std::min (dmin, d); dmax = std::max (dmax, d);
      vmean += val[i]; dmean += d;
    }
  vmean /= len; dmean /= len;
  const double mrel = std::abs (vmean - dmean) / std::max (std::abs (dmean), 1e-30);
  std::cout << file.substr (file.find_last_of ('/') + 1) << " : " << len << " points ; extrema "
            << ((vmin == dmin) && (vmax == dmax) ? "equal" : "differ") 
            << " ; means " << (mrel <= 1e-7 ? "equal" : "differ") << " (" << mrel << ")"
            << " ; maxrel " << (maxrel <= 2e-7 ? "<= 2e-7" : "> 2e-7") << " (" << maxrel << ")"
            << " ; memory " << (1024.0 * (r1.ru_maxrss - r0.ru_maxrss)) / len << " bytes per point" << std::endl;
}

// Bytes read by the process so far (rchar of /proc/self/io)
long long bytesRead ()
{
  std::ifstream io ("/proc/self/io");
  std::string key;
  long long n = 0;
  while (io >> key >> n)
    if (key == "rchar:")
      return n;
  return -1;
}

// A file changed on disk : copy is loaded from src1, loaded again unchanged, replaced by
// src2 (written in place, or renamed over copy with mode "rename"), then loaded again
// with the same loader; minimum of the field and bytes read by each load
void reload (const std::string & mode, const std::string & src1, const std::string & src2, 
             const std::string & copy)
{
  auto put = [&copy, &mode] (const std::string & src)
  {
    std::ifstream in (src, std::ios::binary);
    const std::string out = mode == "rename" ? copy + ".new" : copy;
    std::ofstream os (out, std::ios::binary | std::ios::trunc);
    os << in.rdbuf ();
    os.close ();
    if (mode == "rename")
      std::rename (out.c_str (), copy.c_str ());
  };
  glGrib::Loader ld;
  ld.setSize (4);
  glGrib::OptionsGeometry og;
  auto show = [&ld, &og, &copy] (const std::string & what)
  {
    glGrib::FieldMetadata meta;
    glGrib::BufferPtr<float> val;
    const long long b0 = bytesRead ();
    ld.load (&val, glGrib::OptionFieldRef (copy), og, &meta);
    const long long b1 = bytesRead ();
    std::cout << what << " : min " << meta.valmin << " ; read " << b1 - b0 << std::endl;
  };
  put (src1);
  show ("first");
  show ("unchanged");
  put (src2);
  show ("changed");
  show ("unchanged");
}

// Messages of a file in the shared container (review), before and after the file
// is replaced by another (a new container if the type of the file changed)
void reindex (const std::string & src1, const std::string & src2, const std::string & copy)
{
  auto put = [&copy] (const std::string & src)
  {
    std::ifstream in (src, std::ios::binary);
    std::ofstream os (copy, std::ios::binary | std::ios::trunc);
    os << in.rdbuf ();
  };
  put (src1);
  glGrib::Container * cont = glGrib::Container::create (copy, true);
  cont->buildIndex ();
  std::cout << cont->size () << " " << cont->getExt (0);
  put (src2);
  glGrib::Container * cont2 = glGrib::Container::create (copy, true);
  cont2->buildIndex ();
  std::cout << " ; " << (cont2 == cont ? "same" : "new") << " container ; " << cont2->size ();
  if (cont2->size () > 0)
    std::cout << " " << cont2->getExt (0);
  std::cout << std::endl;
}

// Message found by each selector in the shared container of the file (the index of the
// loader) or in a new container each time (search from the start of the file)
void select (const std::string & mode, const std::string & file, const std::vector<std::string> & sel)
{
  for (const auto & ext : sel)
    {
      std::cout << ext << " -> ";
      glGrib::Container * cont = glGrib::Container::create (file, mode == "shared");
      try
        {
          codes_handle * h = cont->getHandleByExt (ext);
          const void * msg = nullptr;
          size_t len = 0;
          codes_get_message (h, &msg, &len);
          glGrib::MD5 ctx;
          ctx.update (msg, len);
          std::cout << ctx.asString () << std::endl;
          codes_handle_delete (h);
        }
      catch (const std::exception & e)
        {
          std::cout << "exception: " << e.what () << std::endl;
        }
      glGrib::Container::remove (cont);
    }
}

}

int main (int argc, const char * argv[])
{
  std::string which = argc > 1 ? argv[1] : "";
  std::vector<std::string> args (argv + std::min (argc, 2), argv + argc);

  try
    {
      if (which == "meta")
        {
          for (const auto & f : args)
            showMeta (f);
        }
      else if (which == "timing")
        {
          for (const auto & f : args)
            timing (f);
        }
      else if (which == "fdleak")
        {
          for (const auto & f : args)
            fdleak (f);
        }
      else if (which == "iterate")
        {
          for (const auto & f : args)
            iterate (f);
        }
      else if (which == "grok")
        {
          // What "glgrib FILE" does with each file
          const char * kind[] = {"UNKNOWN", "LFI", "GRIB", "LFI_EXT", "GRIB_EXT", "MISSING"};
          for (const auto & f : args)
            {
              glGrib::Options opts;
              const char * argv1[] = {"glgrib", f.c_str ()};
              bool ok = opts.parse (2, argv1);
              std::cout << f.substr (f.find_last_of ('/') + 1) << " : Grok " << kind[static_cast<int> (glGrib::Grok (f))]
                        << " ; shell.on " << opts.shell.on << " review.on " << opts.review.on
                        << " field[0].path " << opts.field[0].path.size () << " parse " << ok << std::endl;
            }
        }
      else if (which == "decode")
        {
          for (const auto & f : args)
            decode (f);
        }
      else if (which == "select")
        {
          select (args[0], args[1], std::vector<std::string> (args.begin () + 2, args.end ()));
        }
      else if (which == "reload")
        {
          reload (args[0], args[1], args[2], args[3]);
        }
      else if (which == "reindex")
        {
          reindex (args[0], args[1], args[2]);
        }
      else if (which == "md5")
        {
          // The digest of a context read twice
          glGrib::MD5 ctx;
          ctx.update ("abc", 3);
          std::cout << ctx.asString () << " " << ctx.asString () << std::endl;
        }
      else if (which == "resolve")
        {
          for (const auto & f : args)
            std::cout << "Resolve (" << f << ") = " << glGrib::Resolve (f) << " ; HOME=" << getenv ("HOME") << std::endl;
        }
      else if (which == "shift")
        {
          shift (args[0], args[1]);
        }
      else if ((which == "diff") || (which == "interp"))
        {
          // Geometry::load creates OpenGL buffers
          glGrib::Options opts;
          opts.render.width = 64;
          opts.render.height = 64;
          opts.render.backend = "egl";
          glGrib::glStart (opts.render);
          glGrib::Batch batch (opts);
          auto ctx = batch.getContext ();
          float slot = which == "diff" ? 0.0f : std::stof (args[2]);
          combine (args[0], args[1], slot, which == "diff");
        }
      else
        {
          std::cerr << "Usage: probe meta|timing|fdleak|iterate|grok|resolve|shift|diff|interp|decode|select|reload|reindex ARGS" << std::endl;
          return 1;
        }
    }
  catch (const std::exception & e)
    {
      std::cout << "exception: " << e.what () << std::endl;
      return 2;
    }
  return 0;
}
