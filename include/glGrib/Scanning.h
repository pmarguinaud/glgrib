#pragma once

#include <vector>
#include <eccodes.h>

#include "glGrib/Buffer.h"

namespace glGrib
{

// Order of the values of a GRIB message on a lat/lon, a Gaussian or a projected grid. The geometries number
// their points row by row, from north to south, each row from west to east : the loader puts the
// values in this order when the message has another one.

class Scanning
{
public:
  explicit Scanning (codes_handle *);
  // Rows from south to north
  bool northward () const { return j_positive; }
  // Rows from east to west
  bool westward () const { return i_negative; }
  // Values already in the order of the geometry, or a grid which is not handled here
  bool isDefault () const 
  { 
    return ! (i_negative || j_positive || j_consecutive || alternative); 
  }
  // Values in the order of the geometry; throws when the number of values is not the size of the grid
  BufferPtr<float> reorder (const BufferPtr<float> &) const;
private:
  bool i_negative = false, j_positive = false, j_consecutive = false, alternative = false;
  std::vector<long int> pl; // Number of points of each row, in the order of the message
};

}
