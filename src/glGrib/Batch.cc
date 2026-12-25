#include "glGrib/Batch.h"
#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Scene.h"
#include "glGrib/Clear.h"

#include <iostream>
#include <stdexcept>

#include <string.h>

namespace glGrib
{

namespace
{

int idcount = 0;

}

Batch::Batch (const Options & o) : Render::Render (o)
{
  setup (o, EGL_NO_CONTEXT);
}

void Batch::setup (const Options & o, EGLContext c)
{
  opts = o.render;

  egl = glGrib::egl;

  auto version = getOpenGLVersion (opts.opengl.version);

  const EGLint ctxAttr[] = 
  {
    EGL_CONTEXT_MAJOR_VERSION, version.major,
    EGL_CONTEXT_MINOR_VERSION, version.minor,
    EGL_CONTEXT_OPENGL_DEBUG, opts.debug.on ? EGL_TRUE : EGL_FALSE,
    EGL_NONE
  };

  context = eglCreateContext (egl->display, egl->config, c, ctxAttr); 
  context || preEGLError ();

  glContextCreated ();

  try
    {
      auto cg = getContext ();

      // Needs a current context, as in Window::create
      glSetupDebug (o.render);

      scene.setup (o);

      reSize (opts.width, opts.height);

      glInit ();
    }
  catch (...)
    {
      // ~Batch is not called
      destroy ();
      throw;
    }

  id_ = idcount++;

}

Batch::ContextGuard Batch::getContext () 
{
  Batch::ContextGuard cg;
  eglMakeCurrent (egl->display, nullptr, nullptr, context) || preEGLError ();
  return cg;
}

void Batch::run (Shell * shell)
{
  // Review, diff or frames of the scene, as WindowOffscreen (GLFW)
  renderOffscreen ();
}

void Batch::setOptions (const OptionsRender & o) 
{
  if ((o.width != opts.width) || (o.height != opts.height))
    reSize (o.width, o.height);
}


class Render * Batch::clone (bool deep) 
{
  cloned = false;

  Options opts; 

  opts.render = this->opts;

  Batch * batch = new Batch ();

  batch->egl = egl;
  batch->setup (opts, context);

  if (deep)
    batch->scene = scene;
  
  return batch;
}

Batch::~Batch ()
{
  destroy ();
}

void Batch::destroy ()
{
  if (context == nullptr)
    return;
// Destroy the scene *before* the EGL context/display is destroyed, in this context; 
// the shared objects with the last context
  {
    auto cg = getContext ();
    clear ();
    glContextDestroyed ();
  }
  // A context stays alive while it is current
  if (eglGetCurrentContext () == context)
    eglMakeCurrent (egl->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT) || preEGLError ();
  eglDestroyContext (egl->display, context) || preEGLError ();
  context = nullptr;
}

}
