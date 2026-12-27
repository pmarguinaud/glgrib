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


// Checks of FIXES.md that need the inside of the scene
// Usage : check N MODE -- glgrib options ; see tools/check.sh
// MODE : strings (title and date strings after N frames),
//        shellfield (field[0] changed as the shell does after N/2 frames, then N frames),
//        timeline (length of the timeline : the frames of --render.offscreen.frames 0),
//        snapshot (N snapshots S_%N.png taken by hand, as the key S does, without frame number)

int main (int argc, const char * argv[])
{
  int n = std::atoi (argv[1]);
  std::string mode = argv[2];

  std::vector<const char *> av {"check"};
  for (int i = 4; i < argc; i++)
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

  for (int i = 0; i < n; i++)
    {
      if ((mode == "shellfield") && (i == n / 2))
        {
          // What the shell does for --field[0].palette.name ...
          glGrib::OptionsField o = scene.getOptions ().field[0];
          o.palette.name = "cold_hot";
          scene.setFieldOptions (0, o);
        }
      scene.update ();
    }

  if (mode == "timeline")
    std::cout << "timeline " << scene.getTimelineFrames () << std::endl;

  if (mode == "snapshot")
    for (int i = 0; i < n; i++)
      batch.framebuffer ("S_%N.png");

  if (mode == "strings")
    std::cout << "title '" << scene.strtitle << "' date '" << scene.strdate << "'" << std::endl;

  if (mode == "shellfield")
    {
      const glGrib::Field * f = scene.getCurrentField ();
      std::cout << "slot " << f->getSlot () << " palette " << f->getOptions ().palette.name << std::endl;
    }

  return 0;
}
