// Probe of the fixed line readers (GSHHG::read, ShapeLib::read), without OpenGL; used by check.sh
//   checkprobe gshhg PATH LEVEL latmin latmax lonmin lonmax
//   checkprobe shp   PATH LINES latmin latmax lonmin lonmax     (LINES : 1 line layer, 0 land layer)
//   checkprobe points PATH                                     writes a point shapefile and reads it
// Prints : points, indices, strips, doubled restarts, segments along 180 degrees, points at the South Pole

#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"
#include "glGrib/OpenGL.h"

#include <shapefil.h>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

int main (int argc, char * argv[])
{
  std::string mode = argv[1];
  glGrib::OptionsLines opts;
  opts.path = argv[2];
  std::vector<float> lonlat;
  std::vector<unsigned int> ind;

  try
    {
      if (mode == "points")
        {
          SHPHandle h = SHPCreate (argv[2], SHPT_POINT);
          for (int i = 0; i < 3; i++)
            {
              double x = 10.0 * i, y = 5.0 * i;
              SHPObject * o = SHPCreateSimpleObject (SHPT_POINT, 1, &x, &y, nullptr);
              SHPWriteObject (h, -1, o);
              SHPDestroyObject (o);
            }
          SHPClose (h);
          opts.path = std::string (argv[2]) + ".shp";
          glGrib::ShapeLib::read (opts, &lonlat, &ind, "", true);
        }
      else if (mode == "shpsel")
        {
          // Shapefile drawn as lines, with a selector (argv[3])
          glGrib::ShapeLib::read (opts, &lonlat, &ind, argv[3], true);
        }
      else
        {
          opts.latmin = std::atof (argv[4]); opts.latmax = std::atof (argv[5]);
          opts.lonmin = std::atof (argv[6]); opts.lonmax = std::atof (argv[7]);
          if (mode == "gshhg")
            glGrib::GSHHG::read (opts, &lonlat, &ind, {0xff}, {(unsigned int)std::atoi (argv[3])});
          else
            glGrib::ShapeLib::read (opts, &lonlat, &ind, "", std::atoi (argv[3]) != 0);
        }
    }
  catch (const std::exception & e)
    {
      std::cout << "error: " << e.what () << std::endl;
      return 0;
    }

  const unsigned int R = glGrib::OpenGL::restart;
  const float r2d = 180.0f / 3.14159265f;
  long nstrip = 0, ndouble = 0, nseg180 = 0, npole = 0;
  for (size_t i = 0; i < ind.size (); i++)
    {
      if (ind[i] == R)
        {
          if ((i == 0) || (ind[i-1] == R))
            ndouble++;
          continue;
        }
      if ((i == 0) || (ind[i-1] == R))
        nstrip++;
      else
        {
          float lon0 = lonlat[2*ind[i-1]] * r2d, lon1 = lonlat[2*ind[i]] * r2d;
          float lat0 = lonlat[2*ind[i-1]+1] * r2d, lat1 = lonlat[2*ind[i]+1] * r2d;
          // along the meridian : both ends on it, at different latitudes
          if ((std::abs (std::abs (lon0) - 180.0f) < 1e-4f) && (std::abs (std::abs (lon1) - 180.0f) < 1e-4f)
           && (std::abs (lat0 - lat1) > 1e-3f))
            nseg180++;
        }
      if (lonlat[2*ind[i]+1] * r2d < -89.999f)
        npole++;
    }

  std::cout << "points " << lonlat.size () / 2 << " indices " << ind.size () << " strips " << nstrip
            << " doubled-restarts " << ndouble << " seg180 " << nseg180 << " pole " << npole << std::endl;

  return 0;
}
