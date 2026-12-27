// Checks of the fixes of FIXES.md that need a program : see tools/check.sh
// Usage : fixprobe CASE [DIR]

#include "glGrib/Batch.h"
#include "glGrib/Backend.h"
#include "glGrib/Program.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Container.h"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{

glGrib::Options makeOptions (std::vector<std::string> args)
{
  glGrib::Options opts;
  args.insert (args.begin (), "glgrib");
  args.push_back ("--render.backend");
  args.push_back ("egl");
  args.push_back ("--render.offscreen.on");
  std::vector<const char *> argv;
  for (const auto & a : args)
    argv.push_back (a.c_str ());
  if (! opts.parse (argv.size (), argv.data ()))
    throw std::runtime_error ("Bad options");
  return opts;
}

// A GL error with render.debug.on : message of the debug callback, and glCheck throws
void debug ()
{
  glGrib::Options opts = makeOptions ({"--render.width", "64", "--render.height", "64", "--render.debug.on"});
  glGrib::glStart (opts.render);
  {
    glGrib::Batch batch (opts);
    batch.getContext ();
    glGrib::Program::load ("MONO")->use ();
    glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, -1);
    try
      {
        glGrib::glCheck ("fixprobe");
        std::cout << "glCheck : no exception" << std::endl;
      }
    catch (const std::exception & e)
      {
        std::cout << "glCheck : exception " << e.what () << std::endl;
      }
  }
  glGrib::glStop ();
}

// A shader that does not compile : the message gives the stage, the file and the sources
void badshader (const std::string & dir)
{
  glGrib::Options opts = makeOptions ({"--render.width", "64", "--render.height", "64"});
  glGrib::glStart (opts.render);
  {
    glGrib::Batch batch (opts);
    batch.getContext ();
    try
      {
        glGrib::Program::load ("BAD");
        std::cout << "BAD : no exception" << std::endl;
      }
    catch (const std::exception & e)
      {
        std::cout << "BAD : exception " << e.what () << std::endl;
      }
  }
  glGrib::glStop ();
}

// Container : iterator over a file without GRIB message, cache cleared
void container (const std::string & dir)
{
  std::string file = dir + "/notgrib.txt";
  std::ofstream (file) << "not a GRIB file\n";
  glGrib::Container * c = glGrib::Container::create (file, true);
  int n = 0;
  for (auto it = c->begin (); it != c->end (); ++it)
    n++;
  // getNextExt and getPrevExt were replaced by size and getExt (PR #46) : first and last messages
  const size_t size = c->size ();
  std::cout << "messages " << n << ", next '" << (size > 0 ? c->getExt (0) : "")
            << "', prev '" << (size > 0 ? c->getExt (size - 1) : "") << "'" << std::endl;
  glGrib::Container::clear ();
}

}

int main (int argc, const char * argv[])
{
  std::string which = argc > 1 ? argv[1] : "debug";
  std::string dir = argc > 2 ? argv[2] : ".";

  if (which == "debug")
    debug ();
  else if (which == "badshader")
    badshader (dir);
  else if (which == "container")
    container (dir);

  return 0;
}
