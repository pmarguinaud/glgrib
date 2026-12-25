#include "glGrib/GSHHG.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Resolve.h"
#include "glGrib/OpenGL.h"
#include "glGrib/LonLatSelection.h"

#include <cstdint>

#include <stdexcept>
#include <fstream>

namespace glGrib
{

namespace
{

// Integers of GSHHG files are big-endian, whatever the host
int32_t be32 (const unsigned char * p)
{
  return static_cast<int32_t> ((uint32_t (p[0]) << 24) | (uint32_t (p[1]) << 16) 
                             | (uint32_t (p[2]) <<  8) |  uint32_t (p[3]));
}

class GSHHG_t
{                 /* Global Self-consistent Hierarchical High-resolution Shorelines */
public:
  int id;         /* Unique polygon id number, starting at 0 */
  int n;          /* Number of points in this polygon */
  int flag;       /* = level + version << 8 + greenwich << 16 + source << 24 + river << 25 */
  /* flag contains 5 items, as follows:
   * low byte:    level = flag & 255: Values: 1 land, 2 lake, 3 island_in_lake, 4 pond_in_island_in_lake,
   *              5 Antarctic ice front, 6 Antarctic grounding line; class of the river or border (WDBII)
   * 2nd byte:    version = (flag >> 8) & 255: Values: Should be 12 for GSHHG release 12 (i.e., version 2.2)
   * 3rd byte:    greenwich = (flag >> 16) & 1: Values: Greenwich is 1 if Greenwich is crossed
   * 4th byte:    source = (flag >> 24) & 1: Values: 0 = CIA WDBII, 1 = WVS
   * 4th byte:    river = (flag >> 25) & 1: Values: 0 = not set, 1 = river-lake and level = 2
   */
  int west, east, south, north;   /* min/max extent in micro-degrees */
  int area;       /* Area of polygon in 1/10 km^2 */
  int area_full;  /* Area of original full-resolution polygon in 1/10 km^2 */
  int container;  /* Id of container polygon that encloses this polygon (-1 if none) */
  int ancestor;   /* Id of ancestor polygon in the full resolution set that was the source of this polygon (-1 if none) */

  static const int size = 44;

  bool read (std::ifstream & fh)
  {
    unsigned char buf[size];
    if (! fh.read (reinterpret_cast<char*> (buf), size))
      return false;
    int * v[11] = {&id, &n, &flag, &west, &east, &south, &north, &area, &area_full, &container, &ancestor};
    for (int i = 0; i < 11; i++)
      *v[i] = be32 (&buf[4*i]);
    return true;
  }

  int version () const
  {
    return (flag >> 8) & 0xff;
  }

};

}

void GSHHG::read (const OptionsLines & opts, 
		  std::vector<float> * lonlat,
		  std::vector<unsigned int> * ind, 
                  const std::vector<unsigned int> & mask, 
                  const std::vector<unsigned int> & code)
{
  std::string path = Resolve (opts.path);

  const LonLatSelection box (opts);

  const float microdeg2rad = pi / (1000000. * 180.);

  std::ifstream fh (path, std::ios::in | std::ifstream::binary);

  if (! fh)
    throw std::runtime_error (std::string ("Cannot open GSHHG data : ") + opts.path);
  
  fh.seekg (0, std::ios::end);
  const long size = fh.tellg ();
  fh.seekg (0, std::ios::beg);

  auto selected = [&mask, &code] (const GSHHG_t & h)
  {
    for (size_t i = 0; i < mask.size (); i++)
      if ((h.flag & mask[i]) == code[i])
        return true;
    return false;
  };

  // First pass on the headers : check the file, count the points to keep
  GSHHG_t h;
  long npts = 0, nrec = 0;
  for (long pos = 0; pos < size; )
    {
      if ((size - pos < GSHHG_t::size) || (! h.read (fh)))
        throw std::runtime_error (std::string ("Not a GSHHG file (truncated record) : ") + opts.path);
      if ((h.version () < 12) || (h.version () > 15))
        throw std::runtime_error (std::string ("Not a GSHHG file (version) : ") + opts.path);
      pos += GSHHG_t::size;
      if ((h.n < 0) || (8L * h.n > size - pos))
        throw std::runtime_error (std::string ("Not a GSHHG file (number of points) : ") + opts.path);
      pos += 8L * h.n;
      fh.seekg (pos);
      if (selected (h))
        {
          npts += h.n;
          nrec++;
        }
    }

  lonlat->reserve (lonlat->size () + 2 * npts);
  ind->reserve (ind->size () + npts + nrec);

  fh.clear ();
  fh.seekg (0, std::ios::beg);

  auto restart = [ind] 
  { 
    int n = ind->size (); 
    if ((n > 0) && ((*ind)[n-1] != OpenGL::restart))
      ind->push_back (OpenGL::restart);
  };

  int ip = lonlat->size () / 2;

  std::vector<unsigned char> buf;

  while (h.read (fh))
    {   
      if (! selected (h))
        {
          fh.seekg (8L * h.n, std::ios::cur);
          continue;
        }

      buf.resize (8L * h.n);
      if (! fh.read (reinterpret_cast<char*> (buf.data ()), buf.size ()))
        throw std::runtime_error (std::string ("Cannot read GSHHG data : ") + opts.path);

      for (int i = 0; i < h.n; i++)
        {
          const int32_t x = be32 (&buf[8*i+0]), y = be32 (&buf[8*i+4]);

          bool add = (! box.isOn ()) || box.contains (x / 1000000.0f, y / 1000000.0f);

          if (add)
            {
              float lon = microdeg2rad * x;
              float lat = microdeg2rad * y;

              lonlat->push_back (lon);
              lonlat->push_back (lat);
              ind->push_back (ip);
              ip++;
            }
          else
            {
              restart ();
            }

        }

      restart ();
    }   

}

}
