#pragma once

#include <glm/glm.hpp>

#include "glGrib/Options.h"

#include <vector>

namespace glGrib
{

// Classes of an ISOFILL field drawn with patterns (hatches, dots) : class k holds the
// values with k levels <= value. Used by the field and by the colour bar
// (shaders/include/isofill/pattern.h).

class FillClasses
{
public:
  std::vector<float> levels;        // Sorted
  std::vector<glm::vec4> colors;    // levels.size () + 1
  std::vector<glm::vec4> patterns;  // levels.size () + 1 : kind, spacing, line width, dot size (pixels)
  glm::vec4 background = glm::vec4 (0.0f, 0.0f, 0.0f, 0.0f);

  bool empty () const { return patterns.empty (); }

  // Throws std::runtime_error when the options are inconsistent
  void setPatterns (const OptionsIsofillPattern &, size_t);

  bool operator== (const FillClasses & o) const
  {
    return (levels == o.levels) && (colors == o.colors) && (patterns == o.patterns)
        && (background == o.background);
  }
};

}
