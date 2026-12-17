#pragma once

#include "glGrib/OpenGL.h"
#include <string>

namespace glGrib
{

GLuint LoadShader (const std::string &, const std::string &, const std::string &, const std::string &);
GLuint LoadComputeShader (const std::string &, const std::string &);

}
