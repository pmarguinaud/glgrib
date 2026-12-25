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
                   const std::vector<unsigned int> & code,
                   const std::vector<std::string> & extra)
{
  const OptionsLines & opts = getLinesOptions ();

  std::vector <float> lonlat;
  std::vector <unsigned int> ind;

  if (isShapefile ())
    {
      ShapeLib::read (opts, &lonlat, &ind, opts.selector, true);
      for (const auto & path : extra)
        {
          OptionsLines o = opts;
          o.path = path;
          ShapeLib::read (o, &lonlat, &ind, "", true);
        }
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

  // Globe : the far hemisphere is hidden as the sphere would hide it
  const bool far = ! view.isPlane ();
  program->set ("far_hide", far);
  if (far)
    {
      program->set ("far_plane", view.getFarSidePlane ());
      glEnable (GL_CLIP_DISTANCE0);
    }

  LineStrips::render (view, light);

  if (far)
    glDisable (GL_CLIP_DISTANCE0);

  view.delMVP (program);

}

}
