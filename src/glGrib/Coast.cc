#include "glGrib/Coast.h"
#include "glGrib/Resolve.h"

#include <iostream>
#include <fstream>
#include <regex>

void glGrib::Coast::setup (const glGrib::OptionsCoast & o)
{
  opts = o;

  if (! o.on)
    return;

  prepare ();

  if (isShapefile () && opts.lakes.on)
    std::cerr << "Warning: --coast.lakes.on ignored for the shapefile " << opts.lines.path << std::endl;

  // Antarctica : GSHHG level 5 (ice front) or 6 (grounding line)
  unsigned int ant = opts.antarctica == "ice_front" ? 5 : opts.antarctica == "grounding_line" ? 6 : 0;

  std::vector<unsigned int> mask, code;
  for (unsigned int l = 1; l <= (opts.lakes.on ? 4u : 1u); l++)
    {
      mask.push_back (0xff);
      code.push_back (l);
    }

  std::vector<std::string> extra;

  if (ant > 0)
    {
      if (isShapefile ())
        {
          // GSHHS_x_L1.shp : Antarctica is in GSHHS_x_L5.shp or GSHHS_x_L6.shp
          static const std::regex re ("^(.*GSHHS_[a-z]_L)1(\\.shp)$");
          std::smatch m;
          if (std::regex_match (getReadOptions ().path, m, re))
            {
              std::string path = m[1].str () + std::to_string (ant) + m[2].str ();
              if (std::ifstream (glGrib::Resolve (path)))
                extra.push_back (path);
              else
                std::cerr << "Warning: no Antarctica for the shapefile " << opts.lines.path 
                          << " (" << path << " not found)" << std::endl;
            }
        }
      else
        {
          mask.push_back (0xff);
          code.push_back (ant);
        }
    }

  glGrib::Lines::setup (mask, code, extra);
}
