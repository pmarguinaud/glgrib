#pragma once

#include "glGrib/Container.h"

namespace glGrib
{

// Fields of a netCDF file on a regular lat/lon grid : each horizontal slice of a variable is given
// as a GRIB2 message made in memory (32-bit IEEE values), so that the rest of glgrib does not know
// where it comes from. Selectors : the name of the variable, then level (value), time (position from
// 1, or date) and other dimensions (position from 1) : file.nc%t,level=500,time=2
Container * createContainerNetCDF (const std::string &);

}
