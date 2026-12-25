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
  const LonLatSelection box (opts);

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

  auto restart = [ind] 
  { 
    int n = ind->size (); 
    if ((n > 0) && ((*ind)[n-1] != OpenGL::restart))
      ind->push_back (OpenGL::restart);
  };

  // Seams of the polygons drawn as lines : points at the South Pole, segments along 180 degrees
  auto onPole = [] (double lat) { return lat <= -90.0 + 1e-6; };
  auto onDateLine = [] (double lon) { return std::abs (std::abs (lon) - 180.0) < 1e-5; };

  int ip = lonlat->size () / 2;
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
      restart ();

      for (int j = 0, ipart = 0; j < shape->nVertices; j++)
        {
          if ((ipart < shape->nParts) && (shape->panPartStart[ipart] == j))
            {
              ipart++;
              restart ();
            }

          const double lon = shape->padfX[j], lat = shape->padfY[j];

          bool add = (! box.isOn ()) || box.contains (lon, lat);

          if (lines && add)
            {
              if (onPole (lat))
                add = false;
              else if ((j > 0) && onDateLine (lon) && onDateLine (shape->padfX[j-1]))
                restart ();
            }

          if (add)
            {
              lonlat->push_back (lon * deg2rad);
              lonlat->push_back (lat * deg2rad);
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
