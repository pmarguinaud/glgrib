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
  float valmis = 0.0f, valmin = 0.0f, valmax = 0.0f; // Field min/max, missing values;
  long int discipline = 255, parameterCategory = 255, parameterNumber = 255; // GRIB2 metadata
  long int paramId = 0; // ecCodes paramId, GRIB1 and GRIB2 (0 : unknown)
  OptionDate base, term;
  long int uvRelativeToGrid = 1; // Wind components relative to the grid (1) or to the Earth (0)
  std::string typeOfLevel = ""; // GRIB key typeOfLevel (isobaricInhPa, heightAboveGround, ...)
  double level = 0;              // GRIB key level, in the unit of typeOfLevel
  std::string units = "";        // GRIB key units, or units of the options (units.name)
  std::string fileUnits = "";    // GRIB key units
  double unitsScale = 1.0, unitsOffset = 0.0; // Conversion of the values : file * scale + offset
  double period = 0.0;           // Length in hours of an accumulation, a mean, a maximum ... (0 : instantaneous)
  double step = 0.0;             // Hours since the reference time (end of the interval)
  std::vector<double> pv;        // GRIB key pv : coefficients A (Pa), then B of the half levels (hybrid levels)
  // Computed at each call : a cached name would be carried along by copies
  const std::string getName () const 
  {
    if (CLNOMA != "") 
      return CLNOMA; 
    if (shortName != "")
      return shortName;
    char tmp[64];
    snprintf (tmp, sizeof (tmp), "%3ld/%3ld/%3ld", discipline, parameterCategory, parameterNumber);
    return std::string (tmp);
  }
};


// Geopotential in the file
inline bool isGeopotential (const FieldMetadata & meta)
{
  return (meta.fileUnits == "m**2 s**-2") || (meta.CLNOMA.find ("GEOPOTENTIEL") != std::string::npos);
}

// Factor converting a height field to metres : geopotential / g, metres otherwise (GP11) ; the
// conversion of the units of the field (units.name) is undone
inline float heightToMetre (const FieldMetadata & meta)
{
  const float f = isGeopotential (meta) ? 1.0f / 9.80665f : 1.0f;
  return meta.unitsScale == 1.0 ? f : static_cast<float> (f / meta.unitsScale);
}

// A height above sea level : metres (m, gpm) or geopotential
inline bool isHeightAboveSeaLevel (const FieldMetadata & meta)
{
  return (meta.fileUnits == "m") || (meta.fileUnits == "gpm") || isGeopotential (meta);
}

// Q9 : value of a height field drawn at radius 1 : sea level (0) for a height in metres
// or geopotential, the minimum of the field otherwise (heights scaled from their minimum)
inline float heightBase (const FieldMetadata & meta)
{
  return isHeightAboveSeaLevel (meta) ? static_cast<float> (meta.unitsOffset) : meta.valmin;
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
