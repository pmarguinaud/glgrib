#pragma once

#include <string>

namespace glGrib
{

enum class grok_t
{
  UNKNOWN=0,
  LFI=1,
  GRIB=2,
  LFI_EXT=3,
  GRIB_EXT=4,
  MISSING=5,   // The file cannot be opened
  NETCDF=6,
  NETCDF_EXT=7
};

grok_t Grok (const std::string &); 

// A netCDF file, classic or HDF5
bool isNetCDF (const std::string &);

// Split a field reference FILE%EXT at its last %; a % that belongs to the name
// of an existing file (directory 50%/, ...) is not split
void splitFieldRef (const std::string &, std::string *, std::string *);

}
