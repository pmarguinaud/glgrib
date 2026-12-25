#pragma once

#include "glGrib/Options.h"

namespace glGrib
{

// The domain lonmin, lonmax, latmin, latmax (degrees) of a line layer : a point
// is kept if latmin <= lat <= latmax and lonmin <= lon + k * 360 <= lonmax for
// some k in {-1, 0, 1}; the domain is on if any of the four bounds is not 0
class LonLatDomain
{
public:
  explicit LonLatDomain (const OptionsLines & opts)
    : lonmin (opts.lonmin), lonmax (opts.lonmax),
      latmin (opts.latmin), latmax (opts.latmax)
  {
    on = (lonmin != 0.0f) || (lonmax != 0.0f) || (latmin != 0.0f) || (latmax != 0.0f);
  }
  bool isOn () const
  {
    return on;
  }
  bool contains (float lon, float lat) const
  {
    if (! on)
      return true;
    if ((lat < latmin) || (lat > latmax))
      return false;
    for (int k = -1; k <= 1; k++)
      if ((lonmin <= lon + k * 360.0f) && (lon + k * 360.0f <= lonmax))
        return true;
    return false;
  }
  // May a point of longitude in [west, east] and latitude in [south, north]
  // (degrees, west <= east) be kept ? The bounds are widened by margin
  bool overlaps (double west, double east, double south, double north, double margin = 0.0) const
  {
    if (! on)
      return true;
    if ((north + margin < latmin) || (south - margin > latmax))
      return false;
    for (int k = -1; k <= 1; k++)
      if ((west - margin + k * 360.0 <= lonmax) && (lonmin <= east + margin + k * 360.0))
        return true;
    return false;
  }
private:
  float lonmin, lonmax, latmin, latmax;
  bool on;
};

}
