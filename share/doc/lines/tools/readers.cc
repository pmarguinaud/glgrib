// Probe of the line readers of glgrib (GSHHG::read, ShapeLib::read, DBase),
// without OpenGL. Usage : see tools/run.sh
//   readers read  FORMAT PATH [LEVELS] [lonmin lonmax latmin latmax]
//   readers gshhg PATH          statistics of a GSHHG binary file (own parser)
//   readers dbase PATH          records read by glGrib::DBase (PATH without .dbf)
//   readers shp   PATH          statistics of a shapefile (shapelib)
//   readers points PATH         writes a point shapefile at PATH and reads it

#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"
#include "glGrib/DBase.h"
#include "glGrib/OpenGL.h"

#include <shapefil.h>
#include <sys/resource.h>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace
{

long maxrss ()
{
  struct rusage ru;
  getrusage (RUSAGE_SELF, &ru);
  return ru.ru_maxrss; // kB
}

uint32_t be32 (const unsigned char * p)
{
  return (uint32_t (p[0]) << 24) | (uint32_t (p[1]) << 16) | (uint32_t (p[2]) << 8) | uint32_t (p[3]);
}

// Statistics of the vertex and index lists given by a reader
void stats (const std::vector<float> & lonlat, const std::vector<unsigned int> & ind)
{
  const float pi = 3.14159265f;
  long nstrip = 0, nseg = 0, njump = 0, nlong = 0, nsingle = 0, len = 0;
  double maxseg = 0.0;
  for (size_t i = 0; i < ind.size (); i++)
    {
      if (ind[i] == glGrib::OpenGL::restart)
        {
          if (len == 1)
            nsingle++;
          len = 0;
          continue;
        }
      if (len == 0)
        nstrip++;
      len++;
      if ((len > 1) && (ind[i-1] != glGrib::OpenGL::restart))
        {
          nseg++;
          float lon1 = lonlat[2*ind[i-1]], lat1 = lonlat[2*ind[i-1]+1];
          float lon2 = lonlat[2*ind[i]],   lat2 = lonlat[2*ind[i]+1];
          float dlon = std::fabs (lon2 - lon1);
          if (dlon > pi)
            njump++;
          // Great-circle length of the segment (degrees)
          double c = std::sin (lat1) * std::sin (lat2) + std::cos (lat1) * std::cos (lat2) * std::cos (lon2 - lon1);
          double d = std::acos (std::max (-1.0, std::min (1.0, c))) * 180.0 / M_PI;
          if (d > 5.0)
            nlong++;
          maxseg = std::max (maxseg, d);
        }
    }
  if (len == 1)
    nsingle++;
  std::cout << "  points " << lonlat.size () / 2 << ", indices " << ind.size ()
            << ", strips " << nstrip << ", segments " << nseg
            << ", single-point strips " << nsingle << std::endl;
  std::cout << "  segments with |dlon| > 180 deg " << njump
            << ", longer than 5 deg " << nlong << ", longest " << maxseg << " deg" << std::endl;
  std::cout << "  GPU memory " << (lonlat.size () * 4 + ind.size () * 4) / 1024 << " kB" << std::endl;
}

void doRead (int argc, char * argv[])
{
  glGrib::OptionsLines opts;
  opts.format = argv[2];
  opts.path = argv[3];
  std::vector<unsigned int> mask, code;
  if (argc > 4)
    {
      std::string levels = argv[4];
      if (levels == "all")
        {
          mask.push_back (0); code.push_back (0);
        }
      else
        for (char c : levels)
          {
            mask.push_back (0xff); code.push_back (c - '0');
          }
    }
  else
    {
      mask.push_back (0); code.push_back (0);
    }
  if (argc > 8)
    {
      opts.lonmin = atof (argv[5]); opts.lonmax = atof (argv[6]);
      opts.latmin = atof (argv[7]); opts.latmax = atof (argv[8]);
    }
  if (argc > 9)
    opts.selector = argv[9];

  std::vector<float> lonlat;
  std::vector<unsigned int> ind;
  long rss0 = maxrss ();
  auto t0 = std::chrono::steady_clock::now ();
  if (opts.format == "gshhg")
    glGrib::GSHHG::read (opts, &lonlat, &ind, mask, code);
  else
    glGrib::ShapeLib::read (opts, &lonlat, &ind, opts.selector);
  auto t1 = std::chrono::steady_clock::now ();
  long rss1 = maxrss ();
  double dt = std::chrono::duration<double> (t1 - t0).count ();
  std::cout << opts.path << " (" << opts.format << ", levels " << (argc > 4 ? argv[4] : "all") << ")" << std::endl;
  std::printf ("  read in %.3f s, max RSS +%ld kB, vectors %ld kB (capacity)\n", dt, rss1 - rss0,
               long ((lonlat.capacity () + ind.capacity ()) * 4 / 1024));
  stats (lonlat, ind);
}

// Own GSHHG parser (big-endian, 11 int header + n points)
void doGshhg (const char * path)
{
  std::ifstream fh (path, std::ios::binary);
  std::map<int,long> poly, pts, closed, cross;
  std::map<int,int> version, greenwich;
  long npoly = 0, xneg = 0, xmin = 2000000000, xmax = -2000000000;
  long antarctica = 0;
  unsigned char h[44];
  while (fh.read (reinterpret_cast<char*> (h), 44))
    {
      int n = be32 (h + 4), flag = be32 (h + 8);
      int level = flag & 0xff;
      int south = be32 (h + 20);
      std::vector<unsigned char> p (8 * size_t (n));
      if (! fh.read (reinterpret_cast<char*> (p.data ()), p.size ()))
        {
          std::cout << "  truncated polygon " << npoly << std::endl;
          break;
        }
      npoly++;
      poly[level]++;
      pts[level] += n;
      version[(flag >> 8) & 0xff]++;
      greenwich[(flag >> 16) & 0x3]++;
      int x0 = be32 (p.data ()), y0 = be32 (p.data () + 4);
      int xn = be32 (p.data () + 8 * (n - 1)), yn = be32 (p.data () + 8 * (n - 1) + 4);
      if ((x0 == xn) && (y0 == yn))
        closed[level]++;
      if (south < -60000000)
        antarctica++;
      for (int i = 0; i < n; i++)
        {
          int x = be32 (p.data () + 8 * i);
          xmin = std::min<long> (xmin, x); xmax = std::max<long> (xmax, x);
          if (x < 0)
            xneg++;
          if (i > 0)
            {
              int xp = be32 (p.data () + 8 * (i - 1));
              if (std::abs (long (x) - long (xp)) > 180000000L)
                cross[level]++;
            }
        }
    }
  std::cout << path << ": " << npoly << " polygons, longitudes "
            << xmin / 1e6 << " .. " << xmax / 1e6 << " deg, " << xneg << " points with lon < 0, "
            << antarctica << " polygons south of 60S" << std::endl;
  for (auto & l : poly)
    std::cout << "  level " << l.first << ": " << l.second << " lines, " << pts[l.first]
              << " points, closed (first == last) " << closed[l.first]
              << ", jumps of more than 180 deg " << cross[l.first] << std::endl;
  for (auto & v : version)
    std::cout << "  version " << v.first << ": " << v.second << std::endl;
  for (auto & g : greenwich)
    std::cout << "  greenwich flag " << g.first << ": " << g.second << std::endl;
}

void doDbase (const char * path)
{
  glGrib::DBase d;
  if (! d.open (path))
    {
      std::cout << "cannot open " << path << ".dbf" << std::endl;
      return;
    }
  std::cout << path << ".dbf: " << d.header.count << " records, record length "
            << d.header.record_length << ", " << d.fields.size () << " fields" << std::endl;
  for (auto & f : d.fields)
    std::cout << "  field '" << std::string (reinterpret_cast<char*> (f.name), strnlen (reinterpret_cast<char*> (f.name), 11))
              << "' type " << f.type << " length " << int (f.length) << std::endl;
  glGrib::DBase::record_t r;
  for (int k = 0; (k < 2) && d.read (&r); k++)
    {
      std::cout << "  record " << k << ":";
      for (auto & s : r)
        std::cout << " [" << s << "]";
      std::cout << std::endl;
    }
}

// Writes a point shapefile (3 records) and its .dbf at PATH, then reads it with ShapeLib::read
void doPoints (const char * path)
{
  SHPHandle fp = SHPCreate (path, SHPT_POINT);
  DBFHandle db = DBFCreate (path);
  DBFAddField (db, "name", FTString, 10, 0);
  double x[3] = {0.0, 10.0, 20.0}, y[3] = {45.0, 50.0, 45.0};
  for (int i = 0; i < 3; i++)
    {
      SHPObject * s = SHPCreateSimpleObject (SHPT_POINT, 1, &x[i], &y[i], nullptr);
      int k = SHPWriteObject (fp, -1, s);
      DBFWriteStringAttribute (db, k, 0, "p");
      SHPDestroyObject (s);
    }
  SHPClose (fp);
  DBFClose (db);
  glGrib::OptionsLines opts;
  opts.path = std::string (path) + ".shp";
  std::vector<float> lonlat;
  std::vector<unsigned int> ind;
  glGrib::ShapeLib::read (opts, &lonlat, &ind, "");
  std::cout << "point shapefile, 3 records: indices";
  for (auto i : ind)
    std::cout << " " << (i == glGrib::OpenGL::restart ? std::string ("R") : std::to_string (i));
  std::cout << std::endl;
}

void doShp (const char * path)
{
  SHPHandle fp = SHPOpen (path, "r");
  if (fp == nullptr)
    {
      std::cout << "cannot open " << path << std::endl;
      return;
    }
  int n, type;
  double minb[4], maxb[4];
  SHPGetInfo (fp, &n, &type, minb, maxb);
  long nv = 0, np = 0, polelines = 0, meridian = 0;
  for (int i = 0; i < n; i++)
    {
      SHPObject * s = SHPReadObject (fp, i);
      nv += s->nVertices; np += s->nParts;
      for (int j = 1; j < s->nVertices; j++)
        {
          if ((s->padfY[j] < -89.9) && (s->padfY[j-1] < -89.9))
            polelines++;
          if ((std::fabs (std::fabs (s->padfX[j]) - 180.0) < 1e-6) && (s->padfX[j] == s->padfX[j-1]))
            meridian++;
        }
      SHPDestroyObject (s);
    }
  std::cout << path << ": type " << SHPTypeName (type) << ", " << n << " records, " << np
            << " parts, " << nv << " vertices; segments along 90S " << polelines
            << ", along the 180 deg meridian " << meridian << std::endl;
  SHPClose (fp);
}

}

int main (int argc, char * argv[])
{
  std::string mode = argc > 1 ? argv[1] : "";
  if ((mode == "read") && (argc > 3))
    doRead (argc, argv);
  else if ((mode == "gshhg") && (argc > 2))
    doGshhg (argv[2]);
  else if ((mode == "dbase") && (argc > 2))
    doDbase (argv[2]);
  else if ((mode == "points") && (argc > 2))
    doPoints (argv[2]);
  else if ((mode == "shp") && (argc > 2))
    doShp (argv[2]);
  else
    {
      std::cerr << "usage: readers read|gshhg|dbase|shp ..." << std::endl;
      return 1;
    }
  return 0;
}
