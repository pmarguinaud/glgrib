// Loading of the backend plugins (Backend.h)

#include "glGrib/Backend.h"
#include "glGrib/Options.h"

#include <dlfcn.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>

namespace glGrib
{

namespace
{

// The backends auto knows of; render.backend NAME loads any NAME.so
const char * const known[] = {"glfw", "egl"};

struct Plugin
{
  std::string path;
  std::string error;                     // why it cannot be used
  decltype (&glgrib_backend_create) create = nullptr;
};

// Load NAME.so once; a plugin is never unloaded, since the objects it creates
// (windows, backends) have their code there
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

  p.path = getBackendDirectory () + "/" + name + ".so";

  // RTLD_LOCAL : the libraries of a plugin (libglfw, libEGL, ...) stay out of the
  // global namespace; RTLD_NOW : a missing symbol is reported here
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

  auto abi = (const int *) dlsym (handle, "glgrib_backend_abi");
  auto create = (decltype (&glgrib_backend_create)) dlsym (handle, "glgrib_backend_create");

  if ((abi == nullptr) || (create == nullptr))
    p.error = p.path + ": not a glgrib backend";
  else if (*abi != backendABI)
    p.error = p.path + ": interface version " + std::to_string (*abi)
            + ", libglGrib.so has version " + std::to_string (backendABI);

  if (! p.error.empty ())
    {
      dlclose (handle);
      return p;
    }

  p.create = create;
  return p;
}

Backend * backend = nullptr;
std::string backendName;

// Create and start the backend of plugin p
Backend * start (const Plugin & p, const OptionsRender & opts, bool quiet)
{
  Backend * b = p.create ();
  if (b->start (opts, quiet))
    return b;
  delete b;
  return nullptr;
}

}

Backend * getBackend ()
{
  return backend;
}

const std::string & getBackendName ()
{
  return backendName;
}

std::string getBackendDirectory ()
{
  if (const char * dir = getenv ("GLGRIB_BACKEND_PATH"))
    return dir;

  // The directory of libglGrib.so itself, as loaded
  Dl_info info;
  if (dladdr ((void *) &getBackendDirectory, &info) && info.dli_fname)
    {
      char * real = realpath (info.dli_fname, nullptr);
      std::string lib = real ? real : info.dli_fname;
      free (real);
      auto slash = lib.rfind ('/');
      std::string dir = slash == std::string::npos ? "." : lib.substr (0, slash);
      return dir + "/glgrib/backends";
    }

  throw std::runtime_error ("Cannot locate libglGrib.so");
}

std::string getBackendReport ()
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
  return "Backend directory: " + getBackendDirectory () + "\n"
       + "Backends available: " + available + "\n" + missing;
}

std::string getKeysHelp ()
{
  const Plugin & p = load ("glfw");
  if (! p.create)
    throw std::runtime_error ("Backend glfw not available: " + p.error);
  Backend * b = p.create ();
  std::string help = b->getKeysHelp ();
  delete b;
  return help;
}

void startBackend (const OptionsRender & opts)
{
  if (backend != nullptr)
    throw std::runtime_error ("Backend " + backendName + " already started");

  const std::string & name = opts.backend;

  if (name != "auto")
    {
      const Plugin & p = load (name);
      if (! p.create)
        throw std::runtime_error ("Backend " + name + " not available: " + p.error);
      if (! (backend = start (p, opts, false)))
        throw std::runtime_error ("Cannot start backend " + name);
      backendName = name;
      return;
    }

  // auto : GLFW for windows; EGL for offscreen rendering, or without display.
  // Without EGL, offscreen rendering uses a hidden GLFW window
  const bool display = getenv ("DISPLAY") || getenv ("WAYLAND_DISPLAY");
  const Plugin & glfw = load ("glfw");
  const Plugin & egl = load ("egl");

  std::string why;

  if (! display)
    why = "no display";
  else if (opts.offscreen.on && egl.create)
    why = "offscreen";
  else if (! glfw.create)
    why = "GLFW backend not available: " + glfw.error;
  else if ((backend = start (glfw, opts, egl.create != nullptr)))
    {
      backendName = "glfw";
      return;
    }
  else
    why = "GLFW backend failed to start";

  if (! egl.create)
    throw std::runtime_error (why + ", and EGL backend not available: " + egl.error);

  if (why != "offscreen")
    fprintf (stderr, "%s, using EGL\n", why.c_str ());

  if (! (backend = start (egl, opts, false)))
    throw std::runtime_error ("Cannot start backend egl");
  backendName = "egl";
}

void stopBackend ()
{
  if (backend == nullptr)
    return;
  backend->stop ();
  delete backend;
  backend = nullptr;
  backendName.clear ();
}

}
