#pragma once

#include "glGrib/Options.h"
#include "glGrib/Program.h"
#include "glGrib/View.h"

#include <vector>

// Parts of the program VECTOR shared by the wind fields and the observed winds

namespace glGrib
{

// Uniforms of the barbs ; length of the shaft : distance on the sphere ; max : largest speed.
// Returns the number of vertices (GL_LINES)
int setBarbs (Program *, const OptionsVector &, float length, float max);

// Space left between the grid point and the shaft for the marker of the origin
void setOrigin (Program *, const OptionsVector &, const View &);

// Markers at the origin of n arrows or barbs (vertex array bound, after the arrows)
void renderOrigin (Program *, const OptionsVector &, const View &, int n);

// Values which give the colours of the arrows, as the shader unpacks them : in ]0, 1], or 0 when
// missing ; min and max : range of the values
std::vector<float> packColors (const float *, size_t, float missing, float * min, float * max);

inline bool isPaletteColor (const OptionColor & c) { return c == OptionColor (0, 0, 0, 0); }

}
