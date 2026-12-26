#include "glGrib/Batch.h"
#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Scene.h"
#include "glGrib/Clear.h"
#include "glGrib/Container.h"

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

  auto cg = getContext ();

  // Needs a current context, as in Window::create
  glSetupDebug (o.render);

  scene.setup (o);

  reSize (opts.width, opts.height);

  glInit ();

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
  const auto & opts = getOptions ();

  const auto & sopts = scene.getOptions ();

  if (sopts.diff.on)
    {
      if (sopts.diff.path.size () != 2)
        throw std::runtime_error (std::string ("Option --diff.path requires two arguments"));
      auto cont1 = Container::create (sopts.diff.path[0], true);
      auto cont2 = Container::create (sopts.diff.path[1], true);
      cont1->buildIndex ();
      cont2->buildIndex ();

      std::string e;
      int frame = 0;
    
      while (1)
        {
          e = cont1->getNextExt (e);
          if (e == "")
            break;

          if (! cont2->hasExt (e))
            continue;

          auto fopts = sopts.field[0];

          fopts.path.resize (2);
          fopts.path[0] = sopts.diff.path[0] + "%" + e;
          fopts.path[1] = sopts.diff.path[1] + "%" + e;
          fopts.diff.on = true;
          fopts.palette.name = "cold_hot";
          fopts.user_pref.on = false;

          scene.setFieldOptions (0, fopts);

          scene.update ();

          framebuffer (opts.offscreen.format, frame++);
        }  


    }  
  else if (sopts.review.on && sopts.review.path->size ())
    {
      auto cont = Container::create (sopts.review.path, true);
      cont->buildIndex ();
      
      std::string e;
      int frame = 0;
    
      while (1)
        {
          e = cont->getNextExt (e);
          if (e == "")
            break;

          auto fopts = sopts.field[0];

          fopts.path.resize (1);
          fopts.path[0] = sopts.review.path + "%" + e;

          scene.setFieldOptions (0, fopts);

          scene.update ();

          framebuffer (opts.offscreen.format, frame++);
        }  

    }
  else
    {
      // 0 : the whole timeline
      const int frames = opts.offscreen.frames > 0 ? opts.offscreen.frames : scene.getTimelineFrames ();
      for (int i = 0; i < frames; i++)
        {
          scene.update ();
          framebuffer (opts.offscreen.format, i);
        }
    }

  close ();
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
// Destroy the scene *before* the EGL context/display is destroyed
  clear ();
  eglDestroyContext (egl->display, context) || preEGLError ();
}

}
