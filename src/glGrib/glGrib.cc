#include "glGrib/ShellRegular.h"
#include "glGrib/WindowSet.h"
#include "glGrib/Options.h"
#include "glGrib/Geometry.h"
#include "glGrib/Backend.h"

#include <iostream>
#include <cstring>

int main (int argc, const char * argv[])
{
  glGrib::Options opts;

  // glgrib --backends : the backend plugins found, and why the others cannot be used
  if ((argc == 2) && (strcmp (argv[1], "--backends") == 0))
    {
      std::cout << glGrib::getBackendReport ();
      return 0;
    }

  // glgrib-glfw and glgrib-egl (links to glgrib) select their backend by default
  const char * name = strrchr (argv[0], '/');
  name = name ? name + 1 : argv[0];
  if (strcmp (name, "glgrib-glfw") == 0)
    opts.render.backend = "glfw";
  else if (strcmp (name, "glgrib-egl") == 0)
    opts.render.backend = "egl";

  // Help : success; errors : failure
  if (! opts.parse (argc, argv))
    return opts.helpShown ? 0 : 1;

  try
    {
      glGrib::glStart (opts.render);
    }
  catch (const std::exception & e)
    {
      std::cerr << e.what () << std::endl;
      return 1;
    }

  // A context too old or too limited (glCheckVersion) : message and failure
  glGrib::WindowSet * wset = nullptr;
  try
    {
      wset = glGrib::WindowSet::create (opts);
    }
  catch (const std::exception & e)
    {
      std::cerr << e.what () << std::endl;
      return 1;
    }
  glGrib::ShellRegular & shell = glGrib::ShellRegular::getInstance ();

  if (opts.shell.on)
    {
      shell.setup (opts.shell);
      shell.start (wset);
      if (! shell.isSynchronous ())
        wset->run (&shell);
    }
  else
    {
      wset->run ();
    }

  shell.wait ();

  delete wset;

  glGrib::glStop ();

  return 0;
}


