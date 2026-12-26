#include "glGrib/Shell.h"
#include "glGrib/WindowSet.h"
#include "glGrib/Render.h"
#include "glGrib/Container.h"
#include "glGrib/Resolve.h"
#include "glGrib/Trigonometry.h"

#include <iostream>
#include <memory>
#include <exception>
#include <algorithm>
#include <functional>
#include <vector>
#include <set>

#include <cstring>
#include <unistd.h>

#include <readline/readline.h>
#include <readline/history.h>

namespace glGrib
{

void Shell::do_close (const std::vector<std::string> & args, Render * gwindow)
{
  gwindow->shouldClose ();
}

void Shell::do_snapshot (const std::vector<std::string> & args, Render * gwindow)
{
  gwindow->framebuffer ();
}

void Shell::do_sleep (const std::vector<std::string> & args, Render * gwindow)
{
  sleep (std::stoi (args[1]));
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
  if (args.size () < 2)
    return;

  try
    {
      std::unique_ptr<Container> cont (Container::create (args[1]));
      for (auto it = cont->begin (); it != cont->end (); ++it)
        listStr.push_back (*it);
    } 
  catch (...)
    {
    }
}

void Shell::do_resolve (const std::vector<std::string> & args, Render * gwindow)
{
  if (args.size () < 2)
    return;

  listStr.push_back (Resolve (args[1]));
}

void Shell::do_goto (const std::vector<std::string> & args, Render * gwindow)
{
  if (args.size () < 2)
    return;

  auto & scene = gwindow->getScene ();

  auto field = scene.getCurrentField ();

  if (field == nullptr)
    return;

  int gridpoint = -1;

  if ((args[1] == "min") || (args[1] == "max"))
    {
      auto & values = field->getValues ();
      if (values.size () != 1)
        return;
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
      gridpoint = std::stoi (args[1]);
    }

  if (gridpoint < 0)
    return;

  const_GeometryPtr geometry = field->getGeometry ();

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
  if (args.size () < 3)
    return;

  auto & scene = gwindow->getScene ();

  const auto * geopoints = scene.getCurrentGeoPoints ();

  if (geopoints == nullptr)
    return;

  float x, y;
  scene.getView ().getScreenCoordsFromLatLon (&x, &y, std::stof (args[1]), std::stof (args[2]));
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
  
  if (! p.parse (argc, argv.data ()))
    return;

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
  add ("--shell.prompt.on"      , [&opts,this  ] () { this->opts.prompt.on = opts.shell.prompt.on;           });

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
  try
    {
      windowid = std::stoi (args[1]);
    }
  catch (...)
    {
      std::cout << "window command expects an integer value" << std::endl;
    }
}

void Shell::do_window (const std::vector<std::string> & args, Render * gwindow)
{
  if (args.size () == 1)
    do_window_list (args, gwindow);
  else if (args.size () == 2)
    do_window_select (args, gwindow);
}

void Shell::do_help (const std::vector<std::string> & args, Render * gwindow)
{
  std::string help;

  Options opts = gwindow->getScene ().getOptions ();
  OptionsParser p;
  opts.traverse ("", &p);
 
  for (size_t i = 1; i < args.size (); i++)
    help += p.getHelp (args[i], true);      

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

void Shell::execute (const std::vector<std::string> & args)
{
  if (args.size () == 0)
    return;

  listStr.clear ();

  Render * gwindow = wset->getWindowById (windowid);
  if (gwindow == nullptr)
    {
      for (auto w : *wset)
        {
          gwindow = w;
          break;
	}
      if (gwindow == nullptr)
        return;
      windowid = gwindow->id ();
    }

  auto cg = gwindow->getContext ();

#define glGribShellIfCommand(wait, command) \
  do                                       \
  {                                        \
    if (#command == args[0])               \
      {                                    \
        if (wait)                          \
          {                                \
            cg.clear ();                   \
	    unlock ();                     \
	  }                                \
        do_##command      (args, gwindow); \
        process_##command (args, gwindow); \
        if (wait)                          \
	  lock ();                         \
      }                                    \
  } while (0)

  glGribShellIfCommand (0, close);
  glGribShellIfCommand (0, snapshot);
  glGribShellIfCommand (1, sleep);
  glGribShellIfCommand (0, clone);
  glGribShellIfCommand (0, clear);
  glGribShellIfCommand (0, get);
  glGribShellIfCommand (0, json);
  glGribShellIfCommand (0, list);
  glGribShellIfCommand (0, resolve);
  glGribShellIfCommand (0, set);
  glGribShellIfCommand (0, window);
  glGribShellIfCommand (0, help);
  glGribShellIfCommand (0, goto);
  glGribShellIfCommand (0, pick);

#undef glGribShellIfCommand

  // Render on demand (WP17) : a command may change any window; wake the main thread if it
  // waits for events
  for (auto w : *wset)
    w->setDirty ();
  if (! wset->empty ())
    (*wset->begin ())->wake ();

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
