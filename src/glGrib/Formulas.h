#pragma once

// C++ side of shaders/include/formulas.h : the formulas shared with the shaders,
// in namespace glGrib::formulas. Private header (not installed) : include it
// from .cc files only

#include "glGrib/Trigonometry.h"

#include <glm/glm.hpp>
#include <cmath>
#include <algorithm>

namespace glGrib
{

namespace formulas
{

using glm::vec2;
using glm::vec3;
using glm::clamp;
using std::sin;
using std::cos;
using std::tan;
using std::asin;
using std::atan;
using std::exp;
using std::log;
using std::sqrt;
using std::max;

// GLSL two-argument atan
inline float atan (float y, float x)
{
  return std::atan2 (y, x);
}

#define GLGRIB_CXX
#include "shaders/include/formulas.h"
#undef GLGRIB_CXX

}

}
