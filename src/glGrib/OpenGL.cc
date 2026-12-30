#include "glGrib/OpenGL.h"
#include "glGrib/Backend.h"
#include "glGrib/Png.h"
#include "glGrib/Program.h"
#include "glGrib/Geometry.h"
#include "glGrib/Font.h"

#include <iostream>
#include <stdlib.h>
#include <map>
#include <cmath>
#include <algorithm>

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
  // At equal depth, the last object drawn wins (Scene::render draws in a stable order)
  glDepthFunc (GL_LEQUAL);
  glEnable (GL_MULTISAMPLE);
  // Rows of images are packed (eg 3 * width bytes for RGB), not aligned on 4 bytes
  glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei (GL_PACK_ALIGNMENT, 1);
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

void OpenGLTexture::setWrap (GLint wrap_s, GLint wrap_t)
{
  glBindTexture (GL_TEXTURE_2D, id_);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_s);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_t);
  glBindTexture (GL_TEXTURE_2D, 0);
}

void OpenGLTexture::generateMipmap ()
{
  glBindTexture (GL_TEXTURE_2D, id_);
  glGenerateMipmap (GL_TEXTURE_2D);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);

  // Anisotropic filtering, if available : without it, the texture is blurred
  // where it is seen at a grazing angle (limb of the globe)
  static int anisotropic = -1;
  if (anisotropic < 0)
    {
      anisotropic = 0;
      GLint n = 0;
      glGetIntegerv (GL_NUM_EXTENSIONS, &n);
      for (GLint i = 0; i < n; i++)
        {
          const std::string ext = reinterpret_cast<const char *> (glGetStringi (GL_EXTENSIONS, i));
          if ((ext == "GL_EXT_texture_filter_anisotropic") || (ext == "GL_ARB_texture_filter_anisotropic"))
            anisotropic = 1;
        }
    }
  if (anisotropic)
    {
      GLfloat amax = 1.0f;
      glGetFloatv (GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &amax);
      glTexParameterf (GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min (amax, 16.0f));
    }
  glBindTexture (GL_TEXTURE_2D, 0);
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

  // V is a float : 4.6 is 4.5999999, and the minor version has one digit
  version.major = static_cast<int> (std::lround (10.0f * V)) / 10;
  version.minor = static_cast<int> (std::lround (10.0f * V)) % 10;

  return version;
}

void glCheckVersion (const OptionsRender & opts)
{
  // glgrib needs OpenGL 4.5 core (direct state access, #version 440 shaders)
  const int needMajor = 4, needMinor = 5;
  auto version = getOpenGLVersion (opts.opengl.version);
  GLint major = 0, minor = 0, profile = 0;
  glGetIntegerv (GL_MAJOR_VERSION, &major);
  glGetIntegerv (GL_MINOR_VERSION, &minor);
  glGetIntegerv (GL_CONTEXT_PROFILE_MASK, &profile);

  auto lower = [major, minor] (int M, int m) 
  { 
    return (major < M) || ((major == M) && (minor < m)); 
  };

  const std::string got = std::to_string (major) + "." + std::to_string (minor);

  if (lower (version.major, version.minor))
    throw std::runtime_error ("OpenGL " + std::to_string (version.major) + "." + std::to_string (version.minor)
                            + " was asked for, the context has version " + got);

  if (lower (needMajor, needMinor) || (! (profile & GL_CONTEXT_CORE_PROFILE_BIT)))
    throw std::runtime_error ("glgrib needs OpenGL " + std::to_string (needMajor) + "." + std::to_string (needMinor)
                            + " core profile, the context has version " + got 
                            + ((profile & GL_CONTEXT_CORE_PROFILE_BIT) ? "" : " (not a core profile)"));

  // Limits needed by the shaders : binding points of shader_storage_buffer blocks 
  // (highest : isofill_patterns_idx), storage blocks per stage (SCALAR.vs, COLORBAR.fs, PARTICLE_UPDATE.cs, ...)
  struct
  {
    GLenum pname;
    const char * name;
    GLint need;
  } limits[] = 
  {
    {GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,  "GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS",  15},
    {GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS,    "GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS",     3},
    {GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS,  "GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS",   4},
    {GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS,   "GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS",    4},
    {GL_MAX_COMBINED_SHADER_STORAGE_BLOCKS,  "GL_MAX_COMBINED_SHADER_STORAGE_BLOCKS",   5},
  };

  for (const auto & l : limits)
    {
      GLint value = 0;
      glGetIntegerv (l.pname, &value);
      if (value < l.need)
        throw std::runtime_error (std::string ("The OpenGL driver is too old or too limited : ") + l.name 
                                + " is " + std::to_string (value) + ", glgrib needs " + std::to_string (l.need));
    }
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

// Errors are checked by glCheck with render.debug.on only
bool checkErrors = false;

#define GLMESS(x) case GL_##x: return #x
const char * errorName (GLenum err)
{
  switch (err)
    {
      GLMESS (INVALID_ENUM); GLMESS (INVALID_VALUE); GLMESS (INVALID_OPERATION);
      GLMESS (STACK_OVERFLOW); GLMESS (STACK_UNDERFLOW); GLMESS (OUT_OF_MEMORY);
      GLMESS (INVALID_FRAMEBUFFER_OPERATION);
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
  // No GL call is allowed here : the program is the last one Program::use was called for
  fprintf (stderr, "%-20s | %-20s | %-30s | %10d | %-20s | %s\n", debugSource (source),
           debugSeverity (severity), debugType (type), id, Program::getCurrentName ().c_str (), message);
}

void glCheck (const std::string & where)
{
  if (! checkErrors)
    return;
  std::string mess;
  for (GLenum err = glGetError (); err != GL_NO_ERROR; err = glGetError ())
    mess += std::string (mess.empty () ? "" : ", ") + errorName (err);
  if (! mess.empty ())
    throw std::runtime_error ("OpenGL error " + mess + " in " + where);
}

bool glDebugOn ()
{
  return checkErrors;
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
#undef pp
     // GL_EXTENSIONS is not a valid name for glGetString in a core profile
     GLint n = 0;
     glGetIntegerv (GL_NUM_EXTENSIONS, &n);
     std::string ext;
     for (GLint i = 0; i < n; i++)
       ext += std::string (i == 0 ? "" : " ") + reinterpret_cast<const char *> (glGetStringi (GL_EXTENSIONS, i));
     printf ("%-40s : %s\n", "GL_EXTENSIONS", ext.c_str ());
     // Before the messages of the debug output, on stderr
     fflush (stdout);
   }   
  if (opts.debug.on)
   {   
     // Mesa enables the debug output even without the debug flag of the context
     glEnable (GL_DEBUG_OUTPUT);
     glEnable (GL_DEBUG_OUTPUT_SYNCHRONOUS); 
     glDebugMessageCallback (debugCallback, nullptr);
     glDebugMessageControl (GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
     checkErrors = true;
   }   

}

void glStart (const OptionsRender & opts)
{
  startBackend (opts);
  if (opts.debug.on || opts.info.on)
    printf ("%-40s : %s\n", "backend", getBackendName ().c_str ());
}

OpenGLElements::OpenGLElements (std::initializer_list<std::vector<unsigned int>> lists)
{
  offset.push_back (0);
  for (const auto & l : lists)
    {
      ind.insert (ind.end (), l.begin (), l.end ());
      offset.push_back (ind.size ());
    }
}

void OpenGLElements::bind () const
{
  if (! buffer)
    buffer = OpenGLBufferPtr<unsigned int> (ind.size (), ind.data ());
  buffer->bind (GL_ELEMENT_ARRAY_BUFFER);
}

void OpenGLElements::draw (GLenum mode, int k) const
{
  glDrawElements (mode, offset[k+1] - offset[k], GL_UNSIGNED_INT, 
                  reinterpret_cast<const void *> (offset[k] * sizeof (unsigned int)));
}

void OpenGLElements::drawInstanced (GLenum mode, GLsizei count, int k, GLuint baseInstance) const
{
  const void * start = reinterpret_cast<const void *> (offset[k] * sizeof (unsigned int));
  if (baseInstance == 0)
    glDrawElementsInstanced (mode, offset[k+1] - offset[k], GL_UNSIGNED_INT, start, count);
  else
    glDrawElementsInstancedBaseInstance (mode, offset[k+1] - offset[k], GL_UNSIGNED_INT, start, count, baseInstance);
}

void glStop ()
{
  // The objects of the caches are deleted in the root context, with which every
  // context shares its objects
  if (getBackend () != nullptr)
    getBackend ()->makeRootCurrent ();
  Geometry::clearCache ();
  Font::clearCache ();
  Program::clearCache ();
  stopBackend ();
}

}
