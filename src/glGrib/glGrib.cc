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

  // glgrib --help-keys : keys, mouse and scroll of the windows
  if ((argc == 2) && (strcmp (argv[1], "--help-keys") == 0))
    {
      try
        {
          std::cout << glGrib::getKeysHelp ();
        }
      catch (const std::exception & e)
        {
          std::cerr << e.what () << std::endl;
          return 1;
        }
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

  // Errors (context too old or too limited (glCheckVersion), wrong --diff.path or --review.path,
  // window creation, field with --fatal.on...) : message and failure, instead of std::terminate
  glGrib::WindowSet * wset = nullptr;
  glGrib::ShellRegular & shell = glGrib::ShellRegular::getInstance ();
  int status = 0;

  try
    {
      wset = glGrib::WindowSet::create (opts);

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
    }
  catch (const std::exception & e)
    {
      std::cerr << e.what () << std::endl;
      status = 1;
    }

  // After an error, the shell thread may still use the window set : leave it
  if (status == 0)
    delete wset;

  glGrib::glStop ();

  // 1 after an uncaught error (W7), after a failed command of a script, or a field that cannot be loaded (HD3)
  return status != 0 ? status : glGrib::getExitStatus ();
}


