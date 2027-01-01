#include "glGrib/Scanning.h"
#include "glGrib/GeometryProjected.h"

#include <stdexcept>
#include <string>

namespace glGrib
{

Scanning::Scanning (codes_handle * h)
{
  if (h == nullptr)
    return;

  auto getLong = [h] (const char * key, long int def)
  {
    long int val = def;
    if ((! codes_is_defined (h, key)) || (codes_get_long (h, key, &val) != 0))
      val = def;
    return val;
  };

  const long int gridDefinitionTemplateNumber = getLong ("gridDefinitionTemplateNumber", -1);
  const bool latlon   = (gridDefinitionTemplateNumber == 0) || (gridDefinitionTemplateNumber == 1);
  const bool gaussian = (gridDefinitionTemplateNumber >= 40) && (gridDefinitionTemplateNumber <= 43);

  if (! (latlon || gaussian || GeometryProjected::handles (gridDefinitionTemplateNumber)))
    return;

  i_negative    = getLong ("iScansNegatively", 0) != 0;
  j_positive    = getLong ("jScansPositively", 0) != 0;
  j_consecutive = getLong ("jPointsAreConsecutive", 0) != 0;
  alternative   = getLong ("alternativeRowScanning", 0) != 0;

  // The latitudes of a lat/lon grid tell the direction of the rows, whatever the flag
  if (latlon)
    {
      double lat1 = 0.0, lat2 = 0.0;
      if ((codes_get_double (h, "latitudeOfFirstGridPointInDegrees", &lat1) == 0)
       && (codes_get_double (h, "latitudeOfLastGridPointInDegrees",  &lat2) == 0)
       && (lat1 != lat2))
        j_positive = lat1 < lat2;
    }

  if (isDefault ())
    return;

  size_t pl_len = 0;
  if (gaussian && (codes_get_size (h, "pl", &pl_len) == 0) && (pl_len > 0))
    {
      pl.resize (pl_len);
      if (codes_get_long_array (h, "pl", pl.data (), &pl_len) != 0)
        throw std::runtime_error ("Cannot read the number of points of each latitude (pl)");
      if (j_consecutive)
        throw std::runtime_error ("Unexpected jPointsAreConsecutive=1 on a reduced grid");
    }
  else
    {
      pl.assign (getLong ("Nj", 0), getLong ("Ni", 0));
    }
}

BufferPtr<float> Scanning::reorder (const BufferPtr<float> & val) const
{
  if (isDefault ())
    return val;

  const long int Nj = pl.size ();

  // First point of each row of the message
  std::vector<size_t> off (Nj + 1, 0);
  for (long int j = 0; j < Nj; j++)
    off[j+1] = off[j] + pl[j];

  if (off[Nj] != val->size ())
    throw std::runtime_error (std::string ("The message has ") + std::to_string (val->size ())
                            + " values, its grid has " + std::to_string (off[Nj]) + " points");

  BufferPtr<float> res = BufferPtr<float> (val->size ());

  // i and j are the ranks of the column and of the row in the message
#pragma omp parallel for
  for (long int j = 0; j < Nj; j++)
    {
      const long int Ni = pl[j];
      // The rows of the result are those of the message, or the same upside down
      const size_t row = j_positive ? off[Nj] - off[j+1] : off[j];
      for (long int i = 0; i < Ni; i++)
        {
          size_t k;
          if (j_consecutive) // Ni columns of Nj values; one out of two upwards when alternative
            k = i * Nj + (alternative && (i % 2) ? Nj - 1 - j : j);
          else
            k = off[j] + (alternative && (j % 2) ? Ni - 1 - i : i);
          res[row + (i_negative ? Ni - 1 - i : i)] = val[k];
        }
    }

  return res;
}

}
