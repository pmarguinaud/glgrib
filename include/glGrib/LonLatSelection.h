#pragma once

#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Trigonometry.h"

#include <cmath>
#include <vector>
#include <algorithm>

namespace glGrib
{

// The box lonmin, lonmax, latmin, latmax of line layers (degrees) : each
// bound applies on its own; lonmin = lonmax means all longitudes; the box
// goes east from lonmin to lonmax, so that lonmin > lonmax crosses 180
class LonLatSelection
{
public:
  explicit LonLatSelection (const OptionsLines & opts)
    : latmin (opts.latmin), latmax (opts.latmax), lonmin (opts.lonmin)
  {
    width = opts.lonmax - opts.lonmin;
    if (width < 0.0f)
      width = std::fmod (width, 360.0f) + 360.0f;
    alllon = (opts.lonmin == opts.lonmax) || (width >= 360.0f);
    on = (latmin > -90.0f) || (latmax < 90.0f) || (! alllon);
  }
  bool isOn () const
  {
    return on;
  }
  bool contains (float lon, float lat) const
  {
    if ((lat < latmin) || (lat > latmax))
      return false;
    if (alllon)
      return true;
    float d = std::fmod (lon - lonmin, 360.0f);
    if (d < 0.0f)
      d += 360.0f;
    return d <= width;
  }
  // May a point of longitude in [west, east] and latitude in [south, north]
  // (degrees, west <= east, any longitudes) be in the box ? The bounds are
  // widened by margin; used to skip records at read time
  bool overlaps (double west, double east, double south, double north, double margin = 0.0) const
  {
    if (! on)
      return true;
    if ((north + margin < latmin) || (south - margin > latmax))
      return false;
    if (alllon)
      return true;
    const double len = east - west + 2.0 * margin;
    if (len >= 360.0)
      return true;
    double d = std::fmod (west - margin - lonmin, 360.0);
    if (d < 0.0)
      d += 360.0;
    return (d <= width) || (d + len >= 360.0);
  }
  // Parts of the segment from (lon0, lat0) to (lon1, lat1) (degrees) inside the box,
  // as intervals [t[k][0], t[k][1]] of the parameter t in [0, 1], in increasing order;
  // the segment goes the short way (dlon in [-180, 180]), lon and lat linear in t.
  // Returns the number of intervals (at most 3)
  int clip (double lon0, double lat0, double dlon, double lat1, double t[3][2]) const
  {
    double ta = 0.0, tb = 1.0;
    clip1 (lat0, lat1 - lat0, latmin, latmax, &ta, &tb);
    if (ta > tb)
      return 0;
    if (alllon)
      {
        t[0][0] = ta; t[0][1] = tb;
        return 1;
      }
    double d0 = std::fmod (lon0 - lonmin, 360.0);
    if (d0 < 0.0)
      d0 += 360.0;
    int n = 0;
    for (int k = -1; k <= 1; k++)
      {
        double a = ta, b = tb;
        clip1 (d0, dlon, 360.0 * k, 360.0 * k + width, &a, &b);
        if (a <= b)
          {
            t[n][0] = a; t[n][1] = b;
            n++;
          }
      }
    if (dlon < 0.0)
      std::reverse (t, t + n);
    return n;
  }
private:
  // Restrict [*ta, *tb] to x0 + t * dx in [xmin, xmax]
  static void clip1 (double x0, double dx, double xmin, double xmax, double * ta, double * tb)
  {
    if (dx == 0.0)
      {
        if ((x0 < xmin) || (x0 > xmax))
          *ta = 2.0;
        return;
      }
    double t0 = (xmin - x0) / dx, t1 = (xmax - x0) / dx;
    if (t0 > t1)
      std::swap (t0, t1);
    *ta = std::max (*ta, t0);
    *tb = std::min (*tb, t1);
  }
  float latmin, latmax, lonmin, width;
  bool alllon, on;
};

// Line strips of a reader, cut at the edge of the box : a segment that crosses
// the edge ends (or starts) at the crossing point
class LonLatStrips
{
public:
  LonLatStrips (const OptionsLines & opts, std::vector<float> * _lonlat, std::vector<unsigned int> * _ind)
    : box (opts), lonlat (_lonlat), ind (_ind), ip (_lonlat->size () / 2)
  {
  }
  // End the current strip
  void restart ()
  {
    cut ();
    prev = false;
  }
  // Next point of the strip : degrees, and radians for the original point
  void add (double lon, double lat, float lonr, float latr)
  {
    if (! box.isOn ())
      {
        emit (lonr, latr);
      }
    else if (! prev)
      {
        pen = box.contains (lon, lat);
        if (pen)
          emit (lonr, latr);
        else
          cut ();
      }
    else
      {
        double dlon = std::fmod (lon - lon0, 360.0);
        if (dlon > 180.0)
          dlon -= 360.0;
        else if (dlon < -180.0)
          dlon += 360.0;
        double t[3][2];
        int n = box.clip (lon0, lat0, dlon, lat, t);
        bool end = false;
        for (int k = 0; k < n; k++)
          {
            if (t[k][1] <= t[k][0])
              continue;
            if (! (pen && (t[k][0] == 0.0)))
              {
                cut ();
                at (t[k][0], dlon, lat, lonr, latr);
              }
            at (t[k][1], dlon, lat, lonr, latr);
            pen = true;
            end = t[k][1] == 1.0;
          }
        if (! end)
          {
            pen = false;
            cut ();
          }
      }
    lon0 = lon; lat0 = lat; lonr0 = lonr; latr0 = latr;
    prev = true;
  }
private:
  void cut ()
  {
    int n = ind->size ();
    if ((n > 0) && ((*ind)[n-1] != OpenGL::restart))
      ind->push_back (OpenGL::restart);
  }
  void emit (float lonr, float latr)
  {
    lonlat->push_back (lonr);
    lonlat->push_back (latr);
    ind->push_back (ip++);
  }
  // Point of parameter t of the segment from the previous point
  void at (double t, double dlon, double lat, float lonr, float latr)
  {
    if (t == 0.0)
      return emit (lonr0, latr0);
    if (t == 1.0)
      return emit (lonr, latr);
    double x = lon0 + t * dlon;
    if (x > 360.0)
      x -= 360.0;
    else if (x < -180.0)
      x += 360.0;
    emit (deg2rad * x, deg2rad * (lat0 + t * (lat - lat0)));
  }
  const LonLatSelection box;
  std::vector<float> * lonlat;
  std::vector<unsigned int> * ind;
  int ip;
  bool prev = false, pen = false;
  double lon0 = 0.0, lat0 = 0.0;
  float lonr0 = 0.0f, latr0 = 0.0f;
};

}
