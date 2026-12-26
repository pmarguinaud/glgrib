#include "glGrib/Rivers.h"

#include <iostream>

namespace glGrib
{

void Rivers::setup (const OptionsRivers & o)
{
  opts = o;

  if (! o.on)
    return;

  prepare ();

  if (opts.levels.size () == 0)
    {
      Lines::setup ();
      return;
    }

  if (isShapefile ())
    std::cerr << "Warning: --rivers.levels ignored for the shapefile " << opts.lines.path << std::endl;

  // WDBII classes of the rivers
  std::vector<unsigned int> mask, code;
  for (auto level : opts.levels)
    {
      mask.push_back (0x000000ff); code.push_back (level & 0xff);
    }

  Lines::setup (mask, code);
}

}
