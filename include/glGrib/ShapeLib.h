#pragma once


#include "glGrib/Options.h"

#include <vector>
#include <string>

namespace glGrib
{

namespace ShapeLib
{
// Read the lines (arcs) or the rings (polygons) of a shapefile; with lines = true, 
// the seams of the polygons (along 180 degrees and at the South Pole) are dropped
void read (const OptionsLines &, 
           std::vector<float> *, std::vector<unsigned int> *,
           const std::string &, bool lines = false);
};

}
