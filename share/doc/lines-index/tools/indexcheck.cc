// NP14 D : the index of pieces gives the same lines as reading the whole records
//   indexcheck FILE lonmin lonmax latmin latmax
// Prints the points read, the time of each read, and "same" or "DIFFERENT" for :
//   1. the first read of the box (whole records, fills the index)
//   2. the same box again (pieces)
// With a 6th argument "nobox", the file is first read without box (the index holds the
// pieces of every record), so that both reads of the box use the pieces; the checksum
// printed must be the same as without "nobox"
#include "glGrib/GSHHG.h"
#include "glGrib/Options.h"

#include <chrono>
#include <iostream>
#include <cstdlib>

using namespace glGrib;

static double readBox (const std::string & path, float lon0, float lon1, float lat0, float lat1,
                       std::vector<float> * lonlat, std::vector<unsigned int> * ind)
{
  OptionsLines o;
  o.path = path;
  o.lonmin = lon0; o.lonmax = lon1; o.latmin = lat0; o.latmax = lat1;
  lonlat->clear (); ind->clear ();
  auto t0 = std::chrono::steady_clock::now ();
  GSHHG::read (o, lonlat, ind);
  auto t1 = std::chrono::steady_clock::now ();
  return std::chrono::duration<double, std::milli> (t1 - t0).count ();
}

static unsigned long checksum (const std::vector<float> & ll, const std::vector<unsigned int> & ind)
{
  unsigned long h = 1469598103934665603UL;
  auto add = [&h] (const void * p, size_t n)
  {
    const unsigned char * c = static_cast<const unsigned char *> (p);
    for (size_t i = 0; i < n; i++)
      h = (h ^ c[i]) * 1099511628211UL;
  };
  add (ll.data (), ll.size () * sizeof (float));
  add (ind.data (), ind.size () * sizeof (unsigned int));
  return h;
}

int main (int argc, char * argv[])
{
  if ((argc != 6) && (argc != 7))
    {
      std::cerr << "Usage: indexcheck FILE lonmin lonmax latmin latmax" << std::endl;
      return 2;
    }
  const std::string path = argv[1];
  const float lon0 = atof (argv[2]), lon1 = atof (argv[3]), lat0 = atof (argv[4]), lat1 = atof (argv[5]);

  std::vector<float> ll1, ll2, ll3, ll0;
  std::vector<unsigned int> i1, i2, i3, i0;

  if (argc == 7)
    readBox (path, 0, 0, -90, 90, &ll0, &i0);

  double t1 = readBox (path, lon0, lon1, lat0, lat1, &ll1, &i1);
  double t2 = readBox (path, lon0, lon1, lat0, lat1, &ll2, &i2);
  int fail = 0;
  bool s12 = (ll1 == ll2) && (i1 == i2);
  fail += ! s12;
  std::cout << path << " box " << lon0 << " " << lon1 << " " << lat0 << " " << lat1
            << " : points " << ll1.size () / 2 << ", first read " << t1 << " ms, again " << t2 << " ms : "
            << (s12 ? "same" : "DIFFERENT") << ", checksum " << checksum (ll1, i1) << std::endl;
  return fail;
}
