#include "glGrib/ShapeLib.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/DBase.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"
#include "glGrib/OpenGL.h"
#include "glGrib/LonLatDomain.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <shapefil.h>


#include <stdexcept>
#include <iostream>


namespace glGrib
{

namespace
{

// Little-endian 32-bit integer and 64-bit float of a shapefile record
int32_t le32 (const unsigned char * p)
{
  return static_cast<int32_t> (uint32_t (p[0]) | (uint32_t (p[1]) << 8) 
                            | (uint32_t (p[2]) << 16) | (uint32_t (p[3]) << 24));
}

double le64 (const unsigned char * p)
{
  uint64_t u = 0;
  for (int i = 7; i >= 0; i--)
    u = (u << 8) | p[i];
  double d;
  memcpy (&d, &u, sizeof (d));
  return d;
}

// May a point of shape i be in the domain ? Reads only the bounds and the 
// number of points (*npts) at the start of the record of a line or polygon 
// shape; true for other shapes, or if the record cannot be read (then 
// SHPReadObject decides). The bounds are exact; widen them by 1 degree as
// for GSHHG (and against rounding of the points to float)
bool inDomain (const LonLatDomain & domain, SHPHandle fp, int i, int * npts)
{
  *npts = 0;
  if (! domain.isOn ())
    return true;

  // Record header (8 bytes), then shape type, xmin, ymin, xmax, ymax, nparts, npoints
  const int len = 4 + 32 + 4 + 4;
  unsigned char buf[len];

  if ((i < 0) || (i >= fp->nRecords) || (fp->panRecSize[i] < len) 
   || (fp->sHooks.FSeek (fp->fpSHP, fp->panRecOffset[i] + 8, SEEK_SET) != 0)
   || (fp->sHooks.FRead (buf, len, 1, fp->fpSHP) != 1))
    return true;

  switch (le32 (&buf[0]))
    {
      case SHPT_ARC: case SHPT_ARCZ: case SHPT_ARCM:
      case SHPT_POLYGON: case SHPT_POLYGONZ: case SHPT_POLYGONM:
        break;
      default:
        return true;
    }

  *npts = le32 (&buf[40]);

  return domain.overlaps (le64 (&buf[4]), le64 (&buf[20]), le64 (&buf[12]), le64 (&buf[28]), 1.0);
}

}

void ShapeLib::read 
  (const OptionsLines & opts, std::vector<float> * lonlat,
   std::vector<unsigned int> * ind, const std::string & selector)
{
  const LonLatDomain domain (opts);

  std::string path = Resolve (opts.path);
  if (path.length () > 4)
    path = path.substr (0, path.length () - 4);

  SHPHandle fp = SHPOpen (path.c_str (), "r");

  DBase d;
  d.convert2sqlite (path);

  if (fp == nullptr)
    throw std::runtime_error (std::string ("Cannot open Shapefile data : ") + path);

  double minb[4], maxb[4];
  int ntype, nentities;
  SHPGetInfo (fp, &nentities, &ntype, minb, maxb);

  std::vector<int> list;

  if (selector != "")
    {
      std::string sql = "SELECT rowid FROM dbase WHERE " + selector + ";";

      SQLite db (path + ".db");
      SQLite::stmt st = db.prepare (sql);

      int k;
      while (st.fetchRow (&k))
        list.push_back (k-1);

    }
  else
    {
      for (int i = 0; i < nentities; i++)
        list.push_back (i);
    }

  auto restart = [ind] 
  { 
    int n = ind->size (); 
    if ((n > 0) && ((*ind)[n-1] != OpenGL::restart))
      ind->push_back (OpenGL::restart);
  };

  int ip = 0;
  for (size_t k = 0; k < list.size (); k++)
    {
      int i = list[k];

      // Shape outside the domain : skip it, end the strip as if its points 
      // had been read and dropped
      int npts = 0;
      if (! inDomain (domain, fp, i, &npts))
        {
          if (npts > 0)
            restart ();
          continue;
        }

      SHPObject * shape = SHPReadObject(fp, i);

      if (shape == nullptr)
        throw std::runtime_error (std::string ("Cannot read record Shapefile data : ") + path);
      

      for (int j = 0, ipart = 0; j < shape->nVertices; j++)
        {
          bool newpart = false;

          if (j == 0 && shape->nParts > 0)
            {
              SHPPartTypeName (shape->panPartType[ipart]);
              ipart++;
              newpart = true;
            }
          
          if ((ipart < shape->nParts) && (shape->panPartStart[ipart] == j))
            {
              SHPPartTypeName (shape->panPartType[ipart]);
              ipart++;
              newpart = true;
            }

          if (newpart)
            restart ();

          bool add = true;

          if (domain.isOn ())
            add = domain.contains (shape->padfX[j], shape->padfY[j]);

          if (add)
            {
              float lon = shape->padfX[j] * deg2rad; 
              float lat = shape->padfY[j] * deg2rad;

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
    

      SHPDestroyObject (shape);


    }

  SHPClose (fp);

}

}
