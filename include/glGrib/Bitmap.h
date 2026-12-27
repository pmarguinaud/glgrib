#pragma once

#include <string>
#include "glGrib/Buffer.h"
#include "glGrib/OpenGL.h"

namespace glGrib
{

void Bitmap (const std::string &, glGrib::BufferPtr<unsigned char> &, int *, int *, GLint * = nullptr);


}
