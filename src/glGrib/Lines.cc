#include "glGrib/Lines.h"
#include "glGrib/Program.h"
#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"

#include "glGrib/Resolve.h"

#include <iostream>
#include <fstream>
#include <regex>
#include <chrono>
#include <cstdlib>
#include <cstdio>

namespace glGrib
{

std::string Lines::pathOfResolution (const std::string & path, char r)
{
  static const std::regex re ("^(.*(gshhs|wdb_borders|wdb_rivers|GSHHS)_)[clihf](\\.b|_L[1-6]\\.shp)$");
  std::smatch m;
  if (std::regex_match (path, m, re))
    return m[1].str () + r + m[3].str ();
  // Départements (NP14 C) : the original file is the full resolution, the simplified 
  // copies have a letter (departements-20180101_h.shp, departements-20180101_i.shp)
  static const std::regex dep ("^(.*departements-[0-9]+)(_[clihf])?\\.shp$");
  if (std::regex_match (path, m, dep))
    return m[1].str () + (r == 'f' ? std::string () : std::string ("_") + r) + ".shp";
  return "";
}

void Lines::prepare ()
{
  const OptionsLines & opts = getLinesOptions ();

  ropts = opts;

  // Resolution : a letter, or the letter chosen by auto
  std::string res = opts.resolution;
  if (res == "auto")
    res = autostate.resolution;

  if ((opts.resolution != "path") && (pathOfResolution (opts.path, 'c') == ""))
    {
      std::cerr << "Warning: resolution " << opts.resolution << " ignored for the file " 
                << opts.path << " (no resolution letter in its name)" << std::endl;
    }
  else if (res.length () == 1)
    {
      std::string path = pathOfResolution (opts.path, res[0]);
      if (opts.resolution != "auto")
        {
          ropts.path = path;
        }
      else
        {
          // auto : the nearest resolution whose file exists, finer first 
          // (GSHHS_l_L1.shp and GSHHS_f_Ln.shp do not exist)
          static const std::string order = "clihf";
          const int k = order.find (res[0]);
          ropts.path = opts.path;
          bool found = false;
          for (int d = 0; (d < 5) && (! found); d++)
            for (int kk : {k + d, k - d})
              {
                if (found || (kk < 0) || (kk >= 5) || ((d == 0) && (kk != k)))
                  continue;
                std::string p = pathOfResolution (opts.path, order[kk]);
                if (std::ifstream (Resolve (p)))
                  {
                    ropts.path = p;
                    found = true;
                  }
              }
        }
    }

  // Domain of the readers : explicit bounds, else the box of the fields (fit), else
  // the box of the view (auto); with both fit and auto, their intersection (NP14 G)
  const bool autobox = (opts.resolution == "auto") && autostate.box.on && (! LonLatSelection (opts).isOn ());
  if (fitsFieldBox () && autobox)
    fieldbox.widen (opts.fit.margin).intersect (autostate.box).apply (&ropts, 0.0f);
  else if (fitsFieldBox ())
    fieldbox.apply (&ropts, opts.fit.margin);
  else if (autobox)
    autostate.box.apply (&ropts, 0.0f);
}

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

  auto t0 = std::chrono::steady_clock::now ();

  // Options of the readers : see prepare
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

  auto t1 = std::chrono::steady_clock::now ();

  LineStrips::style_t style;
  style.width = opts.width;
  style.pattern = opts.dash.patterns;
  style.length = opts.dash.length;

  LineStrips::setup (lonlat, ind, style);

  // GLGRIB_LINES_LOG : one line per read of a line layer
  if (std::getenv ("GLGRIB_LINES_LOG") != nullptr)
    {
      auto t2 = std::chrono::steady_clock::now ();
      char box[128] = "globe";
      if (LonLatSelection (ropts).isOn ())
        snprintf (box, sizeof (box), "%.2f %.2f %.2f %.2f", ropts.lonmin, ropts.lonmax, ropts.latmin, ropts.latmax);
      std::cerr << "Lines: resolution " << opts.resolution;
      if (opts.resolution == "auto")
        std::cerr << " " << autostate.resolution << " (" << autostate.kmpp << " km/pixel)";
      std::cerr << " file " << ropts.path << " box " << box << " points " << lonlat.size () / 2
                << " read_ms " << std::chrono::duration<double, std::milli> (t1 - t0).count ()
                << " total_ms " << std::chrono::duration<double, std::milli> (t2 - t0).count () << std::endl;
    }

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
  // Uniforms of the contour program only (MONO has none : warnings with --render.debug.on, #45)
  if (std::string (getProgramName ()) == "CONTOUR")
    {
      program->set ("scale0", opts.scale);
      program->set ("height_scale", 0.0f);
    }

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
