// demo : one executable, one library, both backends

#include "demo.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace
{

void usage (const char * prog)
{
  printf (
"Usage: %s [options]\n"
"  --backend auto|glfw|egl  auto (default) : GLFW window if a display is set,\n"
"                           else EGL; with --offscreen, EGL\n"
"  --offscreen              render to a framebuffer object and write PNG files\n"
"                           (GLFW : hidden window; EGL : always)\n"
"  --frames N               number of frames (default : until the window is\n"
"                           closed, 1 offscreen)\n"
"  --out FILE               PNG file (default demo.png); %%N : frame number\n"
"  --size W H               size (default 800 600)\n"
"  --glfw-context native|egl  context creation API of GLFW (default native)\n"
"  --egl-device N           EGL device N (EGL_EXT_device_enumeration)\n"
"  --egl-gbm PATH           EGL on GBM, DRM render node PATH\n"
"  --debug                  debug context, glDebugMessageCallback\n"
"Backends compiled in: %s\n", prog, demo::Backend::compiled ().c_str ());
}

}

int main (int argc, char * argv[])
{
  demo::Options opts;

  for (int i = 1; i < argc; i++)
    {
      std::string a = argv[i];
      auto next = [&] () -> const char *
      {
        if (i + 1 >= argc)
          {
            fprintf (stderr, "Missing argument after %s\n", a.c_str ());
            exit (1);
          }
        return argv[++i];
      };
      if (a == "--backend")
        opts.backend = next ();
      else if (a == "--offscreen")
        opts.offscreen = true;
      else if (a == "--frames")
        opts.frames = atoi (next ());
      else if (a == "--out")
        opts.out = next ();
      else if (a == "--size")
        {
          opts.width = atoi (next ());
          opts.height = atoi (next ());
        }
      else if (a == "--glfw-context")
        opts.glfwContext = next ();
      else if (a == "--egl-device")
        opts.eglDevice = atoi (next ());
      else if (a == "--egl-gbm")
        opts.eglGbm = next ();
      else if (a == "--debug")
        opts.debug = true;
      else
        {
          usage (argv[0]);
          return a == "--help" ? 0 : 1;
        }
    }

  try
    {
      auto backend = demo::Backend::create (opts);
      backend->run ();
    }
  catch (const std::exception & e)
    {
      fprintf (stderr, "%s\n", e.what ());
      return 1;
    }

  return 0;
}
