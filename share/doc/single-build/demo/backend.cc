// Run-time choice of the backend (would be glGrib's --render.backend), among the
// backends compiled in : DEMO_WITH_GLFW, DEMO_WITH_EGL (one of them at least)

#include "demo.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#if (! defined (DEMO_WITH_GLFW)) && (! defined (DEMO_WITH_EGL))
#error "No backend : define DEMO_WITH_GLFW, DEMO_WITH_EGL, or both"
#endif

namespace demo
{

#ifdef DEMO_WITH_GLFW
static const bool withGLFW = true;
#else
static const bool withGLFW = false;
// Never called : withGLFW is tested first
std::unique_ptr<Backend> createGLFW (const Options &) { return nullptr; }
#endif

#ifdef DEMO_WITH_EGL
static const bool withEGL = true;
#else
static const bool withEGL = false;
std::unique_ptr<Backend> createEGL (const Options &) { return nullptr; }
#endif

std::string Backend::compiled ()
{
  std::string list;
  if (withGLFW)
    list += "glfw";
  if (withEGL)
    list += list.empty () ? "egl" : " egl";
  return list;
}

std::unique_ptr<Backend> Backend::create (const Options & opts)
{
  if (opts.backend == "egl")
    {
      if (! withEGL)
        throw std::runtime_error ("EGL backend not compiled in");
      return createEGL (opts);
    }

  if (opts.backend == "glfw")
    {
      if (! withGLFW)
        throw std::runtime_error ("GLFW backend not compiled in");
      auto b = createGLFW (opts);
      if (! b)
        throw std::runtime_error ("Cannot start GLFW backend");
      return b;
    }

  if (opts.backend != "auto")
    throw std::runtime_error ("Unknown backend " + opts.backend);

  // auto : a window needs GLFW; offscreen rendering, or no display, goes to EGL.
  // Without EGL, offscreen rendering uses a hidden GLFW window (glgrib's GLFW build today)
  bool display = getenv ("DISPLAY") || getenv ("WAYLAND_DISPLAY");

  if (withGLFW && display && ((! opts.offscreen) || (! withEGL)))
    {
      if (auto b = createGLFW (opts))
        return b;
      if (! withEGL)
        throw std::runtime_error ("Cannot start GLFW backend, and EGL backend not compiled in");
      fprintf (stderr, "GLFW backend failed, trying EGL\n");
    }

  if (! withEGL)
    throw std::runtime_error ("No display, and EGL backend not compiled in");

  Options o = opts;
  o.offscreen = true;
  return createEGL (o);
}

}
