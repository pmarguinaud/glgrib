// Probe of the fixed line readers (GSHHG::read, ShapeLib::read), without OpenGL; used by check.sh
//   checkprobe gshhg PATH LEVEL latmin latmax lonmin lonmax
//   checkprobe shp   PATH LINES latmin latmax lonmin lonmax     (LINES : 1 line layer, 0 land layer)
//   checkprobe points PATH                                     writes a point shapefile and reads it
//   checkprobe arc PATH lon0 lat0 lon1 lat1 latmin latmax lonmin lonmax
//                                                              writes a one-segment line shapefile, reads it
//                                                              with the box and prints the points (degrees)
// Prints : points, indices, strips, doubled restarts, segments along 180 degrees, points at the South Pole,
//   points outside the box, points on its edge, longest segment (degrees, short way)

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
  float latmin = -90.0f, latmax = 90.0f, lonmin = 0.0f, lonmax = 0.0f;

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
      else if (mode == "arc")
        {
          SHPHandle h = SHPCreate (argv[2], SHPT_ARC);
          double x[2] = {std::atof (argv[3]), std::atof (argv[5])};
          double y[2] = {std::atof (argv[4]), std::atof (argv[6])};
          SHPObject * o = SHPCreateSimpleObject (SHPT_ARC, 2, x, y, nullptr);
          SHPWriteObject (h, -1, o);
          SHPDestroyObject (o);
          SHPClose (h);
          opts.path = std::string (argv[2]) + ".shp";
          opts.latmin = std::atof (argv[7]); opts.latmax = std::atof (argv[8]);
          opts.lonmin = std::atof (argv[9]); opts.lonmax = std::atof (argv[10]);
          glGrib::ShapeLib::read (opts, &lonlat, &ind, "", true);
          const float r2d = 180.0f / 3.14159265f;
          for (size_t i = 0; i < ind.size (); i++)
            if (ind[i] == glGrib::OpenGL::restart)
              std::cout << "| ";
            else
              std::cout << std::round (lonlat[2*ind[i]] * r2d * 1000.0f) / 1000.0f << ","
                        << std::round (lonlat[2*ind[i]+1] * r2d * 1000.0f) / 1000.0f << " ";
          std::cout << std::endl;
          return 0;
        }
      else if (mode == "shpsel")
        {
          // Shapefile drawn as lines, with a selector (argv[3])
          glGrib::ShapeLib::read (opts, &lonlat, &ind, argv[3], true);
        }
      else
        {
          opts.latmin = latmin = std::atof (argv[4]); opts.latmax = latmax = std::atof (argv[5]);
          opts.lonmin = lonmin = std::atof (argv[6]); opts.lonmax = lonmax = std::atof (argv[7]);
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
  long nstrip = 0, ndouble = 0, nseg180 = 0, npole = 0, nout = 0, nedge = 0;
  float maxseg = 0.0f;
  // Longitude relative to lonmin, in [0, 360[
  auto rel = [lonmin] (float lon) { float d = std::fmod (lon - lonmin, 360.0f); return d < 0.0f ? d + 360.0f : d; };
  float width = rel (lonmax);
  bool alllon = (lonmin == lonmax) || (lonmax - lonmin >= 360.0f);
  const float eps = 1e-3f;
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
          float dlon = std::abs (std::fmod (lon1 - lon0 + 540.0f, 360.0f) - 180.0f);
          maxseg = std::max (maxseg, dlon + std::abs (lat1 - lat0));
          if ((std::abs (std::abs (lon0) - 180.0f) < 1e-4f) && (std::abs (std::abs (lon1) - 180.0f) < 1e-4f)
           && (std::abs (lat0 - lat1) > 1e-3f))
            nseg180++;
        }
      if (lonlat[2*ind[i]+1] * r2d < -89.999f)
        npole++;
      float lon = lonlat[2*ind[i]] * r2d, lat = lonlat[2*ind[i]+1] * r2d, d = rel (lon);
      if ((lat < latmin - eps) || (lat > latmax + eps)
       || ((! alllon) && (d > width + eps) && (d < 360.0f - eps)))
        nout++;
      else if ((std::abs (lat - latmin) < eps) || (std::abs (lat - latmax) < eps)
            || ((! alllon) && ((d < eps) || (d > 360.0f - eps) || (std::abs (d - width) < eps))))
        nedge++;
    }

  std::cout << "points " << lonlat.size () / 2 << " indices " << ind.size () << " strips " << nstrip
            << " doubled-restarts " << ndouble << " seg180 " << nseg180 << " pole " << npole
            << " outside " << nout << " edge " << nedge << " maxseg " << maxseg << std::endl;

  return 0;
}
