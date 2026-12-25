#include "glGrib/Coast.h"

#include <iostream>

void glGrib::Coast::setup (const glGrib::OptionsCoast & o)
{
  opts = o;

  if (! o.on)
    return;

  if (isShapefile () && opts.lakes.on)
    std::cerr << "Warning: --coast.lakes.on ignored for the shapefile " << opts.lines.path << std::endl;

  if (opts.lakes.on)
    glGrib::Lines::setup ({0xff, 0xff, 0xff, 0xff}, {1, 2, 3, 4});
  else
    glGrib::Lines::setup ({0xff}, {1});
}
