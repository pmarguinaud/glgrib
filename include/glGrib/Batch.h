#pragma once

// EGL backend (plugin egl.so)

#define EGL_EGLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "glGrib/Render.h"
#include "glGrib/Scene.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include "glGrib/Shell.h"

#include <unistd.h>

struct gbm_device; // <gbm.h> is needed by BackendEGL.cc only

namespace glGrib
{

class Shell;

class eglDisplay
{
public:
  // A GBM device (egl.gbm.on), an EGL device (egl.device), or the default display;
  // the first EGL device when there is no X11 or Wayland display
  explicit eglDisplay (const OptionsRender &);
  ~eglDisplay ();
  EGLDisplay display = nullptr;
  EGLConfig  config  = nullptr;
  int fd = -1;
  struct gbm_device * gbm = nullptr;
  // Root context, created with the first Batch; every Batch shares its objects with it
  EGLContext root = EGL_NO_CONTEXT;
private:
  void setup ();
};

bool preEGLError ();

// The display of the EGL backend, created when it starts
extern eglDisplay * egl;

class Batch : public Render
{
public:

  explicit Batch (const Options &);

  virtual ~Batch ();

  void shouldClose () override
  {
    close ();
  }

  void run (class Shell * = nullptr) override;

  ContextGuard getContext () override;

  void setOptions (const OptionsRender &) override;

  virtual class Render * clone (bool = true) override;

private:
  explicit Batch () {}
  eglDisplay * egl = nullptr;
  void setup (const Options &);
  EGLContext context = nullptr;
  // Free the scene in the context, then the context
  void destroy ();

};

};
