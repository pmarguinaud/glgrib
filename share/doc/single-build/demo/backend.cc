// Run-time choice of the backend (would be glGrib's --render.backend)

#include "demo.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace demo
{

std::unique_ptr<Backend> Backend::create (const Options & opts)
{
  if (opts.backend == "egl")
    return createEGL (opts);

  if (opts.backend == "glfw")
    {
      auto b = createGLFW (opts);
      if (! b)
        throw std::runtime_error ("Cannot start GLFW backend");
      return b;
    }

  if (opts.backend != "auto")
    throw std::runtime_error ("Unknown backend " + opts.backend);

  // auto : a window needs GLFW; offscreen rendering, or no display, goes to EGL
  bool display = getenv ("DISPLAY") || getenv ("WAYLAND_DISPLAY");

  if (display && (! opts.offscreen))
    {
      if (auto b = createGLFW (opts))
        return b;
      fprintf (stderr, "GLFW backend failed, trying EGL\n");
    }

  Options o = opts;
  o.offscreen = true;
  return createEGL (o);
}

}
