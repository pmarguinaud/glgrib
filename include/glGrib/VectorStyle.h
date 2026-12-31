#pragma once

#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include "glGrib/Program.h"
#include "glGrib/View.h"

#include <vector>

// Parts of the program VECTOR shared by the wind fields and the observed winds

namespace glGrib
{

// Arrows or barbs of n winds, with their circles of calm and the markers of their origins. The vertex
// array (one instance per wind) is bound, and the program has the view, the values and the colours.
// elements : triangles of the filled arrows (lists 0 and 1 : kinds 1 and 2); length : length of an arrow of the reference speed, or of the shaft of
// the barbs (distance on the sphere); max : largest speed
void renderWinds (Program *, const OptionsVector &, const View &, const OpenGLElements & elements,
                  bool barbs, float length, float max, int n);

// Values which give the colours of the arrows, as the shader unpacks them : in ]0, 1], or 0 when
// missing ; min and max : range of the values
std::vector<float> packColors (const float *, size_t, float missing, float * min, float * max);

inline bool isPaletteColor (const OptionColor & c) { return c == OptionColor (0, 0, 0, 0); }

}
