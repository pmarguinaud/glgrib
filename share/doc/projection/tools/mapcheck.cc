// Values computed by the C++ code of the projections, for mapcheck.py
//   mapcheck map  TYPE LAT1 LAT2 LONC                          : lon lat X Y on a grid (degrees, Earth radii)
//   mapcheck view TYPE LON LAT FOV ROLL LONC LAT1 LAT2 W H     : x y lon lat of points of a graticule, on the screen
// Standard error : number of points and largest error of the round trip (inverse, then direct projection)

#include "glGrib/Projection.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/View.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace glGrib;

static int checkMap (char ** a)
{
  const double lonc = atof (a[3]);
  ProjectionSet ps;
  ps.setType (Projection::typeFromString (a[0]));
  Projection * p = ps.current ();
  p->setParallels (atof (a[1]) * deg2rad, atof (a[2]) * deg2rad, false);

  int n = 0;
  double emax = 0.0;
  for (double lat = -85.0; lat <= 88.0; lat += 4.325)
    for (double dlon = -177.0; dlon < 178.0; dlon += 7.3)
      {
        const glm::vec3 xyz = lonlat2xyz (float ((dlon + lonc) * deg2rad), float (lat * deg2rad));
        const glm::vec2 m = p->map (xyz, lonc * deg2rad);
        glm::vec3 q (0.0f);
        // Counted as an error of 2 (the diameter) when there is no inverse
        const double e = p->unmap (m, lonc * deg2rad, &q) ? glm::length (xyz - q) : 2.0;
        emax = std::max (emax, e);
        n++;
        printf ("%.6f %.6f %.8f %.8f\n", dlon + lonc, lat, m.x, m.y);
      }
  fprintf (stderr, "%d %g\n", n, emax);
  return 0;
}

static int checkView (char ** a)
{
  const int width = atoi (a[8]), height = atoi (a[9]);
  const double lonc = atof (a[5]);

  OptionsView o;
  o.projection = a[0];
  o.lon = atof (a[1]); o.lat = atof (a[2]); o.fov = atof (a[3]); o.roll = atof (a[4]);
  o.meridian.on = true;  o.meridian.lon = lonc;
  o.parallels.on = true; o.parallels.lat1 = atof (a[6]); o.parallels.lat2 = atof (a[7]);

  View view;
  view.setup (o);
  view.setViewport (width, height);

  int n = 0;
  double emax = 0.0;
  for (int i = 5; i < width; i += 13)
    for (int j = 5; j < height; j += 13)
      {
        float lat, lon, x, y;
        if (! view.getLatLonFromScreenCoords (i, j, &lat, &lon))
          continue;
        if (std::abs (lat) > 89.9f)
          continue;
        view.getScreenCoordsFromLatLon (&x, &y, lat, lon);
        emax = std::max (emax, double (std::hypot (x - i, y - j)));
        n++;
      }
  fprintf (stderr, "%d %g\n", n, emax);

  // Points of the parallels and meridians at multiples of 10 degrees
  for (int lat = -80; lat <= 80; lat += 5)
    for (int k = -34; k <= 34; k++)
      {
        const int lon = std::lround (lonc) + 5 * k;
        if ((lat % 10) && (lon % 10))
          continue;
        float x, y;
        view.getScreenCoordsFromLatLon (&x, &y, lat, lon);
        printf ("%g %g %d %d\n", x, y, lon, lat);
      }
  return 0;
}

int main (int argc, char * argv[])
{
  const std::string mode = argc > 1 ? argv[1] : "";
  if ((mode == "map") && (argc == 6))
    return checkMap (argv + 2);
  if ((mode == "view") && (argc == 12))
    return checkView (argv + 2);
  fprintf (stderr, "Usage : see mapcheck.cc\n");
  return 1;
}
