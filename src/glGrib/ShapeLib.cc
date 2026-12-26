#include "glGrib/ShapeLib.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/DBase.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"
#include "glGrib/OpenGL.h"
#include "glGrib/LonLatSelection.h"

#include <cmath>
#include <shapefil.h>

#include <stdexcept>


namespace glGrib
{

void ShapeLib::read 
  (const OptionsLines & opts, std::vector<float> * lonlat,
   std::vector<unsigned int> * ind, const std::string & selector, bool lines)
{
  std::string path = Resolve (opts.path);
  if (path.length () > 4)
    path = path.substr (0, path.length () - 4);

  SHPHandle fp = SHPOpen (path.c_str (), "r");

  if (fp == nullptr)
    throw std::runtime_error (std::string ("Cannot open Shapefile data : ") + opts.path);

  double minb[4], maxb[4];
  int ntype, nentities;
  SHPGetInfo (fp, &nentities, &ntype, minb, maxb);

  switch (ntype)
    {
      case SHPT_ARC: case SHPT_ARCZ: case SHPT_ARCM:
      case SHPT_POLYGON: case SHPT_POLYGONZ: case SHPT_POLYGONM:
        break;
      default:
        SHPClose (fp);
        throw std::runtime_error (std::string ("Shapefile ") + opts.path + " holds " 
                                + SHPTypeName (ntype) + " shapes, not lines or polygons");
    }

  std::vector<int> list;

  try
    {
      if (selector != "")
        {
          // No cache: the attributes are read into a temporary in-memory table
          SQLite db (":memory:", true);
          DBase d;
          d.toSQLite (path, db);

          std::string sql = "SELECT rowid FROM dbase WHERE " + selector + ";";
     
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
    }
  catch (const std::exception & e)
    {
      SHPClose (fp);
      throw std::runtime_error (std::string ("Shapefile ") + opts.path + " : " + e.what ());
    }

  // Seams of the polygons drawn as lines : points at the South Pole, segments along 180 degrees
  auto onPole = [] (double lat) { return lat <= -90.0 + 1e-6; };
  auto onDateLine = [] (double lon) { return std::abs (std::abs (lon) - 180.0) < 1e-5; };

  LonLatStrips strips (opts, lonlat, ind);

  for (size_t k = 0; k < list.size (); k++)
    {
      int i = list[k];

      if ((i < 0) || (i >= nentities))
        continue;

      SHPObject * shape = SHPReadObject (fp, i);

      if (shape == nullptr)
        {
          SHPClose (fp);
          throw std::runtime_error (std::string ("Cannot read record Shapefile data : ") + opts.path);
        }
      
      // Each record starts a new strip
      strips.restart ();

      for (int j = 0, ipart = 0; j < shape->nVertices; j++)
        {
          if ((ipart < shape->nParts) && (shape->panPartStart[ipart] == j))
            {
              ipart++;
              strips.restart ();
            }

          const double lon = shape->padfX[j], lat = shape->padfY[j];

          // A point at the South Pole is dropped, a segment along 180 degrees is not drawn
          if (lines && onPole (lat))
            {
              strips.restart ();
              continue;
            }
          if (lines && (j > 0) && onDateLine (lon) && onDateLine (shape->padfX[j-1]))
            strips.restart ();

          strips.add (lon, lat, lon * deg2rad, lat * deg2rad);
        }
    
      SHPDestroyObject (shape);

    }

  SHPClose (fp);

}

}
