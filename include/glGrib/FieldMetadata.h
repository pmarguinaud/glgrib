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
  float valmis, valmin, valmax; // Field min/max, missing values;
  long int discipline = 255, parameterCategory = 255, parameterNumber = 255; // GRIB2 metadata
  long int paramId = 0; // ecCodes paramId, GRIB1 and GRIB2 (0 : unknown)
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


}
