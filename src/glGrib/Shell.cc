#include "glGrib/Shell.h"
#include "glGrib/WindowSet.h"
#include "glGrib/Render.h"
#include "glGrib/Container.h"
#include "glGrib/Resolve.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Backend.h"

#include <iostream>
#include <memory>
#include <exception>
#include <algorithm>
#include <functional>
#include <vector>
#include <set>
#include <cmath>
#include <fstream>

#include <cstring>
#include <atomic>
#include <unistd.h>
#include <sys/stat.h>

namespace glGrib
{

namespace
{

// Whole text as a number, or an error
int toInt (const std::string & str)
{
  size_t n = 0;
  int v = 0;
  try
    {
      v = std::stoi (str, &n);
    }
  catch (...)
    {
      n = 0;
    }
  if ((n == 0) || (n != str.size ()))
    throw std::runtime_error ("`" + str + "' is not an integer");
  return v;
}

float toFloat (const std::string & str)
{
  size_t n = 0;
  float v = 0.0f;
  try
    {
      v = std::stof (str, &n);
    }
  catch (...)
    {
      n = 0;
    }
  if ((n == 0) || (n != str.size ()) || (! std::isfinite (v)))
    throw std::runtime_error ("`" + str + "' is not a number");
  return v;
}

}

namespace
{
std::atomic<bool> exitFailure (false);
}

void setExitFailure ()
{
  exitFailure = true;
}

int getExitStatus ()
{
  return exitFailure ? 1 : 0;
}

const std::vector<Shell::command_t> & Shell::getCommands ()
{
  static const std::vector<command_t> commands =
  {
    // name        min max  syntax                          description                                                                  wait  deferred  run                    process
    {"set",        0, 1000, "set OPTIONS...",               "Change options; the objects concerned are rebuilt",                         false, false, &Shell::do_set,       nullptr},
    {"get",        0, 1000, "get [+diff|+base] PREFIX...",  "Values of the options under each prefix (+diff : different from the defaults; +base : the defaults)",
                                                                                                                                         false, false, &Shell::do_get,       &Shell::process_get},
    {"json",       0, 1000, "json [+diff|+base] PREFIX...", "Name, type, description and value of the options under each prefix, in JSON", false, false, &Shell::do_json,      &Shell::process_json},
    {"help",       0, 1000, "help [COMMAND|PREFIX]...",     "This list; the syntax of a command; the help of the options under a prefix",  false, false, &Shell::do_help,      &Shell::process_help},
    {"snapshot",   0,    1, "snapshot [FORMAT]",            "Write an image; FORMAT (%N : number, %D : date, %F : field) defaults to --render.offscreen.format",
                                                                                                                                         false, false, &Shell::do_snapshot,  nullptr},
    {"sleep",      1,    1, "sleep SECONDS",                "Wait; the windows keep rendering",                                          true,  false, &Shell::do_sleep,     nullptr},
    {"window",     0,    1, "window [ID]",                  "List the windows (> marks the selected one), or select one",                false, false, &Shell::do_window,    &Shell::process_window},
    {"clone",      0,    0, "clone",                        "Open a copy of the selected window",                                        false, true,  &Shell::do_clone,     nullptr},
    {"close",      0,    0, "close",                        "Close the selected window",                                                 false, true,  &Shell::do_close,     nullptr},
    {"clear",      0,    0, "clear",                        "Remove the objects of the selected window",                                 false, true,  &Shell::do_clear,     nullptr},
    {"goto",       1,    1, "goto min|max|INDEX",           "Centre the view on the minimum, the maximum (norm of vectors) or a grid point of the current field",
                                                                                                                                         false, false, &Shell::do_goto,      nullptr},
    {"pick",       2,    2, "pick LAT LON",                 "Report of the observation of the current geopoints nearest to a position",  false, false, &Shell::do_pick,      &Shell::process_pick},
    {"list",       1,    1, "list FILE",                    "Fields of a GRIB, FA or netCDF file",                                       false, false, &Shell::do_list,      &Shell::process_list},
    {"resolve",    1,    1, "resolve FILE",                 "Path where glgrib finds a data file",                                       false, false, &Shell::do_resolve,   &Shell::process_resolve},
  };
  return commands;
}

const std::string Shell::getCommandsHelp ()
{
  size_t len = 0;
  for (const auto & c : getCommands ())
    len = std::max (len, c.syntax.size ());

  std::string help = "Commands (help COMMAND for one of them, help PREFIX for the options under PREFIX) :\n";
  for (const auto & c : getCommands ())
    help += "  " + c.syntax + std::string (len - c.syntax.size (), ' ') + " : " + c.desc + "\n";
  return help;
}

const std::string Shell::getCommandsPOD ()
{
  std::string pod = R"POD(
=head1 SHELL COMMANDS

The shell runs the commands typed at its prompt (C<--shell.on>, or the key C<U> in a window), or
read from a script (C<--shell.script FILE>, or C<glgrib FILE>). Words are separated by blanks;
quotes group words; C<#> starts a comment. An error prints C<Error: COMMAND: message> and the next
command runs. Commands act on the selected window.

=over 4

)POD";

  for (const auto & c : getCommands ())
    pod += "\n=item C<" + c.syntax + ">\n\n" + c.desc + "\n";

  pod += R"POD(
=back

Example :

  set --field[0].path share/glgrib/testdata/t850.grb --colorbar.on
  snapshot t850_%N.png
  goto max
  get +diff --view

)POD";
  return pod;
}

void Shell::do_close (const std::vector<std::string> & args, Render * gwindow)
{
  gwindow->shouldClose ();
}

void Shell::do_snapshot (const std::vector<std::string> & args, Render * gwindow)
{
  // The file names of offscreen rendering, or those given
  const std::string format = args.size () > 1 ? args[1] : gwindow->getOptions ().offscreen.format;

  // Nothing renders between two commands : colour bar, title, date... are updated here
  if (isSynchronous ())
    gwindow->update ();

  gwindow->framebuffer (format);
}

void Shell::do_sleep (const std::vector<std::string> & args, Render * gwindow)
{
  int t = toInt (args[1]);
  if (t < 0)
    throw std::runtime_error ("negative time");
  sleep (t);
}

void Shell::do_clone (const std::vector<std::string> & args, Render * gwindow)
{
  gwindow->setCloned ();
}

void Shell::do_clear (const std::vector<std::string> & args, Render * gwindow)
{
  gwindow->setCleared ();
}

void Shell::do_list (const std::vector<std::string> & args, Render * gwindow)
{
  struct stat st;
  if ((stat (args[1].c_str (), &st) != 0) || (! S_ISREG (st.st_mode)) || (! std::ifstream (args[1])))
    throw std::runtime_error ("cannot open " + args[1]);

  auto cont = Container::create (args[1]);
  std::string none;
  try
    {
      for (auto it = cont->begin (); it != cont->end (); ++it)
        listStr.push_back (*it);
      none = cont->noField ();
    } 
  catch (...)
    {
      delete cont;
      throw;
    }
  delete cont;

  if (listStr.size () == 0)
    throw std::runtime_error (none);
}

void Shell::do_resolve (const std::vector<std::string> & args, Render * gwindow)
{
  listStr.push_back (Resolve (args[1]));
}

void Shell::do_goto (const std::vector<std::string> & args, Render * gwindow)
{
  auto & scene = gwindow->getScene ();

  auto field = scene.getCurrentField ();

  if (field == nullptr)
    throw std::runtime_error ("no field");

  const_GeometryPtr geometry = field->getGeometry ();

  int gridpoint = -1;

  if ((args[1] == "min") || (args[1] == "max"))
    {
      // Scalar fields, or the norm of vectors (first values)
      auto & values = field->getValues ();
      if ((values.size () < 1) || (! values[0].allocated ()))
        throw std::runtime_error ("the field keeps no values");
      auto v = values[0];
      // No values kept (no_value_pointer.on)
      if (! v.allocated ())
        return;

      // Missing points are skipped
      const float valmis = field->getMeta ()[0].valmis;
      const bool lmin = args[1] == "min";
      const int np = v->size ();
      for (int i = 0; i < np; i++)
        if (v[i] != valmis)
          if ((gridpoint < 0) || (lmin ? v[i] < v[gridpoint] : v[i] > v[gridpoint]))
            gridpoint = i;
    }
  else
    {
      gridpoint = toInt (args[1]);
      // Past the last point, Geometry::index2latlon does not return
      if ((gridpoint < 0) || (gridpoint >= geometry->getNumberOfPoints ()))
        throw std::runtime_error ("grid point " + args[1] + " out of range (0 to " 
                                + std::to_string (geometry->getNumberOfPoints () - 1) + ")");
    }

  auto & view = scene.getView ();

  OptionsView view_opts = view.getOptions ();
  float lon, lat;
  geometry->index2latlon (gridpoint, &lat, &lon);
  view_opts.lat = lat * rad2deg;
  view_opts.lon = lon * rad2deg;
  // Through the scene : what depends on the view is rebuilt, and the other windows 
  // follow (diff mode, master window)
  scene.setViewOptions (view_opts);
}

// pick LAT LON : report of the observation of the current geopoints nearest to this position
// (on the screen)
void Shell::do_pick (const std::vector<std::string> & args, Render * gwindow)
{
  const float lat = toFloat (args[1]), lon = toFloat (args[2]);

  auto & scene = gwindow->getScene ();

  const auto * geopoints = scene.getCurrentGeoPoints ();

  if (geopoints == nullptr)
    throw std::runtime_error ("no geopoints");

  float x, y;
  scene.getView ().getScreenCoordsFromLatLon (&x, &y, lat, lon);
  int k = geopoints->pick (scene.getView (), x, y);
  geopoints->pickAt (scene.getView (), x, y);

  for (const auto & l : geopoints->report (k))
    listStr.push_back (l);
}

namespace
{

// The option prefix itself, or an option whose name continues with a . after it
bool isUnder (const std::string & name, const std::string & prefix)
{
  return (name.compare (0, prefix.size (), prefix) == 0)
      && ((name.size () == prefix.size ()) || (name[prefix.size ()] == '.'));
}

}

void Shell::do_set (const std::vector<std::string> & args, Render * gwindow)
{
  int argc = args.size ();
  std::vector<const char *> argv (argc);
  
  for (size_t i = 0; i < args.size (); i++)
    argv[i] = args[i].c_str ();
  
  auto & scene = gwindow->getScene ();

  Options opts = scene.getOptions ();

  opts.render = gwindow->getOptions ();
  opts.shell = this->opts;
  
  OptionsParser p;
  opts.traverse ("", &p);
  
  // Options refused : nothing is changed; the error is the result of set
  // (the Perl bindings return it, the shell and Python ignore it)
  if (! p.parse (argc, argv.data ()))
    {
      if (p.getError () != "")
        listStr.push_back (p.getError ());
      return;
    }

  // Setters : each rebuilds the object of the options under its prefix
  typedef std::function<void ()> setter_t;
  std::vector<std::pair<std::string,setter_t>> setters;

  auto add = [&setters] (const std::string & prefix, setter_t setter)
  {
    setters.push_back (std::make_pair (prefix, setter));
  };

  auto render = [&opts,gwindow] () { gwindow->setOptions (opts.render); };

  add ("--render.height"        , render);
  add ("--render.width"         , render);
  add ("--render.title"         , render);
  add ("--render.position"      , render);
  add ("--render.fullscreen"    , render);
  add ("--view"                 , [&opts,&scene] () { scene.setViewOptions           (opts.view               ); });
  add ("--landscape"            , [&opts,&scene] () { scene.setLandscapeOptions      (opts.landscape          ); });
  add ("--grid"                 , [&opts,&scene] () { scene.setGridOptions           (opts.grid               ); });
  add ("--grid.color"           , [&opts,&scene] () { scene.setGridColorOptions      (opts.grid.color         ); });
  add ("--grid.scale"           , [&opts,&scene] () { scene.setGridScaleOptions      (opts.grid.scale         ); });
  add ("--outline"              , [&opts,&scene] () { scene.setOutlineOptions        (opts.outline            ); });
  add ("--land"                 , [&opts,&scene] () { scene.setLandOptions           (opts.land               ); });
  add ("--ticks"                , [&opts,&scene] () { scene.setTicksOptions          (opts.ticks              ); });
  add ("--coast"                , [&opts,&scene] () { scene.setCoastOptions          (opts.coast              ); });
  add ("--cities"               , [&opts,&scene] () { scene.setCitiesOptions         (opts.cities             ); });
  add ("--border"               , [&opts,&scene] () { scene.setBorderOptions         (opts.border             ); });
  add ("--rivers"               , [&opts,&scene] () { scene.setRiversOptions         (opts.rivers             ); });
  add ("--departements"         , [&opts,&scene] () { scene.setDepartementsOptions   (opts.departements       ); });
  add ("--colorbar"             , [&opts,&scene] () { scene.setColorBarOptions       (opts.colorbar           ); });
  add ("--mapscale"             , [&opts,&scene] () { scene.setMapScaleOptions       (opts.mapscale           ); });
  add ("--arrowkey"             , [&opts,&scene] () { scene.setArrowKeyOptions       (opts.arrowkey           ); });
  add ("--section"              , [&opts,&scene] () { scene.setSectionOptions        (opts.section            ); });
  add ("--scene.image"          , [&opts,&scene] () { scene.setImageOptions          (opts.scene.image        ); });
  add ("--scene.text"           , [&opts,&scene] () { scene.setTextOptions           (opts.scene.text         ); });
  add ("--scene.date"           , [&opts,&scene] () { scene.setDateOptions           (opts.scene.date         ); });
  add ("--scene.title"          , [&opts,&scene] () { scene.setTitleOptions          (opts.scene.title        ); });
  add ("--scene.light"          , [&opts,&scene] () { scene.setLightOptions          (opts.scene.light        ); });
  add ("--scene.lon_at_hour"    , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--scene.rotate_earth"   , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--scene.travelling"     , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--scene.select"         , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--scene.center"         , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--scene.background"     , [&opts,&scene] () { scene.setSceneOptions          (opts.scene              ); });
  add ("--shell.prompt.on"      , [&opts,this  ] () { this->opts.prompt.on = opts.shell.prompt.on;           });

  for (size_t j = 0; j < opts.legend.size (); j++)
    add ("--legend[" + std::to_string (j) + "]", 
         [&opts,&scene,j] () { scene.setLegendOptions (j, opts.legend[j]); });

  for (size_t j = 0; j < opts.lines.size (); j++)
    add ("--lines[" + std::to_string (j) + "]", 
         [&opts,&scene,j] () { scene.setUserLinesOptions (j, opts.lines[j]); });

  for (size_t j = 0; j < opts.field.size (); j++)
    {
      const std::string f = "--field[" + std::to_string (j) + "]";
      add (f             , [&opts,&scene,j] () { scene.setFieldOptions        (j, opts.field[j]        ); });
      add (f + ".palette", [&opts,&scene,j] () { scene.setFieldPaletteOptions (j, opts.field[j].palette); });
    }

  // After the fields : observation minus model uses them
  for (size_t j = 0; j < opts.geopoints.size (); j++)
    add ("--geopoints[" + std::to_string (j) + "]", 
         [&opts,&scene,j] () { scene.setGeoPointsOptions (j, opts.geopoints[j]); });

  // Options read only when glgrib starts
  const std::vector<std::string> fixed = {"--render", "--scene.interpolation", "--shell", "--review", "--diff"};

  const std::set<std::string> seen = p.getSeenOptions ();

  // Each option goes to the setter of the longest prefix
  std::set<std::string> run, notapplied, notchanged;

  for (const auto & name : seen)
    {
      std::string best;
      for (const auto & s : setters)
        if (isUnder (name, s.first) && (s.first.size () > best.size ()))
          best = s.first;
      if (best != "")
        {
          run.insert (best);
          continue;
        }
      if (std::any_of (fixed.begin (), fixed.end (), [&name] (const std::string & f) { return isUnder (name, f); }))
        notchanged.insert (name);
      else
        notapplied.insert (name);
    }

  // A setter rebuilds everything under its prefix : the setters of the options under it are not needed
  std::set<std::string> skip;
  for (const auto & r1 : run)
  for (const auto & r2 : run)
    if ((r1 != r2) && isUnder (r1, r2))
      skip.insert (r1);

  // Options given to the fields : they win over the preferences of glGrib.db when the field is created again
  std::vector<std::set<std::string>> fieldSeen (opts.field.size ());
  for (size_t j = 0; j < opts.field.size (); j++)
    {
      const std::string f = "--field[" + std::to_string (j) + "].";
      for (const auto & name : seen)
        if (name.compare (0, f.size (), f) == 0)
          fieldSeen[j].insert ("--" + name.substr (f.size ()));
      opts.field[j].seen.insert (fieldSeen[j].begin (), fieldSeen[j].end ());
    }

  // A new path : the options of the field that the user did not give go back to their defaults,
  // so that the preferences of glGrib.db for the new field apply, not those of the old one
  for (size_t j = 0; j < opts.field.size (); j++)
    if (seen.find ("--field[" + std::to_string (j) + "].path") != seen.end ())
      {
        OptionsField & fopts = opts.field[j];
        OptionsParser pf;
        fopts.traverse ("", &pf);
        std::string given;
        for (const auto & name : fopts.seen)
          {
            const auto * opt = pf.getOption (name);
            if ((opt == nullptr) || opt->isBlock ())
              continue;
            const std::string o = opt->asOption ();
            if (o != "")
              given += " " + o;
          }
        OptionsField fresh;
        if (! fresh.parse (given.c_str ()))
          throw std::runtime_error ("cannot copy the options of field " + std::to_string (j));
        fresh.seen = fopts.seen;
        fopts = fresh;
      }

  // In the order of the declaration of the setters
  std::set<std::string> done;
  for (const auto & s : setters)
    if ((run.find (s.first) != run.end ()) && (skip.find (s.first) == skip.end ()))
      {
        // Several prefixes for one setter : called once
        if (done.find (s.first) != done.end ())
          continue;
        done.insert (s.first);
        s.second ();
      }

  for (size_t j = 0; j < opts.field.size (); j++)
    if (fieldSeen[j].size () > 0)
      scene.addFieldSeen (j, fieldSeen[j]);

  if (notapplied.size () > 0)
    {
      std::cout << "Warning: the following options were not applied : " << std::endl;
      for (const auto & name : notapplied)
        std::cout << "   " << name << std::endl;
    }

  if (notchanged.size () > 0)
    {
      std::cout << "Warning: the following options cannot be changed once glgrib has started : " << std::endl;
      for (const auto & name : notchanged)
        std::cout << "   " << name << std::endl;
    }
  
}

void Shell::do_window_select (const std::vector<std::string> & args, Render * gwindow)
{
  const int id = toInt (args[1]);
  if (wset->getWindowById (id) == nullptr)
    throw std::runtime_error ("no window " + args[1]);
  windowid = id;
}

void Shell::do_window (const std::vector<std::string> & args, Render * gwindow)
{
  if (args.size () == 1)
    do_window_list (args, gwindow);
  else
    do_window_select (args, gwindow);
}

void Shell::do_help (const std::vector<std::string> & args, Render * gwindow)
{
  std::string help;

  if (args.size () == 1)
    help = getCommandsHelp ();

  Options opts = gwindow->getScene ().getOptions ();
  OptionsParser p;
  opts.traverse ("", &p);
 
  for (size_t i = 1; i < args.size (); i++)
    {
      const auto & commands = getCommands ();
      auto c = std::find_if (commands.begin (), commands.end (), 
                             [&args,i] (const command_t & c) { return c.name == args[i]; });
      if (c != commands.end ())
        {
          help += c->syntax + " : " + c->desc + "\n";
          continue;
        }
      const std::string h = p.getHelp (args[i], true);
      if (h == "")
        throw std::runtime_error ("no command or option " + args[i]);
      help += h;
    }

  listStr.push_back (help);
}

namespace
{
template <typename F>
void getopts 
  (const std::vector<std::string> & args, 
   std::vector<std::string> & listStr,
   Render * gwindow, F f)
{
  Options opts0 = gwindow->getScene ().getOptions ();
  OptionsParser p0;

  // Get rendering options from current window

  opts0.render = gwindow->getOptions ();
  opts0.traverse ("", &p0);

  if ((args.size () > 1) && (args[1] == "+diff"))
    {
      std::vector<std::string> a;
      a.push_back (args[0]);
      for (size_t i = 2; i < args.size (); i++)
        a.push_back (args[i]);
      Options opts1;
      OptionsParser p1;
      opts1.traverse ("", &p1);
      for (size_t i = 1; i < a.size (); i++)
        f (listStr, &p0, &p1, a[i]);
    }
  else if ((args.size () > 1) && (args[1] == "+base"))
    {
      Options opts1;
      OptionsParser p1;
      opts1.traverse ("", &p1);
      for (size_t i = 2; i < args.size (); i++)
        f (listStr, &p1, nullptr, args[i]);
    }
  else
    {
      for (size_t i = 1; i < args.size (); i++)
        f (listStr, &p0, nullptr, args[i]);
    }
}
};

void Shell::do_json (const std::vector<std::string> & args, Render * gwindow)
{
  getopts (args, listStr, gwindow, 
  [] (std::vector<std::string> & listStr, 
      OptionsParser * pA, 
      OptionsParser * pB, 
      const std::string a)
  {
    listStr.push_back (pA->getJSON (a, true, false, pB));
  });
}

void Shell::do_get (const std::vector<std::string> & args, Render * gwindow)
{
  getopts (args, listStr, gwindow, 
  [] (std::vector<std::string> & listStr, 
      OptionsParser * pA, 
      OptionsParser * pB, 
      const std::string a)
  {
    pA->getValue (&listStr, a, true, false, pB);
  });
}

void Shell::do_window_list (const std::vector<std::string> & args, Render * gwindow)
{
  for (const auto w : *wset)
    listStr.push_back (std::to_string (w->id ()));
}

const Shell::command_t & Shell::findCommand (const std::vector<std::string> & args)
{
  const auto & commands = getCommands ();
  auto c = std::find_if (commands.begin (), commands.end (), 
                         [&args] (const command_t & c) { return c.name == args[0]; });

  if (c == commands.end ())
    throw std::runtime_error ("Unknown command " + args[0] + " (help lists the commands)");

  const size_t nargs = args.size () - 1;

  if ((nargs < c->minargs) || (nargs > c->maxargs))
    throw std::runtime_error (args[0] + ": wrong number of arguments; usage : " + c->syntax);

  return *c;
}

void Shell::runCommand (const command_t & c, const std::vector<std::string> & args)
{
  listStr.clear ();

  Render * gwindow = wset->getWindowById (windowid);
  if (gwindow == nullptr)
    {
      gwindow = getFirstWindow ();
      if (gwindow == nullptr)
        throw std::runtime_error (args[0] + ": no window");
      windowid = gwindow->id ();
    }

  auto cg = gwindow->getContext ();

  try
    {
      (this->*(c.run)) (args, gwindow);
    }
  catch (const std::exception & e)
    {
      throw std::runtime_error (args[0] + ": " + e.what ());
    }

  // Clone, close, clear : done before the next command; the window
  // may be deleted : release its context first
  if (c.deferred)
    {
      cg.clear ();
      wset->runShell (this, false);
    }

  // Render on demand (WP17) : a command may change any window
  for (auto w : *wset)
    w->setDirty ();
}

void Shell::execute (const std::vector<std::string> & args)
{
  listStr.clear ();

  if (args.size () == 0)
    return;

  const command_t & c = findCommand (args);

  if (c.wait)
    {
      // sleep : here, the windows keep rendering
      try
        {
          (this->*(c.run)) (args, nullptr);
        }
      catch (const std::exception & e)
        {
          throw std::runtime_error (args[0] + ": " + e.what ());
        }
    }
  else if (isSynchronous ())
    {
      runCommand (c, args);
    }
  else
    {
      std::future<std::vector<std::string>> f;
      {
        std::lock_guard<std::mutex> lk (queueMutex);
        // The main loop has ended : nothing to do
        if (! queueOpen)
          return;
        queue.emplace_back ();
        queue.back ().args = args;
        f = queue.back ().result.get_future ();
        postEmptyEvent ();
      }
      // The result, or the exception of the command
      listStr = f.get ();
    }

  // The output, in this thread
  if (c.process != nullptr)
    (this->*(c.process)) (args, nullptr);
}

void Shell::postEmptyEvent ()
{
  // The backend lives as long as the queue is open
  if (getBackend ())
    getBackend ()->postEmptyEvent ();
}

void Shell::openQueue ()
{
  std::lock_guard<std::mutex> lk (queueMutex);
  queueOpen = true;
  closeRequested = false;
}

bool Shell::queueClosed ()
{
  std::lock_guard<std::mutex> lk (queueMutex);
  return ! queueOpen;
}

void Shell::requestClose ()
{
  if (isSynchronous ())
    {
      if (wset)
        wset->close ();
      return;
    }
  std::lock_guard<std::mutex> lk (queueMutex);
  if (! queueOpen)
    return;
  closeRequested = true;
  postEmptyEvent ();
}

void Shell::runQueue ()
{
  while (1)
    {
      request_t r;
      {
        std::lock_guard<std::mutex> lk (queueMutex);
        if (closeRequested)
          {
            closeRequested = false;
            wset->close ();
          }
        if (queue.empty ())
          break;
        r = std::move (queue.front ());
        queue.pop_front ();
      }

      try
        {
          // The last window was closed by the previous command : nothing to do
          if (wset->size () == 0)
            listStr.clear ();
          else
            runCommand (findCommand (r.args), r.args);
          r.result.set_value (listStr);
        }
      catch (...)
        {
          r.result.set_exception (std::current_exception ());
        }
    }
}

void Shell::closeQueue ()
{
  std::lock_guard<std::mutex> lk (queueMutex);
  queueOpen = false;
  closeRequested = false;
  for (auto & r : queue)
    r.result.set_value (std::vector<std::string> ());
  queue.clear ();
}

void Shell::setWindowSet (WindowSet * _wset)
{
  if (wset != nullptr)
    throw std::runtime_error (std::string ("wset already set"));
  wset = _wset;
}

WindowSet * Shell::getWindowSet ()
{
  return wset;
}

void Shell::clearWindowSet ()
{
  delete wset;
  wset = nullptr;
}

Render * Shell::getWindow ()
{
  return wset->getWindowById (windowid);
}

Render * Shell::getFirstWindow ()
{
  return wset->getFirstWindow ();
}

}
