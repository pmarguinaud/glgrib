#pragma once

#include <string>
#include "glGrib/Buffer.h"
#include "glGrib/OpenGL.h"

namespace glGrib
{

void WritePng (const std::string &, int, int, 
               const glGrib::BufferPtr<unsigned char> &,
	       const std::string & = "", bool = true);
void ReadPng (const std::string &, int *, int *, 
              glGrib::BufferPtr<unsigned char> &, GLint format = GL_RGB);


}
