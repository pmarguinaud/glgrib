#pragma once

#include "glGrib/OpenGL.h"
#include <string>

namespace glGrib
{

// Compile and link a program; name : the program, for messages, then the file
// and the code of each stage (an empty geometry shader is not used)
GLuint LoadShader (const std::string & name, 
                   const std::string &, const std::string &,   // fragment
                   const std::string &, const std::string &,   // vertex
                   const std::string &, const std::string &);  // geometry
GLuint LoadComputeShader (const std::string & name, const std::string &, const std::string &);

}
