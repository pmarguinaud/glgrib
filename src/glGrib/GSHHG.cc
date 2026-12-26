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

// Skip n bytes : a seek drops the buffer of the stream, use it for large jumps only
void skip (std::ifstream & fh, long n)
{
  if (n >= 65536)
    fh.seekg (n, std::ios::cur);
  else
    fh.ignore (n);
}

// May a point of the polygon be in the box ? Polygon bounds are in micro-degrees,
// longitudes from 0 to 360, except for polygons crossing Greenwich : west < 0 and 
// points stored from 0 to east and from 360 + west to 360. The bounds of some 
// polygons miss their points by up to 0.14 degree (WDBII borders) : widen them by 1 degree
bool inDomain (const LonLatSelection & box, const GSHHG_t & h)
{
  if (! box.isOn ())
    return true;
  const double west = h.west / 1000000.0, east = h.east / 1000000.0;
  const double south = h.south / 1000000.0, north = h.north / 1000000.0;
  return box.overlaps (west, east, south, north, 1.0);
}

}

void GSHHG::read (const OptionsLines & opts, 
		  std::vector<float> * lonlat,
		  std::vector<unsigned int> * ind, 
                  const std::vector<unsigned int> & mask, 
                  const std::vector<unsigned int> & code)
{
  std::string path = Resolve (opts.path);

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

  // Records outside the box are skipped at read time
  const LonLatSelection box (opts);

  // Read the header at pos and check it; pos moves to the next header
  GSHHG_t h;
  auto header = [&] (long * pos)
  {
    if ((size - *pos < GSHHG_t::size) || (! h.read (fh)))
      throw std::runtime_error (std::string ("Not a GSHHG file (truncated record) : ") + opts.path);
    if ((h.version () < 12) || (h.version () > 15))
      throw std::runtime_error (std::string ("Not a GSHHG file (version) : ") + opts.path);
    *pos += GSHHG_t::size;
    if ((h.n < 0) || (8L * h.n > size - *pos))
      throw std::runtime_error (std::string ("Not a GSHHG file (number of points) : ") + opts.path);
    *pos += 8L * h.n;
  };

  // Without a box, a first pass on the headers checks the file and counts the points to 
  // keep; with a box, few points are kept and the headers are checked in the single pass
  if (! box.isOn ())
    {
      long npts = 0, nrec = 0;
      for (long pos = 0; pos < size; )
        {
          header (&pos);
          skip (fh, 8L * h.n);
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
    }

  LonLatStrips strips (opts, lonlat, ind);

  std::vector<unsigned char> buf;

  for (long pos = 0; pos < size; )
    {   
      header (&pos);

      if (! selected (h))
        {
          skip (fh, 8L * h.n);
          continue;
        }

      // Polygon outside the box : skip its points, end the strip as if they 
      // had been read and dropped
      if (! inDomain (box, h))
        {
          skip (fh, 8L * h.n);
          strips.restart ();
          continue;
        }

      buf.resize (8L * h.n);
      if (! fh.read (reinterpret_cast<char*> (buf.data ()), buf.size ()))
        throw std::runtime_error (std::string ("Cannot read GSHHG data : ") + opts.path);

      for (int i = 0; i < h.n; i++)
        {
          const int32_t x = be32 (&buf[8*i+0]), y = be32 (&buf[8*i+4]);

          strips.add (x / 1000000.0, y / 1000000.0, microdeg2rad * x, microdeg2rad * y);
        }

      strips.restart ();
    }   

}

}
