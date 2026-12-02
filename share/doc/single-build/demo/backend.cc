// Run-time choice of the backend (would be glGrib's --render.backend). Backends are
// plugins, DIR/NAME.so, loaded with dlopen; DIR is $DEMO_BACKEND_PATH, or else
// demo-backends next to libdemo.so (build/lib/demo-backends, PREFIX/lib/demo-backends)

#include "demo.h"

#include <dlfcn.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>

namespace demo
{

namespace
{

// The backends auto knows of; --backend NAME loads any NAME.so
const char * const known[] = {"glfw", "egl"};

struct Plugin
{
  std::string path;
  std::string error;                     // why it cannot be used
  decltype (&demo_backend_create) create = nullptr;
};

// Load NAME.so once; a plugin is never unloaded, since the Backend objects it
// creates have their code there
const Plugin & load (const std::string & name)
{
  static std::map<std::string,Plugin> plugins;

  auto it = plugins.find (name);
  if (it != plugins.end ())
    return it->second;

  Plugin & p = plugins[name];

  if ((name.find ('/') != std::string::npos) || name.empty ())
    {
      p.error = "invalid backend name";
      return p;
    }

  p.path = Backend::directory () + "/" + name + ".so";

  // RTLD_LOCAL : the plugin's own dependencies (libglfw, libEGL, ...) stay out of
  // the global namespace; RTLD_NOW : a missing symbol is reported here, not at
  // the first call
  void * handle = dlopen (p.path.c_str (), RTLD_NOW | RTLD_LOCAL);
  if (handle == nullptr)
    {
      // Plugin not installed, or one of its libraries missing; the message of
      // dlerror names the plugin in the first case only
      p.error = dlerror ();
      if (p.error.compare (0, p.path.size (), p.path) != 0)
        p.error = p.path + ": " + p.error;
      return p;
    }

  auto abi = (const int *) dlsym (handle, "demo_backend_abi");
  auto create = (decltype (&demo_backend_create)) dlsym (handle, "demo_backend_create");

  if ((abi == nullptr) || (create == nullptr))
    p.error = p.path + ": not a demo backend";
  else if (*abi != backendABI)
    p.error = p.path + ": interface version " + std::to_string (*abi)
            + ", libdemo.so has version " + std::to_string (backendABI);

  if (! p.error.empty ())
    {
      dlclose (handle);
      return p;
    }

  p.create = create;
  return p;
}

std::unique_ptr<Backend> start (const Plugin & p, const Options & opts)
{
  return std::unique_ptr<Backend> (p.create (opts));
}

}

std::string Backend::directory ()
{
  if (const char * dir = getenv ("DEMO_BACKEND_PATH"))
    return dir;

  // The directory of libdemo.so itself, as loaded
  Dl_info info;
  if (dladdr ((void *) &Backend::directory, &info) && info.dli_fname)
    {
      char * real = realpath (info.dli_fname, nullptr);
      std::string lib = real ? real : info.dli_fname;
      free (real);
      auto slash = lib.rfind ('/');
      std::string dir = slash == std::string::npos ? "." : lib.substr (0, slash);
      return dir + "/demo-backends";
    }

  throw std::runtime_error ("Cannot locate libdemo.so");
}

std::string Backend::report ()
{
  std::string available, missing;
  for (auto name : known)
    {
      const Plugin & p = load (name);
      if (p.create)
        available += available.empty () ? name : std::string (" ") + name;
      else
        missing += std::string ("Backend ") + name + " not available: " + p.error + "\n";
    }
  return "Backend directory: " + directory () + "\n"
       + "Backends available: " + available + "\n" + missing;
}

std::unique_ptr<Backend> Backend::create (const Options & opts)
{
  if (opts.backend != "auto")
    {
      const Plugin & p = load (opts.backend);
      if (! p.create)
        throw std::runtime_error ("Backend " + opts.backend + " not available: " + p.error);
      auto b = start (p, opts);
      if (! b)
        throw std::runtime_error ("Cannot start backend " + opts.backend);
      return b;
    }

  // auto : a window needs GLFW; offscreen rendering, or no display, goes to EGL.
  // Without EGL, offscreen rendering uses a hidden GLFW window (glGrib's GLFW build today)
  bool display = getenv ("DISPLAY") || getenv ("WAYLAND_DISPLAY");
  const Plugin & glfw = load ("glfw");
  const Plugin & egl = load ("egl");

  std::string why;

  if (! display)
    why = "no display";
  else if (opts.offscreen && egl.create)
    why = "offscreen";
  else if (! glfw.create)
    why = "GLFW backend not available: " + glfw.error;
  else if (auto b = start (glfw, opts))
    return b;
  else
    why = "GLFW backend failed";

  if (! egl.create)
    throw std::runtime_error (why + ", and EGL backend not available: " + egl.error);

  if (why != "offscreen")
    fprintf (stderr, "%s, using EGL\n", why.c_str ());

  Options o = opts;
  o.offscreen = true;
  return start (egl, o);
}

}
