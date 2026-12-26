#pragma once

#include "glGrib/Options.h"
#include <string>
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
  std::string units = "";        // GRIB key units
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


}
