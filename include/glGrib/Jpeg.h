#pragma once

#include <string>
#include "glGrib/Buffer.h"

namespace glGrib
{

// Decode a JPEG image into RGB rows, bottom-up (as ReadPng); if sizemax > 0, an image
// wider or taller than sizemax is refused before decoding
void ReadJpeg (const std::string &, int *, int *, glGrib::BufferPtr<unsigned char> &, int sizemax = 0);
// File starts with the JPEG magic number (FF D8 FF)
bool IsJpeg (const std::string &);

}
