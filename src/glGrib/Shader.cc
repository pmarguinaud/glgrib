#include "glGrib/Shader.h"
#include "glGrib/OpenGL.h"

#include <stdexcept>
#include <iostream>
#include <sstream>
#include <vector>

namespace glGrib
{

namespace
{

// The files of the source string numbers of #line directives, as listed by
// expand.pl at the top of the shader : "// source N : FILE"
std::string sourceTable (const std::string & code)
{
  std::istringstream in (code);
  std::string line, table;
  const std::string prefix = "// source ";
  while (std::getline (in, line))
    {
      if (line.compare (0, prefix.size (), prefix) != 0)
        break;
      table += "\n  " + line.substr (3);
    }
  return table.empty () ? "" : "\nline numbers are N:L, source string N, line L, with" + table;
}

std::string shaderLog (GLuint id)
{
  int len = 0;
  glGetShaderiv (id, GL_INFO_LOG_LENGTH, &len);
  if (len <= 0)
    return "";
  std::string mess (len, '\0');
  glGetShaderInfoLog (id, len, nullptr, &mess[0]);
  mess.resize (mess.find_last_not_of ('\0') + 1);
  return mess;
}

std::string programLog (GLuint id)
{
  int len = 0;
  glGetProgramiv (id, GL_INFO_LOG_LENGTH, &len);
  if (len <= 0)
    return "";
  std::string mess (len, '\0');
  glGetProgramInfoLog (id, len, nullptr, &mess[0]);
  mess.resize (mess.find_last_not_of ('\0') + 1);
  return mess;
}

bool empty (const std::string & mess)
{
  return mess.find_first_not_of (" \t\r\n") == std::string::npos;
}

// Shaders and program, deleted unless released (on errors)
class Objects
{
public:
  ~Objects ()
  {
    for (auto id : shaders)
      glDeleteShader (id);
    if (program != 0)
      glDeleteProgram (program);
  }
  std::vector<GLuint> shaders;
  GLuint program = 0;
};

// stage : vertex, fragment, ...; file : the expanded file
GLuint compileShader (Objects & obj, const std::string & name, const std::string & stage, 
                      const std::string & file, const std::string & code, GLuint type)
{
  GLint res = GL_FALSE;
  GLuint id = glCreateShader (type);
  obj.shaders.push_back (id);
  const char * str = code.c_str ();

  glShaderSource (id, 1, &str, nullptr);
  glCompileShader (id);

  glGetShaderiv (id, GL_COMPILE_STATUS, &res);

  std::string mess = shaderLog (id);
  std::string where = "the " + stage + " shader of program " + name + " (" + file + ")";

  // Throw if the compilation failed; a message (warning) of a successful compilation is printed
  if (res != GL_TRUE)
    throw std::runtime_error ("Error compiling " + where + " : " + mess + sourceTable (code));
  if (! empty (mess))
    std::cerr << "Warning compiling " << where << " : " << mess << sourceTable (code) << std::endl;

  return id;
}

GLuint linkProgram (Objects & obj, const std::string & name)
{
  obj.program = glCreateProgram ();

  for (auto id : obj.shaders)
    glAttachShader (obj.program, id);

  glLinkProgram (obj.program);

  GLint res = GL_FALSE;
  glGetProgramiv (obj.program, GL_LINK_STATUS, &res);

  std::string mess = programLog (obj.program);

  if (res != GL_TRUE)
    throw std::runtime_error ("Error linking program " + name + " : " + mess);
  if (! empty (mess))
    std::cerr << "Warning linking program " << name << " : " << mess << std::endl;

  for (auto id : obj.shaders)
    glDetachShader (obj.program, id);

  // The program is kept, the shaders are deleted
  GLuint program = obj.program;
  obj.program = 0;
  return program;
}

}

GLuint LoadComputeShader (const std::string & name, const std::string & file, const std::string & code)
{
  Objects obj;
  compileShader (obj, name, "compute", file, code, GL_COMPUTE_SHADER);
  return linkProgram (obj, name);
}

GLuint LoadShader 
  (const std::string & name, 
   const std::string & FragmentShaderFile, const std::string & FragmentShaderCode,
   const std::string & VertexShaderFile, const std::string & VertexShaderCode, 
   const std::string & GeometryShaderFile, const std::string & GeometryShaderCode)
{
  Objects obj;
  compileShader (obj, name, "vertex", VertexShaderFile, VertexShaderCode, GL_VERTEX_SHADER);
  compileShader (obj, name, "fragment", FragmentShaderFile, FragmentShaderCode, GL_FRAGMENT_SHADER);
  if (GeometryShaderCode != "")
    compileShader (obj, name, "geometry", GeometryShaderFile, GeometryShaderCode, GL_GEOMETRY_SHADER);
  return linkProgram (obj, name);
}

}
