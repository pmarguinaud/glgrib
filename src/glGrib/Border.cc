#include "glGrib/Border.h"

#include <iostream>

namespace glGrib
{

void Border::setup (const OptionsBorder & o)
{
  opts = o;

  if (! o.on)
    return;

  prepare ();

  std::vector<unsigned int> mask, code;

  if (opts.countries.on)
    {
      mask.push_back (0x000000ff); code.push_back (0x00000001);
    }
  if (opts.regions.on)
    {
      mask.push_back (0x000000ff); code.push_back (0x00000002);
    }
  if (opts.sea.on)
    {
      mask.push_back (0x000000ff); code.push_back (0x00000003);
    }

  if (isShapefile () && ((! opts.countries.on) || opts.regions.on || opts.sea.on))
    std::cerr << "Warning: --border.countries, regions and sea ignored for the shapefile " 
              << opts.lines.path << std::endl;

  Lines::setup (mask, code);
}

}
