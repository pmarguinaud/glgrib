#include "glGrib/Batch.h"
#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Scene.h"
#include "glGrib/Clear.h"
#include "glGrib/Container.h"

#include <iostream>
#include <stdexcept>

#include <string.h>
#include <stdio.h>

namespace glGrib
{

namespace
{

int idcount = 0;

}

Batch::Batch (const Options & o) : Render::Render (o)
{
  setup (o);
}

void Batch::setup (const Options & o)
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

  // All contexts share their objects with the root context, so that the caches
  // of programs, geometries and fonts are right in every context
  if (egl->root == EGL_NO_CONTEXT)
    {
      egl->root = eglCreateContext (egl->display, egl->config, EGL_NO_CONTEXT, ctxAttr);
      if (egl->root == EGL_NO_CONTEXT)
        {
          // preEGLError prints the EGL error and exits
          fprintf (stderr, "Cannot create an OpenGL %d.%d context\n", version.major, version.minor);
          preEGLError ();
        }
    }

  context = eglCreateContext (egl->display, egl->config, egl->root, ctxAttr); 

  if (context == EGL_NO_CONTEXT)
    {
      // preEGLError prints the EGL error and exits
      fprintf (stderr, "Cannot create an OpenGL %d.%d context\n", version.major, version.minor);
      preEGLError ();
    }

  auto cg = getContext ();

  // Needs a current context, as in Window::create
  glSetupDebug (o.render);
  glCheckVersion (o.render);

  // Before the textures of the scene are created (pixel alignment)
  glInit ();

  scene.setup (o);

  reSize (opts.width, opts.height);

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
  auto cg = getContext ();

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

          framebuffer (opts.offscreen.format);
        }  


    }  
  else if (sopts.review.on && sopts.review.path->size ())
    {
      auto cont = Container::create (sopts.review.path, true);
      cont->buildIndex ();
      
      std::string e;
    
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

          framebuffer (opts.offscreen.format);
        }  

    }
  else
    {
      for (int i = 0; i < opts.offscreen.frames; i++)
        {
          scene.update ();
          framebuffer (opts.offscreen.format);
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
  batch->setup (opts);

  if (deep)
    batch->scene = scene;
  
  return batch;
}

Batch::~Batch ()
{
  // The context current before, if not this one, is current again afterwards
  EGLContext current = eglGetCurrentContext ();

  // Destroy the scene *before* the EGL context/display is destroyed, in its context
  destroyScene ();

  if ((current != EGL_NO_CONTEXT) && (current != context))
    eglMakeCurrent (egl->display, EGL_NO_SURFACE, EGL_NO_SURFACE, current) || preEGLError ();
  else
    eglMakeCurrent (egl->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT) || preEGLError ();

  eglDestroyContext (egl->display, context) || preEGLError ();
}

}
