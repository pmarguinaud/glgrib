#pragma once

// Backends (GLFW, EGL) are plugins, loaded with dlopen by glStart (option
// render.backend) : DIR/NAME.so, where DIR is $GLGRIB_BACKEND_PATH, or else
// glgrib/backends next to libglGrib.so. libglGrib.so itself depends on no
// backend library (GLFW, X11, EGL, GBM).

#include <string>

namespace glGrib
{

class Options;
class OptionsRender;
class Render;

class Backend
{
public:
  virtual ~Backend () {}
  // Start the backend (glfwInit, EGL display); false if it cannot start; quiet :
  // no message then, because another backend will be tried
  virtual bool start (const OptionsRender &, bool quiet) = 0;
  virtual void stop () = 0;
  // A new window (GLFW) or offscreen renderer (EGL)
  virtual Render * createRender (const Options &) = 0;
  // Windows refreshed by the main thread, while the shell runs in another one
  virtual bool isInteractive () const = 0;
  // Size of the screen; false if there is no screen
  virtual bool getScreenSize (int *, int *) { return false; }
  // Every context shares its objects with a hidden root context, created with
  // the first one; make it current (if it exists), for glStop to delete the
  // objects of the caches (programs, geometries, fonts)
  virtual void makeRootCurrent () = 0;
  // Help of the keys and mouse of interactive renders (glgrib --help-keys)
  virtual std::string getKeysHelp () { return ""; }
  // Wake up the main loop waiting for events (a command of the shell is queued)
  virtual void postEmptyEvent () {}
};

// The backend started by glStart; nullptr before glStart and after glStop
Backend * getBackend ();
// Name of the backend started by glStart (eg "glfw")
const std::string & getBackendName ();

// Called by glStart and glStop (OpenGL.h)
void startBackend (const OptionsRender &);
void stopBackend ();

// Directory of the plugins, and a report of the known ones (found, or why not)
std::string getBackendDirectory ();
std::string getBackendReport ();
// Help of the keys, from the glfw plugin
std::string getKeysHelp ();

// Version of the interface between libglGrib.so and the plugins; the plugins use
// glGrib's C++ classes, and must come from the same build as libglGrib.so
const int backendABI = 2;

}

// The two symbols every plugin defines
#define GLGRIB_BACKEND_EXPORT extern "C" __attribute__ ((visibility ("default")))
GLGRIB_BACKEND_EXPORT const int glgrib_backend_abi;
GLGRIB_BACKEND_EXPORT glGrib::Backend * glgrib_backend_create ();
