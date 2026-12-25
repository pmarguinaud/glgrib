// glnoctx.so : LD_PRELOAD library that flags the OpenGL calls made without a current context,
// and counts the objects created and deleted (W13, W14)
//
// Build : g++ -std=c++11 -O1 -fPIC -shared glnoctx.cc -o glnoctx.so -ldl
// Use   : GLNOCTX_OUT=file LD_PRELOAD=glnoctx.so glgrib ...
//
// At exit, it writes to GLNOCTX_OUT (stderr by default) :
//   NOCTX    function count              calls without a current context (GLX or EGL)
//   LIVE     type created deleted        objects of each type
//   READ     count                       glReadPixels calls
// The current context is the one of GLX (GLFW windows) or of EGL (offscreen), asked to the
// libraries already loaded by glgrib.

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <map>
#include <mutex>
#include <string>

namespace
{

std::map<std::string,long> noctx;   // function -> calls without context
std::map<std::string,long> created; // type -> objects created
std::map<std::string,long> deleted; // type -> objects deleted
long reads = 0;
std::mutex mutex;                   // GL calls of the shell thread

template <typename F> F real (const char * name)
{
  void * f = dlsym (RTLD_NEXT, name);
  if (f == nullptr)
    {
      fprintf (stderr, "glnoctx: %s not found\n", name);
      abort ();
    }
  return reinterpret_cast<F> (f);
}

typedef void * (* getcurrent_t) ();

// Current context of the library lib (already loaded), or nullptr
void * current (const char * lib, const char * fun)
{
  void * h = dlopen (lib, RTLD_NOW | RTLD_NOLOAD);
  if (h == nullptr)
    return nullptr;
  void * c = nullptr;
  getcurrent_t f = reinterpret_cast<getcurrent_t> (dlsym (h, fun));
  if (f != nullptr)
    c = f ();
  dlclose (h);
  return c;
}

void check (const char * name)
{
  std::lock_guard<std::mutex> lock (mutex);
  if (current ("libGLX.so.0", "glXGetCurrentContext"))
    return;
  if (current ("libEGL.so.1", "eglGetCurrentContext"))
    return;
  noctx[name]++;
}

void count (std::map<std::string,long> & m, const char * type, GLsizei n, const GLuint * ids)
{
  std::lock_guard<std::mutex> lock (mutex);
  for (GLsizei i = 0; i < n; i++)
    if (ids[i] != 0)
      m[type]++;
}

struct report_t
{
  ~report_t ()
  {
    // Processes without OpenGL (timeout, shells...) do not write
    if (created.empty () && noctx.empty () && (reads == 0))
      return;
    const char * file = getenv ("GLNOCTX_OUT");
    FILE * out = file ? fopen (file, "w") : stderr;
    if (out == nullptr)
      return;
    for (const auto & n : noctx)
      fprintf (out, "NOCTX\t%s\t%ld\n", n.first.c_str (), n.second);
    for (const char * type : {"buffer", "vertexarray", "texture", "framebuffer", "renderbuffer", "program"})
      fprintf (out, "LIVE\t%s\t%ld\t%ld\n", type, created[type], deleted[type]);
    fprintf (out, "READ\t%ld\n", reads);
    if (out != stderr)
      fclose (out);
  }
};

report_t report;

}

#define GEN(fun, type) \
extern "C" void fun (GLsizei n, GLuint * ids) \
{ \
  static auto f = real<void (*) (GLsizei, GLuint *)> (#fun); \
  check (#fun); \
  f (n, ids); \
  count (created, type, n, ids); \
}

#define DEL(fun, type) \
extern "C" void fun (GLsizei n, const GLuint * ids) \
{ \
  static auto f = real<void (*) (GLsizei, const GLuint *)> (#fun); \
  check (#fun); \
  count (deleted, type, n, ids); \
  f (n, ids); \
}

GEN (glGenBuffers, "buffer")
GEN (glGenVertexArrays, "vertexarray")
GEN (glGenTextures, "texture")
GEN (glGenFramebuffers, "framebuffer")
GEN (glGenRenderbuffers, "renderbuffer")
DEL (glDeleteBuffers, "buffer")
DEL (glDeleteVertexArrays, "vertexarray")
DEL (glDeleteTextures, "texture")
DEL (glDeleteFramebuffers, "framebuffer")
DEL (glDeleteRenderbuffers, "renderbuffer")

extern "C" GLuint glCreateProgram ()
{
  static auto f = real<GLuint (*) ()> ("glCreateProgram");
  check ("glCreateProgram");
  GLuint p = f ();
  if (p != 0)
    {
      std::lock_guard<std::mutex> lock (mutex);
      created["program"]++;
    }
  return p;
}

extern "C" void glDeleteProgram (GLuint p)
{
  static auto f = real<void (*) (GLuint)> ("glDeleteProgram");
  check ("glDeleteProgram");
  if (p != 0)
    {
      std::lock_guard<std::mutex> lock (mutex);
      deleted["program"]++;
    }
  f (p);
}

extern "C" void glDeleteShader (GLuint s)
{
  static auto f = real<void (*) (GLuint)> ("glDeleteShader");
  check ("glDeleteShader");
  f (s);
}

extern "C" void glReadPixels (GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void * data)
{
  static auto f = real<void (*) (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)> ("glReadPixels");
  check ("glReadPixels");
  {
    std::lock_guard<std::mutex> lock (mutex);
    reads++;
  }
  f (x, y, w, h, format, type, data);
}
