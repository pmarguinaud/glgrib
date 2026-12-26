// gltrace.so : LD_PRELOAD library that watches the OpenGL calls of glgrib
//
// Build : g++ -std=c++11 -O1 -fPIC -shared gltrace.cc -o gltrace.so -ldl -lOpenGL
// Use   : GLTRACE_OUT=file GLTRACE_SHADERS=$PREFIX/share/glgrib/shaders \
//         LD_PRELOAD=gltrace.so glgrib ...
//
// It writes to GLTRACE_OUT (one record per line, fields separated by tabs) :
//   PROG     id name                      program linked, name of its shaders
//   ACTIVE   name uniform type            active uniform of the program
//   LOC      name uniform location        glGetUniformLocation, first call only
//   ERROR    name lastcall message        message of GL_DEBUG_OUTPUT (type ERROR)
//   DEBUG    name lastcall message        other message of GL_DEBUG_OUTPUT
//   FRAME    n counters...                at each glReadPixels : calls since
//                                         the last frame, live objects
//   EXIT     counters...                  at exit
//
// The program of a shader is found by comparing its source with the files
// of GLTRACE_SHADERS (the sources are read from these files by Program::read).

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <dlfcn.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <map>
#include <set>
#include <fstream>
#include <sstream>

namespace
{

FILE * out = nullptr;
std::map<std::string,std::string> source2file; // shader source -> file name
std::map<GLuint,std::string> shaderName;       // shader id -> file name
std::map<GLuint,std::string> progName;         // program id -> name
GLuint current = 0;                            // current program
std::string lastCall = "-";                    // last call watched
int frame = 0;
bool debugOn = false;

// Counters : calls since the last frame (reset at each frame) and live objects
struct counters_t
{
  long useProgram = 0, useProgramSame = 0, getUniformLocation = 0, uniform = 0,
       bufferData = 0, bufferBytes = 0, texImage = 0, genBuffers = 0,
       delBuffers = 0, genVA = 0, delVA = 0, genTex = 0, delTex = 0,
       getIntegerv = 0, bindVA = 0, mapBuffer = 0, draw = 0;
};
counters_t calls;
long liveBuffers = 0, liveVA = 0, liveTex = 0, livePrograms = 0, liveShaders = 0;
std::set<std::pair<GLuint,std::string>> located;

template <typename F> F real (const char * name)
{
  void * f = dlsym (RTLD_NEXT, name);
  if (f == nullptr)
    {
      fprintf (stderr, "gltrace: cannot find %s\n", name);
      abort ();
    }
  return reinterpret_cast<F> (f);
}

#define REAL(name) init (); static auto r_##name = real<decltype (&name)> (#name)

std::string name (GLuint prog)
{
  auto it = progName.find (prog);
  return it == progName.end () ? std::to_string (prog) : it->second;
}

void init ()
{
  if (out)
    return;
  const char * f = getenv ("GLTRACE_OUT");
  out = f ? fopen (f, "w") : stderr;
  const char * d = getenv ("GLTRACE_SHADERS");
  if (d == nullptr)
    return;
  DIR * dir = opendir (d);
  if (dir == nullptr)
    return;
  while (struct dirent * e = readdir (dir))
    {
      if (e->d_name[0] == '.')
        continue;
      std::ifstream fh (std::string (d) + "/" + e->d_name);
      std::stringstream ss;
      ss << fh.rdbuf ();
      source2file[ss.str ()] = e->d_name;
    }
  closedir (dir);
}

void APIENTRY callback (GLenum source, GLenum type, GLuint id, GLenum severity,
                        GLsizei length, const GLchar * message, const void *)
{
  fprintf (out, "%s\t%s\t%s\t%s\n", type == GL_DEBUG_TYPE_ERROR ? "ERROR" : "DEBUG",
           name (current).c_str (), lastCall.c_str (), message);
}

void printCounters (const char * what)
{
  fprintf (out, "%s\t%d\tuseProgram=%ld\tuseProgramSame=%ld\tgetUniformLocation=%ld\tuniform=%ld"
                "\tbufferData=%ld\tbufferBytes=%ld\ttexImage=%ld\tgenBuffers=%ld\tdelBuffers=%ld"
                "\tgenVA=%ld\tdelVA=%ld\tgenTex=%ld\tdelTex=%ld\tgetIntegerv=%ld\tbindVA=%ld"
                "\tmapBuffer=%ld\tdraw=%ld"
                "\tliveBuffers=%ld\tliveVA=%ld\tliveTex=%ld\tlivePrograms=%ld\tliveShaders=%ld\n",
           what, frame, calls.useProgram, calls.useProgramSame, calls.getUniformLocation, calls.uniform,
           calls.bufferData, calls.bufferBytes, calls.texImage, calls.genBuffers, calls.delBuffers,
           calls.genVA, calls.delVA, calls.genTex, calls.delTex, calls.getIntegerv, calls.bindVA,
           calls.mapBuffer, calls.draw,
           liveBuffers, liveVA, liveTex, livePrograms, liveShaders);
  fflush (out);
}

struct atexit_t
{
  ~atexit_t ()
  {
    if (out)
      printCounters ("EXIT");
  }
} atexit_;

}

extern "C"
{

void glShaderSource (GLuint shader, GLsizei count, const GLchar * const * string, const GLint * length)
{
  REAL (glShaderSource);
  init ();
  std::string src;
  for (GLsizei i = 0; i < count; i++)
    src += length ? std::string (string[i], length[i]) : std::string (string[i]);
  auto it = source2file.find (src);
  shaderName[shader] = it == source2file.end () ? "?" : it->second;
  r_glShaderSource (shader, count, string, length);
}

GLuint glCreateShader (GLenum type)
{
  REAL (glCreateShader);
  liveShaders++;
  return r_glCreateShader (type);
}

void glDeleteShader (GLuint shader)
{
  REAL (glDeleteShader);
  liveShaders--;
  r_glDeleteShader (shader);
}

GLuint glCreateProgram ()
{
  REAL (glCreateProgram);
  init ();
  if (! debugOn)
    {
      // Enable debug output, also in a context without the debug flag
      glEnable (GL_DEBUG_OUTPUT);
      glEnable (GL_DEBUG_OUTPUT_SYNCHRONOUS);
      glDebugMessageCallback (callback, nullptr);
      glDebugMessageControl (GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
      debugOn = true;
    }
  livePrograms++;
  return r_glCreateProgram ();
}

void glDeleteProgram (GLuint prog)
{
  REAL (glDeleteProgram);
  livePrograms--;
  r_glDeleteProgram (prog);
}

void glAttachShader (GLuint prog, GLuint shader)
{
  REAL (glAttachShader);
  std::string n = shaderName[shader];
  n = n.substr (0, n.find ('.'));
  progName[prog] = n;
  r_glAttachShader (prog, shader);
}

void glLinkProgram (GLuint prog)
{
  REAL (glLinkProgram);
  r_glLinkProgram (prog);
  GLint n = 0;
  glGetProgramiv (prog, GL_ACTIVE_UNIFORMS, &n);
  fprintf (out, "PROG\t%u\t%s\n", prog, name (prog).c_str ());
  for (GLint i = 0; i < n; i++)
    {
      char str[256]; GLsizei len; GLint size; GLenum type; GLint block = -1;
      GLuint index = i;
      glGetActiveUniform (prog, i, sizeof (str), &len, &size, &type, str);
      glGetActiveUniformsiv (prog, 1, &index, GL_UNIFORM_BLOCK_INDEX, &block);
      if (block != -1)
        continue;
      std::string s (str);
      if ((s.size () > 3) && (s.substr (s.size () - 3) == "[0]"))
        s = s.substr (0, s.size () - 3);
      fprintf (out, "ACTIVE\t%s\t%s\t0x%x\n", name (prog).c_str (), s.c_str (), type);
    }
}

void glUseProgram (GLuint prog)
{
  REAL (glUseProgram);
  calls.useProgram++;
  if (prog == current)
    calls.useProgramSame++;
  current = prog;
  r_glUseProgram (prog);
}

GLint glGetUniformLocation (GLuint prog, const GLchar * uname)
{
  REAL (glGetUniformLocation);
  calls.getUniformLocation++;
  GLint loc = r_glGetUniformLocation (prog, uname);
  auto key = std::make_pair (prog, std::string (uname));
  if (located.find (key) == located.end ())
    {
      located.insert (key);
      fprintf (out, "LOC\t%s\t%s\t%d\n", name (prog).c_str (), uname, loc);
    }
  return loc;
}

#define UNIFORM(fn, decl, args) \
void fn decl \
{ \
  REAL (fn); \
  calls.uniform++; \
  lastCall = std::string (#fn) + "(" + std::to_string (location) + ")"; \
  r_##fn args; \
  lastCall = "-"; \
}

UNIFORM (glUniform1f, (GLint location, GLfloat v0), (location, v0))
UNIFORM (glUniform1i, (GLint location, GLint v0), (location, v0))
UNIFORM (glUniform2f, (GLint location, GLfloat v0, GLfloat v1), (location, v0, v1))
UNIFORM (glUniform3f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2), (location, v0, v1, v2))
UNIFORM (glUniform4f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3), (location, v0, v1, v2, v3))
UNIFORM (glUniform1fv, (GLint location, GLsizei count, const GLfloat * value), (location, count, value))
UNIFORM (glUniform3fv, (GLint location, GLsizei count, const GLfloat * value), (location, count, value))
UNIFORM (glUniform4fv, (GLint location, GLsizei count, const GLfloat * value), (location, count, value))
UNIFORM (glUniform1iv, (GLint location, GLsizei count, const GLint * value), (location, count, value))
UNIFORM (glUniformMatrix3fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat * value), (location, count, transpose, value))
UNIFORM (glUniformMatrix4fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat * value), (location, count, transpose, value))

void glGenBuffers (GLsizei n, GLuint * b)
{
  REAL (glGenBuffers);
  calls.genBuffers += n; liveBuffers += n;
  r_glGenBuffers (n, b);
}

void glDeleteBuffers (GLsizei n, const GLuint * b)
{
  REAL (glDeleteBuffers);
  calls.delBuffers += n; liveBuffers -= n;
  r_glDeleteBuffers (n, b);
}

void glGenVertexArrays (GLsizei n, GLuint * b)
{
  REAL (glGenVertexArrays);
  calls.genVA += n; liveVA += n;
  r_glGenVertexArrays (n, b);
}

void glDeleteVertexArrays (GLsizei n, const GLuint * b)
{
  REAL (glDeleteVertexArrays);
  calls.delVA += n; liveVA -= n;
  r_glDeleteVertexArrays (n, b);
}

void glGenTextures (GLsizei n, GLuint * b)
{
  REAL (glGenTextures);
  calls.genTex += n; liveTex += n;
  r_glGenTextures (n, b);
}

void glDeleteTextures (GLsizei n, const GLuint * b)
{
  REAL (glDeleteTextures);
  calls.delTex += n; liveTex -= n;
  r_glDeleteTextures (n, b);
}

void glBufferData (GLenum target, GLsizeiptr size, const void * data, GLenum usage)
{
  REAL (glBufferData);
  calls.bufferData++; calls.bufferBytes += size;
  lastCall = "glBufferData";
  r_glBufferData (target, size, data, usage);
  lastCall = "-";
}

void glTexImage2D (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,
                   GLint border, GLenum format, GLenum type, const void * pixels)
{
  REAL (glTexImage2D);
  calls.texImage++;
  GLint align = 0;
  glGetIntegerv (GL_UNPACK_ALIGNMENT, &align);
  fprintf (out, "TEXIMAGE\t%dx%d\tinternal=0x%x\tformat=0x%x\tunpack_alignment=%d\n",
           width, height, internalformat, format, align);
  lastCall = "glTexImage2D";
  r_glTexImage2D (target, level, internalformat, width, height, border, format, type, pixels);
  lastCall = "-";
}

void glGetIntegerv (GLenum pname, GLint * data)
{
  REAL (glGetIntegerv);
  calls.getIntegerv++;
  r_glGetIntegerv (pname, data);
}

void glBindVertexArray (GLuint va)
{
  REAL (glBindVertexArray);
  calls.bindVA++;
  r_glBindVertexArray (va);
}

void * glMapNamedBuffer (GLuint b, GLenum access)
{
  REAL (glMapNamedBuffer);
  calls.mapBuffer++;
  return r_glMapNamedBuffer (b, access);
}

#define DRAW(fn, decl, args) \
void fn decl \
{ \
  REAL (fn); \
  calls.draw++; \
  lastCall = #fn; \
  r_##fn args; \
  lastCall = "-"; \
}

DRAW (glDrawArrays, (GLenum mode, GLint first, GLsizei count), (mode, first, count))
DRAW (glDrawElements, (GLenum mode, GLsizei count, GLenum type, const void * ind), (mode, count, type, ind))
DRAW (glDrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, GLsizei n), (mode, first, count, n))
DRAW (glDrawElementsInstanced, (GLenum mode, GLsizei count, GLenum type, const void * ind, GLsizei n), (mode, count, type, ind, n))
DRAW (glDrawElementsInstancedBaseInstance, (GLenum mode, GLsizei count, GLenum type, const void * ind, GLsizei n, GLuint b), (mode, count, type, ind, n, b))

void glReadPixels (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void * data)
{
  REAL (glReadPixels);
  r_glReadPixels (x, y, width, height, format, type, data);
  printCounters ("FRAME");
  frame++;
  calls = counters_t ();
}

}
