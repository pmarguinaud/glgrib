// Probe of the scene timeline: runs Scene::update N times, as the offscreen loop
// of Batch::run does, and prints per frame the view, the light, the slot and the
// date of the fields, and the title.
// Usage : probe N [MODE] -- glgrib options ; see tools/run.sh
// MODE : frames (default), togglelight (Ctrl-TAB of Window), lightpos (Ctrl-arrows
// and Ctrl-click of Window), shelltravel (--scene.travelling given by the shell after N frames),
// realtime (updates of a window, 0.1 s apart, for --scene.fps)

#include <sstream>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <set>
#include <list>
#include <memory>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <cstring>
#include <vector>
#include <cmath>
#include <thread>
#include <chrono>
#include <mutex>
#include <atomic>
#include <type_traits>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
// The colour bar of the scene is private
#define private public
#include "glGrib/Batch.h"
#undef private
#include "glGrib/Palette.h"
#include "glGrib/Backend.h"

namespace
{

void line (glGrib::Scene & scene, int k)
{
  const auto & v = scene.getViewOptions ();
  const auto & l = scene.getSceneOptions ().light;
  std::cout << std::fixed << std::setprecision (3)
            << "frame " << std::setw (4) << k
            << " view " << std::setw (8) << float (v.lon) << " " << std::setw (8) << float (v.lat)
            << " " << std::setw (7) << v.fov
            << " light " << std::setw (9) << float (l.lon) << " " << std::setw (8) << float (l.lat);
  if (const glGrib::Field * f = scene.getCurrentField ())
    {
      std::cout << " slot " << std::setw (6) << f->getSlot ()
                << " term " << f->getMeta ()[0].term.asString ()
                << " palette " << std::setprecision (2) << f->getPalette ().getMin () 
                << " " << f->getPalette ().getMax () << std::setprecision (3);
    }
  else
    {
      std::cout << " no field";
    }
  if (scene.d.colorbar.isReady ())
    std::cout << " colorbar " << std::setprecision (2) << scene.d.colorbar.d.palette.getMin ()
              << " " << scene.d.colorbar.d.palette.getMax () << std::setprecision (3);
  const glGrib::OptionDate * d = scene.getDate ();
  std::cout << " date " << (d ? d->asString () : std::string ("none")) << std::endl;
}

}

int main (int argc, const char * argv[])
{
  int n = std::atoi (argv[1]);
  std::string mode = "frames";
  int k = 2;
  if ((argc > 2) && (std::strcmp (argv[2], "--") != 0))
    mode = argv[k++];
  if ((k < argc) && (std::strcmp (argv[k], "--") == 0))
    k++;

  std::vector<const char *> av {"probe"};
  for (int i = k; i < argc; i++)
    av.push_back (argv[i]);

  glGrib::Options opts;
  if (! opts.parse (av.size (), av.data ()))
    return 1;
  opts.render.backend = "egl";
  opts.render.offscreen.on = true;
  glGrib::glStart (opts.render);
  glGrib::Batch batch (opts);
  auto ctx = batch.getContext ();
  glGrib::Scene & scene = batch.getScene ();

  if (mode == "togglelight")
    {
      // What Window::toggleRotateLight does
      glGrib::OptionsScene o = scene.getSceneOptions ();
      o.light.rotate.on = ! o.light.rotate.on;
      std::cout << "toggleRotateLight: asked rotate.on = " << o.light.rotate.on << std::endl;
      scene.setSceneOptions (o);
      std::cout << "toggleRotateLight: scene has rotate.on = " 
                << scene.getSceneOptions ().light.rotate.on << std::endl;
    }

  for (int i = 0; i < n; i++)
    {
      if ((mode == "lightpos") && (i == 1))
        {
          // What Window::rotateLightNorth / centerLightAtCursorPos do
          float lon, lat;
          scene.getLightPos (&lon, &lat);
          scene.setLightPos (lon + 45.0f, lat + 20.0f);
          std::cout << "setLightPos (" << lon + 45.0f << ", " << lat + 20.0f << ")" << std::endl;
        }
      if ((mode == "shelltravel") && (i == n / 2))
        {
          // What the shell does for --scene.travelling.on ...
          glGrib::OptionsScene o = scene.getSceneOptions ();
          o.travelling.on = true;
          o.travelling.frames = 4;
          o.travelling.pos1.lon = 0; o.travelling.pos1.lat = 0; o.travelling.pos1.fov = 30;
          o.travelling.pos2.lon = 90; o.travelling.pos2.lat = 45; o.travelling.pos2.fov = 10;
          scene.setSceneOptions (o);
          std::cout << "shell: --scene.travelling.on --scene.travelling.frames 4 ... (0,0,30) -> (90,45,10)" << std::endl;
        }
      if (mode == "realtime")
        {
          if (i > 0)
            std::this_thread::sleep_for (std::chrono::milliseconds (100));
          scene.update (true);
        }
      else
        {
          scene.update ();
        }
      line (scene, i);
    }

  return 0;
}
