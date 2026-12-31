#include "glGrib/Png.h"
#include "glGrib/Render.h"
#include "glGrib/Container.h"
#include "glGrib/Clear.h"
#include "glGrib/OpenGL.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdexcept>

namespace glGrib
{

namespace
{

void replace (std::string & fmt, const std::string & K, const std::string & V)
{
  for (int i = 0; ; i++)
    {
      size_t pos = fmt.find (K, i);
      if (pos == std::string::npos)
        break;
      i = pos + V.length ();
      fmt.replace (pos, K.length (), V);
    }
}

void cleanup (std::string & str, char r)
{
  for (size_t i = 0; i < str.size (); i++)
    if ((str[i] == ' ') || (str[i] == '/'))
      str[i] = r;
}

// The options different from the defaults, quoted : they can be given again to glgrib
const std::string getOptionsString (Options opts0)
{
  Options opts1;
  return opts0.asOption (opts1);
}

}

Render::Render (const Options & opts)
{
}

void Render::reSize (int w, int h)
{
  opts.width = w;
  opts.height = h;
  auto cg = getContext ();
  glViewport (0, 0, opts.width, opts.height);
  scene.setViewport (opts.width, opts.height);
}

void Render::clear ()
{
  // The context of the render is current
  cleared = false;
  scene.clear ();
  deleteOffscreen ();
}

void Render::snapshot (const std::string & format, int frame)
{
  const auto & opts = getOptions ();

  BufferPtr<unsigned char> rgb (opts.width * opts.height * 3);

  // Rows are packed : GL_PACK_ALIGNMENT is 1 (glInit)
  glReadPixels (0, 0, opts.width, opts.height, GL_RGB, GL_UNSIGNED_BYTE, &rgb[0]);


  // %N  -> frame number (offscreen), or snapshot_cnt
  // %D  -> date
  // %F  -> Field name

  const OptionDate * date = getScene ().getDate ();
  std::string dstr = date ? date->asString () : "";
  std::string fnam = getScene ().getCurrentFieldName ();

  cleanup (dstr, ':');
  cleanup (fnam, '_');

  std::string fmt = format;

  replace (fmt, "%D", dstr);
  replace (fmt, "%F", fnam);

  std::vector<int> posN;
  for (int i = 0; ; i++)
    {
      size_t pos = fmt.find ("%N", i);
      if (pos == std::string::npos)
        break;
      posN.push_back (pos);
      i = pos + 1;
    }
  
  std::string filename;

  int * snapshot_cnt = &getSnapshotCnt ();

  if ((posN.size () > 0) && (frame >= 0))
    {
      // Offscreen : the frame number, files overwritten
      char cnt[16];
      sprintf (cnt, "%4.4d", frame);
      filename = fmt;
      for (int i = posN.size () - 1; i >= 0; i--)
        filename.replace (posN[i], 2, std::string (cnt));
    }
  else if (posN.size () > 0)
    {
      // Snapshots taken by hand : the first name of a file that does not exist
      while (1)
        {
          struct stat st;
          char cnt[16];
      
          sprintf (cnt, "%4.4d", *snapshot_cnt);
      
          filename = fmt;
      
          for (int i = posN.size () - 1; i >= 0; i--)
            filename.replace (posN[i], 2, std::string (cnt));
      
          if (stat (filename.c_str (), &st) < 0)
            break;
          else
            (*snapshot_cnt)++;
        }
      (*snapshot_cnt)++;
    }
  else
    {
      filename = fmt;
    }

  const std::string options = getOptionsString (getScene ().getOptions ());
  
  WritePng (filename, opts.width, opts.height, rgb, options, opts.offscreen.metadata.on);
}

void Render::deleteOffscreen ()
{
  auto & o = offscreen;
  if (! o.ready)
    return;
  if (o.fbRead != o.fbDraw)
    {
      glDeleteFramebuffers (1, &o.fbRead);
      glDeleteTextures (1, &o.texRead);
    }
  glDeleteRenderbuffers (1, &o.rbDraw);
  glDeleteTextures (1, &o.texDraw);
  glDeleteFramebuffers (1, &o.fbDraw);
  o = offscreen_t ();
}

void Render::createOffscreen ()
{
  const auto & opts = getOptions ();
  auto & o = offscreen;

  const int samples = opts.antialiasing.on ? opts.antialiasing.samples : 0;

  // Kept from frame to frame, unless the size or the antialiasing change
  if (o.ready && (o.width == opts.width) && (o.height == opts.height) && (o.samples == samples))
    return;

  deleteOffscreen ();

  o.width = opts.width;
  o.height = opts.height;
  o.samples = samples;
  o.ready = true;

  if (samples > 0)
    {
      // Multisample framebuffer, resolved into a second framebuffer by glBlitFramebuffer
      glGenFramebuffers (1, &o.fbDraw);
      glBindFramebuffer (GL_FRAMEBUFFER, o.fbDraw);

      glGenTextures (1, &o.texDraw);
      glBindTexture (GL_TEXTURE_2D_MULTISAMPLE, o.texDraw);
      glTexImage2DMultisample (GL_TEXTURE_2D_MULTISAMPLE, samples, 
                               GL_RGB, opts.width, opts.height, GL_TRUE);
      glBindTexture (GL_TEXTURE_2D_MULTISAMPLE, 0);
      glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, 
                              GL_TEXTURE_2D_MULTISAMPLE, o.texDraw, 0);

      glGenRenderbuffers (1, &o.rbDraw);
      glBindRenderbuffer (GL_RENDERBUFFER, o.rbDraw);
      glRenderbufferStorageMultisample (GL_RENDERBUFFER, samples, 
                                        GL_DEPTH24_STENCIL8, opts.width, opts.height);
      glBindRenderbuffer (GL_RENDERBUFFER, 0);
      glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, 
                                 GL_RENDERBUFFER, o.rbDraw);

      bool complete = glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

      glGenFramebuffers (1, &o.fbRead);
      glBindFramebuffer (GL_FRAMEBUFFER, o.fbRead);

      glGenTextures (1, &o.texRead);
      glBindTexture (GL_TEXTURE_2D, o.texRead);
      glTexImage2D (GL_TEXTURE_2D, 0, GL_RGB, opts.width, opts.height, 
                    0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glBindTexture (GL_TEXTURE_2D, 0);
      glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, 
                              GL_TEXTURE_2D, o.texRead, 0);	

      complete = complete && (glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

      glBindFramebuffer (GL_FRAMEBUFFER, 0);

      if (! complete)
        {
          deleteOffscreen ();
          throw std::runtime_error (std::string ("Framebuffer is not complete"));
        }
    }
  else
    {
      glGenFramebuffers (1, &o.fbDraw);
      glBindFramebuffer (GL_FRAMEBUFFER, o.fbDraw);
     
      glGenTextures (1, &o.texDraw);
      glBindTexture (GL_TEXTURE_2D, o.texDraw);
      glTexImage2D (GL_TEXTURE_2D, 0, GL_RGB, opts.width, 
                    opts.height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glBindTexture (GL_TEXTURE_2D, 0);
      glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, 
                              GL_TEXTURE_2D, o.texDraw, 0);
     
      glGenRenderbuffers (1, &o.rbDraw);
      glBindRenderbuffer (GL_RENDERBUFFER, o.rbDraw);
      glRenderbufferStorage (GL_RENDERBUFFER, GL_DEPTH32F_STENCIL8, 
                             opts.width, opts.height); 
      glBindRenderbuffer (GL_RENDERBUFFER, 0);
      glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, 
                                 GL_RENDERBUFFER, o.rbDraw); 

      o.fbRead = o.fbDraw;
   
      bool complete = glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

      glBindFramebuffer (GL_FRAMEBUFFER, 0);

      if (! complete)
        {
          deleteOffscreen ();
          throw std::runtime_error (std::string ("Framebuffer is not complete"));
        }
    }
}

void Render::framebuffer (const std::string & format, int frame)
{
  const auto & opts = getOptions ();

  // An image written has the lines of its view : the reads running are waited for
  getScene ().collectLines (true);

  createOffscreen ();

  const auto & o = offscreen;

  glBindFramebuffer (GL_FRAMEBUFFER, o.fbDraw);
   
  getScene ().render ();

  if (o.fbRead != o.fbDraw)
    {
      glBindFramebuffer (GL_READ_FRAMEBUFFER, o.fbDraw);
      glBindFramebuffer (GL_DRAW_FRAMEBUFFER, o.fbRead);
      glBlitFramebuffer (0, 0, opts.width, opts.height, 0, 0, opts.width, opts.height, 
                         GL_COLOR_BUFFER_BIT, GL_NEAREST);
      glBindFramebuffer (GL_FRAMEBUFFER, o.fbRead);
    }
   
  snapshot (format, frame);

  glBindFramebuffer (GL_FRAMEBUFFER, 0);

  glCheck ("frame");
}

void Render::destroyScene ()
{
  auto cg = getContext ();
  deleteOffscreen ();
  // Delete the GL objects of the scene, in its context
  glGrib::clear (scene);
}

// Offscreen rendering, with EGL (Batch) or a hidden GLFW window (WindowOffscreen) : 
// the fields of a review or of a diff, or offscreen.frames images of the scene; the
// caller holds the context
void Render::renderOffscreen ()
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

      int frame = 0;

      // Walk the first file by position
      for (size_t rank = 0; rank < cont1->size (); rank++)
        {
          const std::string & e = cont1->getExt (rank);

          // The same field in the second file, at its own step and date
          const std::string e2 = cont2->diffExt (*cont1, e);
          if (e2 == "")
            continue;

          auto fopts = sopts.field[0];

          fopts.path.resize (2);
          fopts.path[0] = sopts.diff.path[0] + "%" + e;
          fopts.path[1] = sopts.diff.path[1] + "%" + e2;
          fopts.diff.on = true;
          fopts.palette.name = "cold_hot";
          fopts.user_pref.on = false;

          scene.setFieldOptions (0, fopts);

          scene.update ();

          framebuffer (opts.offscreen.format, frame++);
        }  

      if (frame == 0)
        throw std::runtime_error (std::string ("No common field in ") + sopts.diff.path[0] 
                                + " and " + sopts.diff.path[1]);
    }  
  else if (sopts.review.on)
    {
      if (sopts.review.path->size () == 0)
        throw std::runtime_error (std::string ("Option --review.path is required"));
      auto cont = Container::create (sopts.review.path, true);
      cont->buildIndex ();
      if (cont->size () == 0)
        throw std::runtime_error (cont->noField ());
      
      int frame = 0;

      // Walk the file by position
      for (size_t rank = 0; rank < cont->size (); rank++)
        {
          const std::string & e = cont->getExt (rank);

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

}
