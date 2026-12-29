#include "glGrib/Program.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Shader.h"
#include "glGrib/Resolve.h"

#include <string>
#include <cmath>
#include <glm/glm.hpp>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
#include <stdexcept>
#include <fstream>
#include <memory>
#include <set>
#include <iostream>

namespace glGrib
{

namespace
{
typedef std::map<std::string,std::unique_ptr<Program>> name2prog_t;
// Never destroyed at exit, where no context is current : cleared by glStop, in the root context
name2prog_t & name2prog = * new name2prog_t ();

// The program of the last call to use (for messages)
const Program * current = nullptr;

// what : the stage, for the message
std::string slurp (const std::string & file, bool fatal = true, const std::string & what = "")
{

  std::ifstream fh (file, std::ios::in | std::ios::binary | std::ios::ate);

  if (fh.is_open ())
    {
      size_t size = fh.tellg ();
      std::string code (size + 1, '\0');
      fh.seekg (0, std::ios::beg);
      fh.read (&code[0], size);
      fh.close ();
      return code;
    }
  else if (fatal)
    throw std::runtime_error ("Cannot open " + what + " " + file);

  return "";
}

// Uniforms set by generic code (View::setMVP, Program::set (OptionsLight)) on
// every program, whether it has them or not
const std::set<std::string> genericUniforms = 
{
  "MVP", "proj", "schmidt_apply", "schmidt_rotd", "schmidt_roti", "schmidt_stretch", 
  "apply_coordm", "COORDM", "proj_kc", "proj_lonc", "proj_ndc", "proj_ndc2map",
  "proj_par",
  "light", "lightDir", "frac", "lreverse",
  // Palette::set : the colour bar does not use the range since the palette fixes (#40)
  "palmin", "palmax",
};

}

void Program::clearCache ()
{
  current = nullptr;
  name2prog.clear ();
}

const std::string Program::getCurrentName ()
{
  return current ? current->name : "";
}

void Program::checkUniform (const std::string & key) const
{
  if (glDebugOn () && (genericUniforms.find (key) == genericUniforms.end ()))
    std::cerr << "Warning : uniform " << key << " is not active in program " << name << std::endl;
}

void Program::read (const std::string & file)
{
  name = file;
  ComputeShaderFile  = Resolve ("/shaders/" + file + ".cs");
  ComputeShaderCode  = slurp (ComputeShaderFile, false);
  if (ComputeShaderCode != "")
    return;
  VertexShaderFile   = Resolve ("/shaders/" + file + ".vs");
  FragmentShaderFile = Resolve ("/shaders/" + file + ".fs");
  GeometryShaderFile = Resolve ("/shaders/" + file + ".gs");
  VertexShaderCode   = slurp (VertexShaderFile, true, "the vertex shader of program " + file + ",");
  FragmentShaderCode = slurp (FragmentShaderFile, true, "the fragment shader of program " + file + ",");
  GeometryShaderCode = slurp (GeometryShaderFile, false);
}

void Program::compile ()
{
  if (loaded) 
    return;
  if (ComputeShaderCode != "")
    programID = LoadComputeShader (name, ComputeShaderFile, ComputeShaderCode);
  else
    programID = LoadShader (name, FragmentShaderFile, FragmentShaderCode, VertexShaderFile, VertexShaderCode, 
                            GeometryShaderFile, GeometryShaderCode);
  loaded = true;
}

Program * Program::load (const std::string & name)
{
  auto it = name2prog.find (name);
  if (it != name2prog.end ())
    return it->second.get ();

  // Not in the cache if it cannot be read or compiled
  std::unique_ptr<Program> prog (new Program ());
  prog->read (name);
  prog->compile ();

  Program * p = prog.get ();
  name2prog[name] = std::move (prog);
  return p;
}

Program::~Program ()
{
  if (loaded)
    glDeleteProgram (programID);
}


void Program::use () const
{
  glUseProgram (programID);
  current = this;
}

void Program::set (const OptionsLight & light)
{
  int lightid = getUniformLocation ("light");

  if (lightid != -1)
    {
      glUniform1i (lightid, light.on);
      if (light.on)
        {
          glm::vec3 lightDir = lonlat2xyz (deg2rad * light.lon, deg2rad * light.lat);
          glUniform3fv (getUniformLocation ("lightDir"), 1, &lightDir[0]);
          glUniform1f (getUniformLocation ("frac"), light.night);
          glUniform1f (getUniformLocation ("twilight"), light.twilight);
          glUniform1i (getUniformLocation ("lreverse"), 0);
        }
    }
}

}

