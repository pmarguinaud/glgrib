#include "glGrib/OpenGL.h"
#include "glGrib/Backend.h"
#include "glGrib/Png.h"
#include "glGrib/Program.h"
#include "glGrib/Geometry.h"
#include "glGrib/Font.h"

#include <iostream>
#include <stdlib.h>

namespace glGrib
{

void glInit ()
{
  glClearColor (0.0f, 0.0f, 0.0f, 0.0f);
  glEnable (GL_DEPTH_TEST);
  glEnable (GL_BLEND);
  glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glCullFace (GL_BACK);
  glFrontFace (GL_CCW);
  glEnable (GL_CULL_FACE);
  glDepthFunc (GL_LESS); 
  glEnable (GL_MULTISAMPLE);
}

void OpenGLTexture::init
    (int width, int height, const void * data, GLint internalformat, GLint format)
{
  glGenTextures (1, &id_);
  glBindTexture (GL_TEXTURE_2D, id_);

  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);    
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  glTexImage2D (GL_TEXTURE_2D, 0, internalformat, width, height, 
                0, format, GL_UNSIGNED_BYTE, data); 
  glBindTexture (GL_TEXTURE_2D, 0); 
  allocated_ = true;
}

OpenGLTexture::~OpenGLTexture ()
{
  if (allocated_)
    glDeleteTextures (1, &id_);
  allocated_ = false;
}

template <> GLenum getOpenGLType<unsigned char > () { return GL_UNSIGNED_BYTE ; }
template <> GLenum getOpenGLType<unsigned short> () { return GL_UNSIGNED_SHORT; }
template <> GLenum getOpenGLType<unsigned int  > () { return GL_UNSIGNED_INT  ; }
template <> GLenum getOpenGLType<float         > () { return GL_FLOAT         ; }

const OpenGLVersion getOpenGLVersion (float V)
{
  OpenGLVersion version;

  version.major = static_cast<int> (V);

  int v = 1000.0f * (V - static_cast<float> (version.major));

  while (v && (v % 10 == 0))
    v /= 10;

  version.minor = static_cast<int> (v);  

  return version;
}


namespace
{

#define GLMESS(x) case GL_DEBUG_SOURCE_##x: return #x
const char * debugSource (unsigned int source)
{
  switch (source)
    {
      GLMESS (API); GLMESS (WINDOW_SYSTEM); GLMESS (SHADER_COMPILER);
      GLMESS (THIRD_PARTY); GLMESS (APPLICATION); GLMESS (OTHER);
    }
  return "UNKNOWN";
}
#undef GLMESS

#define GLMESS(x) case GL_DEBUG_TYPE_##x: return #x
const char * debugType (unsigned int type)
{
  switch (type)
    {
      GLMESS (ERROR); GLMESS (DEPRECATED_BEHAVIOR); GLMESS (UNDEFINED_BEHAVIOR);
      GLMESS (PORTABILITY); GLMESS (PERFORMANCE); GLMESS (MARKER);
      GLMESS (PUSH_GROUP); GLMESS (POP_GROUP); GLMESS (OTHER);
    }
  return "UNKNOWN";
}
#undef GLMESS

#define GLMESS(x) case GL_DEBUG_SEVERITY_##x: return #x
const char * debugSeverity (unsigned int severity)
{
  switch (severity)
    {
      GLMESS (HIGH); GLMESS (MEDIUM);
      GLMESS (LOW); GLMESS (NOTIFICATION);
    }
  return "UNKNOWN";
}
#undef GLMESS

}

void APIENTRY debugCallback 
  (unsigned int source, unsigned int type, GLuint id, unsigned int severity, 
   int length, const char * message, const void * data)
{
  // ignore non-significant error/warning codes
  if (id == 131169 || id == 131185 || id == 131218 || id == 131204)
    return;
  printf ("%-20s | %-20s | %-30s | %10d | %s\n", debugSource (source),
          debugSeverity (severity), debugType (type), id, message);
}

void glSetupDebug (const OptionsRender & opts)
{
  if (opts.debug.on || opts.info.on)
   {   
#define pp(x) \
     printf ("%-40s : %s\n", #x, glGetString (x));
     pp (GL_VENDOR);
     pp (GL_RENDERER);
     pp (GL_VERSION); 
     pp (GL_SHADING_LANGUAGE_VERSION);
     pp (GL_EXTENSIONS);
#undef pp
   }   
  if (opts.debug.on)
   {   
     GLint flags; 
     glGetIntegerv (GL_CONTEXT_FLAGS, &flags);
     if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
       {
         glEnable (GL_DEBUG_OUTPUT);
         glEnable (GL_DEBUG_OUTPUT_SYNCHRONOUS); 
         glDebugMessageCallback (debugCallback, nullptr);
         glDebugMessageControl (GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
       }
   }   

}

void glStart (const OptionsRender & opts)
{
  startBackend (opts);
  if (opts.debug.on || opts.info.on)
    printf ("%-40s : %s\n", "backend", getBackendName ().c_str ());
}

void glStop ()
{
  Geometry::clearCache ();
  Font::clearCache ();
  Program::clearCache ();
  stopBackend ();
}

}
