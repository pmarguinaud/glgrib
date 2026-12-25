#pragma once

#include "glGrib/Options.h"

#include <cmath>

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
private:
  float latmin, latmax, lonmin, width;
  bool alllon, on;
};

}
