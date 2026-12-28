#include "glGrib/GSHHG.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Resolve.h"
#include "glGrib/OpenGL.h"
#include "glGrib/LonLatSelection.h"

#include <cstdint>
#include <cmath>
#include <sys/stat.h>

#include <stdexcept>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>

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


// Index of a GSHHG file (NP14 D), kept in memory : the headers of the records, and 
// for each record whose points have been read once, its pieces of at most piece_size
// consecutive points with the bounds of their points. A record is kept or skipped as a 
// whole by its header bounds, but Eurasia is one record of 1.18 million points at f : 
// with the pieces, a box reads only the pieces that meet it.

const int piece_size = 256;

struct Piece
{
  int first, count;               // Points first .. first + count - 1 of the record
  // Bounds (degrees) of the points of the piece and of the segment that joins it to 
  // the last point of the previous piece; longitudes unwrapped the short way, as 
  // LonLatStrips draws the segments : west <= east, any values
  double west, east, south, north;
};

struct Record
{
  GSHHG_t h;
  long offset;                    // Offset of the first point in the file
  std::vector<Piece> pieces;      // Empty until the points have been read
};

struct Index
{
  long size = -1;
  long mtime = 0;
  long mtime_ns = 0;
  bool complete = false;          // All the headers are in records
  std::vector<Record> records;
  std::mutex mutex;               // One reader of the file at a time
};

// Pieces of a record from its points (big-endian micro-degrees)
void cutPieces (Record * r, const unsigned char * buf)
{
  const int n = r->h.n;
  r->pieces.clear ();
  r->pieces.reserve ((n + piece_size - 1) / piece_size);
  double u = 0.0, l0 = 0.0;
  for (int first = 0; first < n; first += piece_size)
    {
      Piece p;
      p.first = first;
      p.count = std::min (piece_size, n - first);
      int i0 = first > 0 ? first - 1 : 0;
      for (int i = i0; i < first + p.count; i++)
        {
          const double lon = be32 (&buf[8*i+0]) / 1000000.0, lat = be32 (&buf[8*i+4]) / 1000000.0;
          if (i == 0)
            u = lon;
          else if (i > i0 || first == 0)
            {
              // Short way; GSHHG longitudes are within [-360, 360]
              double d = lon - l0;
              if (d > 180.0)
                d -= 360.0;
              else if (d < -180.0)
                d += 360.0;
              if ((d > 180.0) || (d < -180.0))
                d = std::remainder (d, 360.0);
              u += d;
            }
          l0 = lon;
          if (i == i0)
            {
              p.west = p.east = u;
              p.south = p.north = lat;
            }
          else
            {
              p.west = std::min (p.west, u); p.east = std::max (p.east, u);
              p.south = std::min (p.south, lat); p.north = std::max (p.north, lat);
            }
        }
      r->pieces.push_back (p);
    }
}

// The index of a file, empty when the file has changed
Index * getIndex (const std::string & path)
{
  static std::mutex mutex;
  static std::map<std::string,std::unique_ptr<Index>> cache;

  struct stat st;
  if (stat (path.c_str (), &st) != 0)
    return nullptr;

  std::lock_guard<std::mutex> lock (mutex);
  auto & idx = cache[path];
  if (! idx)
    idx.reset (new Index ());
  // The caller locks idx->mutex; a file that has changed is indexed again
  std::lock_guard<std::mutex> lock2 (idx->mutex);
  if ((idx->size != st.st_size) || (idx->mtime != st.st_mtim.tv_sec) || (idx->mtime_ns != st.st_mtim.tv_nsec))
    {
      idx->size = st.st_size;
      idx->mtime = st.st_mtim.tv_sec;
      idx->mtime_ns = st.st_mtim.tv_nsec;
      idx->complete = false;
      idx->records.clear ();
    }
  return idx.get ();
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

  Index * index = getIndex (path);
  if (index == nullptr)
    throw std::runtime_error (std::string ("Cannot open GSHHG data : ") + opts.path);
  std::lock_guard<std::mutex> lock (index->mutex);
  if (index->size != size)
    throw std::runtime_error (std::string ("GSHHG data changed while read : ") + opts.path);

  auto selected = [&mask, &code] (const GSHHG_t & h)
  {
    for (size_t i = 0; i < mask.size (); i++)
      if ((h.flag & mask[i]) == code[i])
        return true;
    return false;
  };

  // Records outside the box are skipped at read time
  const LonLatSelection box (opts);

  // Without a box, every selected point is kept
  if (! box.isOn ())
    {
      long npts = 0, nrec = 0;
      for (const auto & r : index->records)
        if (selected (r.h))
          {
            npts += r.h.n;
            nrec++;
          }
      lonlat->reserve (lonlat->size () + 2 * npts);
      ind->reserve (ind->size () + npts + nrec);
    }

  LonLatStrips strips (opts, lonlat, ind);

  std::vector<unsigned char> buf;

  // Position of the stream : move forward by skip (no seek for small jumps)
  long cur = 0;
  auto readPoints = [&] (long offset, int n)
  {
    buf.resize (8L * n);
    if (offset >= cur)
      skip (fh, offset - cur);
    else
      fh.seekg (offset, std::ios::beg);
    if (! fh.read (reinterpret_cast<char*> (buf.data ()), buf.size ()))
      throw std::runtime_error (std::string ("Cannot read GSHHG data : ") + opts.path);
    cur = offset + 8L * n;
  };

  auto addPoints = [&] (int n)
  {
    for (int i = 0; i < n; i++)
      {
        const int32_t x = be32 (&buf[8*i+0]), y = be32 (&buf[8*i+4]);
        strips.add (x / 1000000.0, y / 1000000.0, microdeg2rad * x, microdeg2rad * y);
      }
  };

  // First read of the file : one pass, as without index; the headers are checked, kept 
  // in the index, and the records whose points are read are cut into pieces
  if (! index->complete)
    {
      std::vector<Record> records;
      records.reserve (size / 400);
      Record r;
      GSHHG_t & h = r.h;
      fh.seekg (0, std::ios::beg);
      for (long pos = 0; pos < size; )
        {
          if ((size - pos < GSHHG_t::size) || (! h.read (fh)))
            throw std::runtime_error (std::string ("Not a GSHHG file (truncated record) : ") + opts.path);
          if ((h.version () < 12) || (h.version () > 15))
            throw std::runtime_error (std::string ("Not a GSHHG file (version) : ") + opts.path);
          pos += GSHHG_t::size;
          if ((h.n < 0) || (8L * h.n > size - pos))
            throw std::runtime_error (std::string ("Not a GSHHG file (number of points) : ") + opts.path);
          r.offset = pos;
          r.pieces.clear ();
          pos += 8L * h.n;

          if (! selected (h))
            skip (fh, 8L * h.n);
          else if (! inDomain (box, h))
            {
              skip (fh, 8L * h.n);
              strips.restart ();
            }
          else
            {
              buf.resize (8L * h.n);
              if (! fh.read (reinterpret_cast<char*> (buf.data ()), buf.size ()))
                throw std::runtime_error (std::string ("Cannot read GSHHG data : ") + opts.path);
              cutPieces (&r, buf.data ());
              addPoints (h.n);
              strips.restart ();
            }
          records.push_back (std::move (r));
          r = Record ();
        }
      index->records.swap (records);
      index->complete = true;
      return;
    }

  for (auto & r : index->records)
    {   
      const GSHHG_t & h = r.h;

      if (! selected (h))
        continue;

      // Polygon outside the box : end the strip as if its points had been read and dropped
      if (! inDomain (box, h))
        {
          strips.restart ();
          continue;
        }

      // First read of the points of the record : all of them, and its pieces
      if ((r.pieces.size () == 0) || (! box.isOn ()))
        {
          readPoints (r.offset, h.n);
          if (r.pieces.size () == 0)
            cutPieces (&r, buf.data ());
          addPoints (h.n);
          strips.restart ();
          continue;
        }

      // Pieces that meet the box, read in runs of consecutive pieces; a skipped piece has 
      // no point and no segment in the box, so it ends the strip like the points it holds 
      // would; a run after a skipped piece starts with the last point of that piece (out 
      // of the box), so that the segment that enters the box is drawn as before
      const size_t np = r.pieces.size ();
      for (size_t k = 0; k < np; )
        {
          const Piece & p = r.pieces[k];
          if (! box.overlaps (p.west, p.east, p.south, p.north, 1e-6))
            {
              strips.restart ();
              k++;
              continue;
            }
          size_t k1 = k + 1;
          while ((k1 < np) && box.overlaps (r.pieces[k1].west, r.pieces[k1].east, 
                                            r.pieces[k1].south, r.pieces[k1].north, 1e-6))
            k1++;
          const int first = (p.first > 0) && (k > 0) ? p.first - 1 : p.first;
          const int last = r.pieces[k1-1].first + r.pieces[k1-1].count;
          readPoints (r.offset + 8L * first, last - first);
          addPoints (last - first);
          k = k1;
        }

      strips.restart ();
    }   

}

}
