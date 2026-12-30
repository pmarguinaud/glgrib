#include "glGrib/Lines.h"
#include "glGrib/Program.h"
#include "glGrib/GSHHG.h"
#include "glGrib/ShapeLib.h"
#include "glGrib/TextData.h"

#include "glGrib/Resolve.h"
#include "glGrib/Backend.h"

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

std::string Lines::getFormat () const
{
  const OptionsLines & opts = getLinesOptions ();
  const std::string & p = opts.path;
  auto ends = [&p] (const std::string & e) 
  { 
    return (p.length () > e.length ()) && (p.compare (p.length () - e.length (), e.length (), e) == 0);
  };
  // These extensions are enough, whatever the format
  if (ends (".shp"))
    return "shapeline";
  if (ends (".geojson") || ends (".json"))
    return "geojson";
  if (opts.format == "auto")
    return ends (".b") ? "gshhg" : "text";
  return opts.format;
}

bool Lines::isShapefile () const
{
  return getFormat () == "shapeline";
}

Lines::read_t Lines::read (const request_t & r)
{
  read_t out;

  auto t0 = std::chrono::steady_clock::now ();

  if (r.format == "shapeline")
    {
      ShapeLib::read (r.ropts, &out.lonlat, &out.ind, r.selector, true);
      for (const auto & path : r.extra)
        {
          OptionsLines o = r.ropts;
          o.path = path;
          ShapeLib::read (o, &out.lonlat, &out.ind, "", true);
        }
    }
  else if (r.format == "geojson")
    {
      TextData::readLines (r.ropts, &out.lonlat, &out.ind, r.selector, true);
    }
  else
    {
      if (r.selector != "")
        std::cerr << "Warning: selector ignored for the " << (r.format == "text" ? "text" : "GSHHG") << " file " << r.path << std::endl;
      if (r.format == "text")
        TextData::readLines (r.ropts, &out.lonlat, &out.ind, "", false);
      else
        GSHHG::read (r.ropts, &out.lonlat, &out.ind, r.mask, r.code);
    }

  out.read_ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now () - t0).count ();

  return out;
}

void Lines::setup (const std::vector<unsigned int> & mask, 
                   const std::vector<unsigned int> & code,
                   const std::vector<std::string> & extra)
{
  const OptionsLines & opts = getLinesOptions ();

  // Options of the readers : see prepare
  request_t r;
  r.ropts = ropts;
  r.path = opts.path;
  r.selector = opts.selector;
  r.format = getFormat ();
  r.mask = mask;
  r.code = code;
  r.extra = extra;

  if (async)
    {
      // The read runs on another thread; it wakes the main loop when it ends, 
      // which then draws a frame (Render::needsFrame) and collects it
      auto job = [r] ()
      {
        read_t out = read (r);
        if (Backend * b = getBackend ())
          b->postEmptyEvent ();
        return out;
      };
      pending.list.emplace_back (++generation, std::async (std::launch::async, job));
      return;
    }

  // A read in the frame drops the reads running
  ++generation;

  upload (read (r), false);
}

void Lines::upload (const read_t & r, bool background)
{
  const OptionsLines & opts = getLinesOptions ();

  auto t1 = std::chrono::steady_clock::now ();

  LineStrips::style_t style;
  style.width = opts.width;
  style.pattern = opts.dash.patterns;
  style.length = opts.dash.length;

  LineStrips::setup (r.lonlat, r.ind, style);
  drawnstate = autostate;

  // GLGRIB_LINES_LOG : one line per read of a line layer; total_ms : what the frame waited
  // (the read and the upload, or the upload only for a read in the background)
  if (std::getenv ("GLGRIB_LINES_LOG") != nullptr)
    {
      auto t2 = std::chrono::steady_clock::now ();
      const double upload_ms = std::chrono::duration<double, std::milli> (t2 - t1).count ();
      char box[128] = "globe";
      if (LonLatSelection (ropts).isOn ())
        snprintf (box, sizeof (box), "%.2f %.2f %.2f %.2f", ropts.lonmin, ropts.lonmax, ropts.latmin, ropts.latmax);
      std::cerr << "Lines: resolution " << opts.resolution;
      if (opts.resolution == "auto")
        std::cerr << " " << autostate.resolution << " (" << autostate.kmpp << " km/pixel)";
      std::cerr << " file " << ropts.path << " box " << box << " points " << r.lonlat.size () / 2
                << " read_ms " << r.read_ms
                << " total_ms " << (background ? upload_ms : r.read_ms + upload_ms)
                << (background ? " background" : "") << std::endl;
    }

  setReady ();
}

bool Lines::collect (bool wait)
{
  bool done = false;
  for (auto it = pending.list.begin (); it != pending.list.end (); )
    {
      auto & [gen, fut] = *it;
      if (wait)
        fut.wait ();
      else if (fut.wait_for (std::chrono::seconds (0)) != std::future_status::ready)
        {
          ++it;
          continue;
        }
      try
        {
          read_t r = fut.get ();
          // An older read : the view has moved on
          if (gen == generation)
            {
              upload (r, true);
              done = true;
            }
        }
      catch (const std::exception & e)
        {
          // The layer keeps the lines it has, and does not read again for this state
          std::cerr << "Error: " << e.what () << std::endl;
          if (gen == generation)
            drawnstate = autostate;
        }
      it = pending.list.erase (it);
    }
  return done;
}

bool Lines::hasReadDone () const
{
  for (const auto & p : pending.list)
    if (p.second.wait_for (std::chrono::seconds (0)) == std::future_status::ready)
      return true;
  return false;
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
