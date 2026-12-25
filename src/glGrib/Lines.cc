#include "glGrib/Lines.h"
#include "glGrib/Program.h"
#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"

#include <iostream>

namespace glGrib
{

bool Lines::isShapefile () const
{
  const OptionsLines & opts = getLinesOptions ();
  const std::string & p = opts.path;
  // A .shp file is a shapefile whatever the format
  if ((p.length () > 4) && (p.substr (p.length () - 4) == ".shp"))
    return true;
  return opts.format == "shapeline";
}

void Lines::setup (const std::vector<unsigned int> & mask, 
                   const std::vector<unsigned int> & code)
{
  const OptionsLines & opts = getLinesOptions ();

  std::vector <float> lonlat;
  std::vector <unsigned int> ind;

  if (isShapefile ())
    {
      ShapeLib::read (opts, &lonlat, &ind, opts.selector, true);
    }
  else
    {
      if (opts.selector != "")
        std::cerr << "Warning: selector ignored for the GSHHG file " << opts.path << std::endl;
      GSHHG::read (opts, &lonlat, &ind, mask, code);
    }

  LineStrips::setup (lonlat, ind);

  setReady ();
}

void Lines::render (const View & view, const OptionsLight & light) const
{
  const OptionsLines & opts = getLinesOptions ();
  Program * program = Program::load ("MONO");
  program->use ();
  view.setMVP (program);
  program->set ("color0", opts.color);
  program->set ("scale", opts.scale);

  LineStrips::render (view, light);

  view.delMVP (program);

}

}
