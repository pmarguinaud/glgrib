#pragma once

#include "glGrib/Options.h"
#include <string>
#include <iostream>
#include <vector>

namespace glGrib
{

class FieldMetadata
{
public:
  std::string CLNOMA = ""; // FA name
  std::string shortName;
  float valmis, valmin, valmax; // Field min/max, missing values;
  long int discipline = 255, parameterCategory = 255, parameterNumber = 255; // GRIB2 metadata
  OptionDate base, term;
  long int indicatorOfUnitOfTimeRange = 255;
  long int forecastTime = 0;
  double forecastTerm = 0;
  long int uvRelativeToGrid = 1; // Wind components relative to the grid (1) or to the Earth (0)
  std::string typeOfLevel = ""; // GRIB key typeOfLevel (isobaricInhPa, heightAboveGround, ...)
  double level = 0;              // GRIB key level, in the unit of typeOfLevel
  std::string units = "";        // GRIB key units
  std::vector<double> pv;        // GRIB key pv : coefficients A (Pa), then B of the half levels (hybrid levels)
  const std::string & getName () const 
  {
    if (name == "") 
      {
        if (CLNOMA != "") 
          name = CLNOMA; 
        else if (shortName != "")
          name = shortName;
        else
          {
            char tmp[64];
            sprintf (tmp, "%3ld/%3ld/%3ld", discipline, parameterCategory, parameterNumber);
            name = std::string (tmp);
          }
      } 
    return name; 
  }
private:
  mutable std::string name;
};


// Factor converting a height field to metres : geopotential / g, metres otherwise (GP11)
inline float heightToMetre (const FieldMetadata & meta)
{
  if ((meta.units == "m**2 s**-2") || (meta.CLNOMA.find ("GEOPOTENTIEL") != std::string::npos))
    return 1.0f / 9.80665f;
  return 1.0f;
}

// A height above sea level : metres (m, gpm) or geopotential
inline bool isHeightAboveSeaLevel (const FieldMetadata & meta)
{
  return (meta.units == "m") || (meta.units == "gpm") || (heightToMetre (meta) != 1.0f);
}

// Q9 : value of a height field drawn at radius 1 : sea level (0) for a height in metres
// or geopotential, the minimum of the field otherwise (heights scaled from their minimum)
inline float heightBase (const FieldMetadata & meta)
{
  return isHeightAboveSeaLevel (meta) ? 0.0f : meta.valmin;
}

// Q10 : a height field neither in metres nor geopotential is taken as metres above its
// minimum (Q9), with a warning; called once per height field loaded
inline void warnHeightUnits (const FieldMetadata & meta)
{
  if (isHeightAboveSeaLevel (meta))
    return;
  std::cerr << "Warning: height field " << meta.getName () << " in units '" << meta.units 
            << "', scaled from its minimum" << std::endl;
}

}
