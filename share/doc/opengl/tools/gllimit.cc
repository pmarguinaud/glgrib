// LD_PRELOAD shim : glGetIntegerv returns GLLIMIT_VALUE for the enum GLLIMIT_PNAME
// (decimal or 0x hexadecimal), to simulate an old or limited OpenGL driver
// g++ -fPIC -shared gllimit.cc -o gllimit.so -ldl

#include <GL/gl.h>
#include <dlfcn.h>
#include <stdlib.h>

extern "C"
void glGetIntegerv (GLenum pname, GLint * data)
{
  static auto real = reinterpret_cast<void (*) (GLenum, GLint *)> (dlsym (RTLD_NEXT, "glGetIntegerv"));
  real (pname, data);
  const char * p = getenv ("GLLIMIT_PNAME"), * v = getenv ("GLLIMIT_VALUE");
  if (p && v && (strtol (p, nullptr, 0) == static_cast<long> (pname)))
    *data = atoi (v);
}
