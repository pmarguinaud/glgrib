#include "glGrib/Grok.h"

extern "C"
{
#include "LFI/grok.h"
}

#include <cstring>
#include <fstream>
#include <vector>
#include <sys/stat.h>

namespace glGrib
{

namespace
{

bool isFile (const std::string & file)
{
  struct stat st;
  return (stat (file.c_str (), &st) == 0) && S_ISREG (st.st_mode);
}

}

void splitFieldRef (const std::string & f, std::string * file, std::string * ext)
{
  size_t k = f.find_last_of ('%');

  *file = f;
  *ext = "";

  if (k == std::string::npos)
    return;

  // The whole reference is a file, and the part before % is not
  if (isFile (f) && (! isFile (f.substr (0, k))))
    return;

  *ext = f.substr (k+1);
  *file = f.substr (0, k); 
}

bool isNetCDF (const std::string & file)
{
  std::ifstream fh (file, std::ios::in | std::ios::binary);
  char head[8] = "";
  fh.read (head, sizeof (head));
  if (fh.gcount () < 8)
    return false;
  return ((strncmp (head, "CDF", 3) == 0) && ((head[3] == 1) || (head[3] == 2) || (head[3] == 5)))
      || (memcmp (head, "\211HDF\r\n\032\n", 8) == 0);
}

grok_t Grok (const std::string & f)
{
  std::string file, ext;

  splitFieldRef (f, &file, &ext);

  std::ifstream fh (file, std::ios::in | std::ios::binary);
  
  if (! fh.is_open ())
    return grok_t::MISSING;

  switch (lfi_grok (file.c_str (), file.length ()))
    {
      case LFI_UNKN:
        break;
      case LFI_NONE:
        return grok_t::MISSING;
      default:
        return ext.length () > 0 ? grok_t::LFI_EXT : grok_t::LFI;
    }

  if (isNetCDF (file))
    return ext.length () > 0 ? grok_t::NETCDF_EXT : grok_t::NETCDF;

  // GRIB, possibly after a header (WMO bulletin, ...), as ecCodes reads it :
  // look for GRIB followed by an edition number in the first kilobytes
  std::vector<char> head (4096, 0);

  fh.read (head.data (), head.size ());
  const size_t len = fh.gcount ();

  for (size_t i = 0; i + 8 <= len; i++)
    if ((strncmp (&head[i], "GRIB", 4) == 0) && (head[i+7] >= 1) && (head[i+7] <= 3))
      return ext.length () > 0 ? grok_t::GRIB_EXT : grok_t::GRIB;
    
  return grok_t::UNKNOWN;
}

}
