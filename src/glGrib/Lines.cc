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

  // Options of the readers : the domain of the fields, unless bounds are given
  OptionsLines ropts = opts;
  if (fitsFieldBox ())
    fieldbox.apply (&ropts, opts.fit.margin);

  if (isShapefile ())
    {
      ShapeLib::read (ropts, &lonlat, &ind, opts.selector, true);
      for (const auto & path : extra)
        {
          OptionsLines o = ropts;
          o.path = path;
          ShapeLib::read (o, &lonlat, &ind, "", true);
        }
    }
  else
    {
      if (opts.selector != "")
        std::cerr << "Warning: selector ignored for the GSHHG file " << opts.path << std::endl;
      GSHHG::read (ropts, &lonlat, &ind, mask, code);
    }

  LineStrips::style_t style;
  style.width = opts.width;
  style.pattern = opts.dash.patterns;
  style.length = opts.dash.length;

  LineStrips::setup (lonlat, ind, style);

  setReady ();
}

void Lines::render (const View & view, const OptionsLight & light) const
{
  const OptionsLines & opts = getLinesOptions ();
  // Thin lines : MONO; wide or dashed lines : the program of the contours
  Program * program = Program::load (getProgramName ());
  program->use ();
  view.setMVP (program);
  program->set ("color0", opts.color);
  program->set ("scale", opts.scale);
  program->set ("scale0", opts.scale);
  program->set ("height_scale", 0.0f);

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
    {
      glDisable (GL_CLIP_DISTANCE0);
      // The contour program is shared with the fields
      program->set ("far_hide", false);
    }

  view.delMVP (program);

}

}
