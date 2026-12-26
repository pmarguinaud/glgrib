// EGL backend, plugin egl.so : Batch, eglDisplay (Backend.h)

#include "glGrib/Backend.h"
#include "glGrib/Batch.h"

#include <gbm.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>

namespace glGrib
{

bool preEGLError ()
{
  const char * m = nullptr;
  EGLint e = eglGetError (); 
  switch (e)
    {
      case EGL_SUCCESS:
        return true;
      case EGL_NOT_INITIALIZED:
        m = "EGL is not initialized, or could not be initialized, for the specified EGL display connection.";
        break;
      case EGL_BAD_ACCESS:
        m = "EGL cannot access a requested resource (for example a context is bound in another thread).";
        break;
      case EGL_BAD_ALLOC:
        m = "EGL failed to allocate resources for the requested operation.";
        break;
      case EGL_BAD_ATTRIBUTE:
        m = "An unrecognized attribute or attribute value was passed in the attribute list.";
        break;
      case EGL_BAD_CONTEXT:
        m = "An EGLContext argument does not name a valid EGL rendering context.";
        break;
      case EGL_BAD_CONFIG:
        m = "An EGLConfig argument does not name a valid EGL frame buffer configuration.";
        break;
      case EGL_BAD_CURRENT_SURFACE:
        m = "The current surface of the calling thread is a window, pixel buffer or pixmap that is no longer valid.";
        break;
      case EGL_BAD_DISPLAY:
        m = "An EGLDisplay argument does not name a valid EGL display connection.";
        break;
      case EGL_BAD_SURFACE:
        m = "An EGLSurface argument does not name a valid surface (window, pixel buffer or pixmap) configured for GL rendering.";
        break;
      case EGL_BAD_MATCH:
        m = "Arguments are inconsistent (for example, a valid context requires buffers not supplied by a valid surface).";
        break;
      case EGL_BAD_PARAMETER:
        m = "One or more argument values are invalid.";
        break;
      case EGL_BAD_NATIVE_PIXMAP:
        m = "A NativePixmapType argument does not refer to a valid native pixmap.";
        break;
      case EGL_BAD_NATIVE_WINDOW:
        m = "A NativeWindowType argument does not refer to a valid native window.";
        break;
      case EGL_CONTEXT_LOST:
        m = "A power management event has occurred. The application must destroy all contexts and reinitialise OpenGL ES state and objects to continue rendering. ";
        break;
    }
  if (m != nullptr)
    printf ("%s\n", m);

  exit (1);
  return false;
}

eglDisplay * egl = nullptr;

eglDisplay::eglDisplay (const OptionsRender & opts)
{
  int idev = opts.egl.device;

  // Without X11 or Wayland display, the default EGL display cannot be initialised
  // (Mesa takes the X11 platform) : take the first device
  if ((idev < 0) && (! opts.egl.gbm.on) && (! getenv ("DISPLAY")) && (! getenv ("WAYLAND_DISPLAY")))
    idev = 0;

  if (opts.egl.gbm.on)
    {
      const std::string & path = opts.egl.gbm.path;

      fd = open (path.c_str (), O_RDWR);
     
      if (fd < 0)
        throw std::runtime_error (std::string ("Cannot open ") + path);
     
      gbm = gbm_create_device (fd);
     
      if (gbm == nullptr)
        throw std::runtime_error (std::string ("Cannot create gbm object"));
     
      display = eglGetPlatformDisplay (EGL_PLATFORM_GBM_MESA, gbm, nullptr);
    }
  else if (idev < 0)
    {
      display = eglGetDisplay (EGL_DEFAULT_DISPLAY); 
    }
  else
    {
      const int mdev = 10;
      EGLDeviceEXT dev[mdev];
      EGLint ndev;
     
      PFNEGLQUERYDEVICESEXTPROC eglQueryDevicesEXT =
        (PFNEGLQUERYDEVICESEXTPROC)
        eglGetProcAddress ("eglQueryDevicesEXT");
     
      eglQueryDevicesEXT (mdev, dev, &ndev);
     
      if (idev >= ndev)
        throw std::runtime_error (std::string ("Device not available"));
     
      PFNEGLGETPLATFORMDISPLAYEXTPROC eglGetPlatformDisplayEXT =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)
        eglGetProcAddress ("eglGetPlatformDisplayEXT");
     
      display = eglGetPlatformDisplayEXT (EGL_PLATFORM_DEVICE_EXT, dev[idev], nullptr);
    }
  setup ();
}

void eglDisplay::setup ()
{
  display || preEGLError ();

  eglInitialize (display, nullptr, nullptr) || preEGLError ();

  // Rendering goes to framebuffer objects, without surface : any surface type will do
  // (EGL_SURFACE_TYPE defaults to EGL_WINDOW_BIT, which device displays do not have)
  const EGLint cfgAttr[] = 
  {
    EGL_SURFACE_TYPE, 0,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
    EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 8, EGL_NONE
  };

  EGLint numConfig;

  eglChooseConfig (display, cfgAttr, &config, 1, &numConfig) || preEGLError ();

  if (numConfig < 1)
    throw std::runtime_error (std::string ("No suitable EGL configuration"));

  eglBindAPI (EGL_OPENGL_API) || preEGLError ();

}

eglDisplay::~eglDisplay ()
{
  if (display && (root != EGL_NO_CONTEXT))
    {
      eglMakeCurrent (display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      eglDestroyContext (display, root);
    }
  if (display)
    eglTerminate (display);
  if (gbm)
    gbm_device_destroy (gbm);
  if (fd >= 0)
    ::close (fd);
}


namespace
{

class BackendEGL : public Backend
{
public:
  // glSetupDebug is called by Batch, once its context is current
  bool start (const OptionsRender & opts, bool) override
  {
    egl = new eglDisplay (opts);
    return true;
  }
  void stop () override
  {
    delete egl;
    egl = nullptr;
  }
  Render * createRender (const Options & opts) override
  {
    return new Batch (opts);
  }
  bool isInteractive () const override
  {
    return false;
  }
  void makeRootCurrent () override
  {
    if (egl && (egl->root != EGL_NO_CONTEXT))
      eglMakeCurrent (egl->display, EGL_NO_SURFACE, EGL_NO_SURFACE, egl->root) || preEGLError ();
  }
};

}

}

const int glgrib_backend_abi = glGrib::backendABI;

glGrib::Backend * glgrib_backend_create ()
{
  return new glGrib::BackendEGL ();
}
