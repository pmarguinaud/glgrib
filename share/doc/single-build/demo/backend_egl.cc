// EGL backend, plugin egl.so : a context without surface and a framebuffer object (glGrib's Batch
// and eglDisplay). The display is chosen at run time, GBM included : today glGrib
// chooses GBM at compile time (GLGRIB_USE_GBM).

#include "gl.h"
#include "demo.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <gbm.h>

#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace demo
{

namespace
{

void check (bool ok, const char * what)
{
  if (! ok)
    {
      char m[128];
      snprintf (m, sizeof (m), "%s failed, EGL error 0x%x", what, eglGetError ());
      throw std::runtime_error (m);
    }
}

class BackendEGL : public Backend
{
public:
  explicit BackendEGL (const Options & o) : opts (o) {}
  void setup ();
  ~BackendEGL ();
  void run () override;
private:
  Options opts;
  std::string kind;
  int fd = -1;
  gbm_device * gbm = nullptr;
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLContext context = EGL_NO_CONTEXT;
};

void BackendEGL::setup ()
{
  // Without X11 or Wayland, EGL_DEFAULT_DISPLAY cannot be initialised (Mesa
  // takes the X11 platform) : take the first device instead
  if ((opts.eglDevice < 0) && opts.eglGbm.empty ()
   && (! getenv ("DISPLAY")) && (! getenv ("WAYLAND_DISPLAY")))
    opts.eglDevice = 0;

  if (! opts.eglGbm.empty ())
    {
      // A DRM render node, through GBM
      fd = open (opts.eglGbm.c_str (), O_RDWR);
      if (fd < 0)
        throw std::runtime_error ("Cannot open " + opts.eglGbm);
      gbm = gbm_create_device (fd);
      check (gbm != nullptr, "gbm_create_device");
      display = eglGetPlatformDisplay (EGL_PLATFORM_GBM_KHR, gbm, nullptr);
      kind = "GBM " + opts.eglGbm;
    }
  else if (opts.eglDevice >= 0)
    {
      // A device listed by EGL_EXT_device_enumeration (eg a GPU of a headless node)
      auto eglQueryDevicesEXT = (PFNEGLQUERYDEVICESEXTPROC) eglGetProcAddress ("eglQueryDevicesEXT");
      check (eglQueryDevicesEXT != nullptr, "eglGetProcAddress (eglQueryDevicesEXT)");
      const int mdev = 16;
      EGLDeviceEXT dev[mdev];
      EGLint ndev;
      check (eglQueryDevicesEXT (mdev, dev, &ndev), "eglQueryDevicesEXT");
      if (opts.eglDevice >= ndev)
        throw std::runtime_error ("EGL device " + std::to_string (opts.eglDevice)
                                + " not available, " + std::to_string (ndev) + " device(s)");
      display = eglGetPlatformDisplay (EGL_PLATFORM_DEVICE_EXT, dev[opts.eglDevice], nullptr);
      kind = "device " + std::to_string (opts.eglDevice) + "/" + std::to_string (ndev);
    }
  else
    {
      display = eglGetDisplay (EGL_DEFAULT_DISPLAY);
      kind = "default display";
    }

  check (display != EGL_NO_DISPLAY, "eglGetDisplay");
  EGLint major, minor;
  check (eglInitialize (display, &major, &minor), "eglInitialize");
  check (eglBindAPI (EGL_OPENGL_API), "eglBindAPI");

  // EGL_SURFACE_TYPE defaults to EGL_WINDOW_BIT, which device displays do not
  // offer; there is no surface, so any surface type will do
  const EGLint cfgAttr[] =
  {
    EGL_SURFACE_TYPE, 0,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 8,
    EGL_NONE
  };
  EGLConfig config;
  EGLint n;
  check (eglChooseConfig (display, cfgAttr, &config, 1, &n) && (n > 0), "eglChooseConfig");

  const EGLint ctxAttr[] =
  {
    EGL_CONTEXT_MAJOR_VERSION, 3,
    EGL_CONTEXT_MINOR_VERSION, 3,
    EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
    EGL_CONTEXT_OPENGL_DEBUG, opts.debug ? EGL_TRUE : EGL_FALSE,
    EGL_NONE
  };
  context = eglCreateContext (display, config, EGL_NO_CONTEXT, ctxAttr);
  check (context != EGL_NO_CONTEXT, "eglCreateContext");

  // No surface (EGL_KHR_surfaceless_context) : rendering goes to a framebuffer object
  check (eglMakeCurrent (display, EGL_NO_SURFACE, EGL_NO_SURFACE, context), "eglMakeCurrent");

  printf ("EGL        : %s %s, %s, EGL %d.%d\n", eglQueryString (display, EGL_VENDOR),
          eglQueryString (display, EGL_VERSION), kind.c_str (), major, minor);
}

BackendEGL::~BackendEGL ()
{
  if (display != EGL_NO_DISPLAY)
    {
      eglMakeCurrent (display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      if (context != EGL_NO_CONTEXT)
        eglDestroyContext (display, context);
      eglTerminate (display);
    }
  if (gbm)
    gbm_device_destroy (gbm);
  if (fd >= 0)
    close (fd);
}

void BackendEGL::run ()
{
  printInfo ("egl");
  Scene scene (opts);
  runOffscreen (opts, scene);
}

}

}

// Plugin entry points (demo.h)
const int demo_backend_abi = demo::backendABI;

demo::Backend * demo_backend_create (const demo::Options & opts)
{
  using namespace demo;
  std::unique_ptr<BackendEGL> b (new BackendEGL (opts));
  b->setup ();
  return b.release ();
}
