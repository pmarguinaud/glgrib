// Read a line file as glgrib does (GSHHG::read or ShapeLib::read), with the 
// readers of the library (new) or of master 18049ab8 compiled in (old) ; print 
// the number of points, of indices, a hash of the arrays, the time, the bytes 
// read (rchar of /proc/self/io) and the maximum resident memory ; with
// LINEREAD_COLD set, the files are first dropped from the page cache
//
// lineread {old|new} {gshhg|shapeline} PATH LONMIN LONMAX LATMIN LATMAX [all|land] [DUMP]

#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"

#include <sys/resource.h>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

namespace glGrib
{
namespace GSHHG_old
{
void read (const OptionsLines &, std::vector<float> *, std::vector<unsigned int> *,
           const std::vector<unsigned int> &, const std::vector<unsigned int> &);
}
namespace ShapeLib_old
{
#ifdef SHAPELIB_LINES
void read (const OptionsLines &, std::vector<float> *, std::vector<unsigned int> *, const std::string &, bool);
#else
void read (const OptionsLines &, std::vector<float> *, std::vector<unsigned int> *, const std::string &);
#endif
}
}

static long rchar ()
{
  std::ifstream f ("/proc/self/io");
  std::string k;
  long v;
  while (f >> k >> v)
    if (k == "rchar:")
      return v;
  return -1;
}

// Drop the file from the page cache (clean pages only, no privilege needed)
static void evict (const std::string & path)
{
  int fd = open (path.c_str (), O_RDONLY);
  if (fd < 0)
    return;
  fdatasync (fd);
  posix_fadvise (fd, 0, 0, POSIX_FADV_DONTNEED);
  close (fd);
}

static unsigned long fnv (const void * p, size_t n, unsigned long h = 1469598103934665603UL)
{
  const unsigned char * c = static_cast<const unsigned char *> (p);
  for (size_t i = 0; i < n; i++)
    h = (h ^ c[i]) * 1099511628211UL;
  return h;
}

int main (int argc, char * argv[])
{
  if (argc < 8)
    {
      std::cerr << "Usage: lineread {old|new} {gshhg|shapeline} PATH LONMIN LONMAX LATMIN LATMAX [all|land] [DUMP]" << std::endl;
      return 1;
    }

  const std::string version = argv[1];
  glGrib::OptionsLines opts;
  opts.format = argv[2];
  opts.path = argv[3];
  opts.lonmin = std::atof (argv[4]); opts.lonmax = std::atof (argv[5]);
  opts.latmin = std::atof (argv[6]); opts.latmax = std::atof (argv[7]);
  const bool land = (argc > 8) && (std::string (argv[8]) == "land");

  // Masks of Coast::setup : land only (default), or levels 1 to 4 (--coast.lakes.on)
  std::vector<unsigned int> mask = {0xff}, code = {1};
  if (! land)
    {
      mask = {0xff, 0xff, 0xff, 0xff};
      code = {1, 2, 3, 4};
    }

  std::vector<float> lonlat;
  std::vector<unsigned int> ind;

  // LINEREAD_COLD=1 : read from the disk, not from the page cache
  if (std::getenv ("LINEREAD_COLD") != nullptr)
    {
      std::string base = opts.path;
      if (opts.format == "gshhg")
        evict (base);
      else
        for (const char * ext : {".shp", ".shx", ".dbf", ".db"})
          evict (base.substr (0, base.length () - 4) + ext);
    }

  const long r0 = rchar ();
  auto t0 = std::chrono::steady_clock::now ();

  if (opts.format == "gshhg")
    {
      if (version == "old")
        glGrib::GSHHG_old::read (opts, &lonlat, &ind, mask, code);
      else
        glGrib::GSHHG::read (opts, &lonlat, &ind, mask, code);
    }
  else
    {
      if (version == "old")
#ifdef SHAPELIB_LINES
        glGrib::ShapeLib_old::read (opts, &lonlat, &ind, opts.selector, true);
      else
        glGrib::ShapeLib::read (opts, &lonlat, &ind, opts.selector, true);
#else
        glGrib::ShapeLib_old::read (opts, &lonlat, &ind, opts.selector);
      else
        glGrib::ShapeLib::read (opts, &lonlat, &ind, opts.selector);
#endif
    }

  auto t1 = std::chrono::steady_clock::now ();
  const long r1 = rchar ();

  struct rusage ru;
  getrusage (RUSAGE_SELF, &ru);

  unsigned long h = fnv (lonlat.data (), lonlat.size () * sizeof (float));
  h = fnv (ind.data (), ind.size () * sizeof (unsigned int), h);

  printf ("points %zu indices %zu hash %016lx time_ms %.1f read_bytes %ld maxrss_kb %ld\n",
          lonlat.size () / 2, ind.size (), h,
          std::chrono::duration<double, std::milli> (t1 - t0).count (), r1 - r0, ru.ru_maxrss);

  if (argc > 9)
    {
      FILE * fp = fopen (argv[9], "w");
      for (size_t i = 0; i < ind.size (); i++)
        if (ind[i] == 0xffffffff)
          fprintf (fp, "R\n");
        else
          fprintf (fp, "%.9g %.9g\n", lonlat[2*ind[i]+0], lonlat[2*ind[i]+1]);
      fclose (fp);
    }

  return 0;
}
