#pragma once

#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include <string>
#include <map>
#include <glm/glm.hpp>

namespace glGrib
{

class Program
{
public:
  static void clearCache ();

  static Program * load (const std::string &);

  void set (const std::string & key, bool b)
  {
    set (key, b ? 1 : 0);
  }
  
  void set (const std::string & key, const OptionColor & color)
  {
    set (key, float (color.r) / 255.0f, float (color.g) / 255.0f,
              float (color.b) / 255.0f, float (color.a) / 255.0f);
  }
  
  void set (const std::string & key, float val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform1f (id, val);
  }
  
  void set (const std::string & key, double val)
  {
    set (key, float (val));
  }
  
  void set (const std::string & key, const std::vector<float> & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform1fv (id, val.size (), val.data ());
  }
  
  void set (const std::string & key, const std::vector<glm::vec4> & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform4fv (id, val.size (), &val[0][0]);
  }
  
  void set (const std::string & key, const std::vector<int> & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform1iv (id, val.size (), val.data ());
  }
  
  void set (const std::string & key, long int val)
  {
    set (key, int (val));
  }
  
  void set (const std::string & key, size_t val)
  {
    set (key, int (val));
  }
  
  void set (const std::string & key, int val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform1i (id, val);
  }
  
  void set (const std::string & key, const glm::vec2 & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform2f (id, val.x, val.y);
  }
  
  void set (const std::string & key, const glm::vec3 & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform3f (id, val.x, val.y, val.z);
  }
  
  void set (const std::string & key, float x, float y, float z)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform3f (id, x, y, z);
  }
  
  void set (const std::string & key, const glm::vec4 & val)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform4f (id, val.x, val.y, val.z, val.w);
  }
  
  void set (const std::string & key, float x, float y, float z, float w)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniform4f (id, x, y, z, w);
  }
  
  void set (const std::string & key, const glm::mat4 & mat)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniformMatrix4fv (id, 1, GL_FALSE, &mat[0][0]);
  }

  void set (const std::string & key, const glm::mat3 & mat)
  {
    int id = getUniformLocation (key);
    if (id != -1)
      glUniformMatrix3fv (id, 1, GL_FALSE, &mat[0][0]);
  }

  void set (const OptionsLight &);

  virtual ~Program ();
  void use () const;

  GLint getAttributeLocation (const std::string & name) const
  {
    return glGetAttribLocation (programID, name.c_str ());
  }

  GLuint getId () 
  {
    return programID;
  }

  // Name of the program of the last call to use (for messages)
  static const std::string getCurrentName ();

  // Programs are kept in a cache, and own their GL program
  Program (const Program &) = delete;
  Program & operator= (const Program &) = delete;

private:
  Program () {}
  void read (const std::string &);
  void compile ();
  std::string FragmentShaderCode;
  std::string VertexShaderCode;
  std::string GeometryShaderCode;
  std::string ComputeShaderCode;
  std::string FragmentShaderFile;
  std::string VertexShaderFile;
  std::string GeometryShaderFile;
  std::string ComputeShaderFile;
  GLuint programID = 0;
  bool loaded = false;

  std::map<std::string,int> uniformLocationCache;

  int getUniformLocation (const std::string & key)
  {
    auto it = uniformLocationCache.find (key);
    if (it != uniformLocationCache.end ())
      return it->second;
    int id = glGetUniformLocation (programID, key.c_str ());
    uniformLocationCache.insert (std::pair<std::string,int> (key, id));
    if (id == -1)
      checkUniform (key);
    return id;
  }

  // With render.debug.on, warn about a uniform absent from the program
  void checkUniform (const std::string &) const;

  std::string name;
};



}
