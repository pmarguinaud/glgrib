#include "glGrib/Shader.h"
#include "glGrib/OpenGL.h"

#include <stdexcept>
#include <iostream>

namespace glGrib
{

namespace
{

// Throw if the compilation or the link failed; a message (warning) of a
// successful compilation or link is printed, not taken as an error
void checkLog (const std::string & what, const std::string & name, GLint res, const std::string & mess)
{
  if (res != GL_TRUE)
    throw std::runtime_error (std::string ("Error ") + what + " : " + name + ", " + mess);
  if (mess.find_first_not_of (" \t\r\n") != std::string::npos)
    std::cerr << "Warning " << what << " : " << name << ", " << mess << std::endl;
}

std::string shaderLog (GLuint id)
{
  int len = 0;
  glGetShaderiv (id, GL_INFO_LOG_LENGTH, &len);
  if (len <= 0)
    return "";
  char mess[len+1];
  glGetShaderInfoLog (id, len, nullptr, &mess[0]);
  mess[len] = '\0';
  return std::string (mess);
}

std::string programLog (GLuint id)
{
  int len = 0;
  glGetProgramiv (id, GL_INFO_LOG_LENGTH, &len);
  if (len <= 0)
    return "";
  char mess[len+1];
  glGetProgramInfoLog (id, len, nullptr, &mess[0]);
  mess[len] = '\0';
  return std::string (mess);
}

GLuint compileShader (const std::string & name, const std::string & code, GLuint type)
{
  GLint res = GL_FALSE;
  GLuint id = glCreateShader (type);
  const char * str = code.c_str ();

  glShaderSource (id, 1, &str, nullptr);
  glCompileShader (id);

  glGetShaderiv (id, GL_COMPILE_STATUS, &res);
  checkLog ("compiling shader", name, res, shaderLog (id));

  return id;
}

}

GLuint LoadComputeShader (const std::string & name, const std::string & ComputeShaderCode)
{
  GLuint ComputeShaderID = compileShader (name, ComputeShaderCode, GL_COMPUTE_SHADER);
  GLuint ProgramID = glCreateProgram ();
  glAttachShader (ProgramID, ComputeShaderID);
  glLinkProgram (ProgramID);

  GLint res = GL_FALSE;
  glGetProgramiv (ProgramID, GL_LINK_STATUS, &res);
  checkLog ("linking program", name, res, programLog (ProgramID));

  glDetachShader (ProgramID, ComputeShaderID);
  glDeleteShader (ComputeShaderID);

  return ProgramID;
}

GLuint LoadShader 
  (const std::string & name, const std::string & FragmentShaderCode,
   const std::string & VertexShaderCode, const std::string & GeometryShaderCode)
{
  GLuint VertexShaderID = compileShader (name, VertexShaderCode, GL_VERTEX_SHADER);
  GLuint FragmentShaderID = compileShader (name, FragmentShaderCode, GL_FRAGMENT_SHADER);

  bool geom = GeometryShaderCode != "";
  GLuint GeometryShaderID = 0;
  if (geom)
    GeometryShaderID = compileShader (name, GeometryShaderCode, GL_GEOMETRY_SHADER);

  // Link the program
  GLuint ProgramID = glCreateProgram ();
  glAttachShader (ProgramID, VertexShaderID);
  glAttachShader (ProgramID, FragmentShaderID);
  if (geom)
    glAttachShader (ProgramID, GeometryShaderID);

  glLinkProgram (ProgramID);
  
  // Check the program

  GLint res = GL_FALSE;

  glGetProgramiv (ProgramID, GL_LINK_STATUS, &res);
  checkLog ("linking program", name, res, programLog (ProgramID));
  
  glDetachShader (ProgramID, VertexShaderID);
  glDetachShader (ProgramID, FragmentShaderID);
  if (geom)
    glDetachShader (ProgramID, GeometryShaderID);
  
  glDeleteShader (VertexShaderID);
  glDeleteShader (FragmentShaderID);

  if (geom)
    glDeleteShader (GeometryShaderID);
  
  return ProgramID;
}

}
