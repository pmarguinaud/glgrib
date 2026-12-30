#pragma once

#include <glm/glm.hpp>

#include "glGrib/Options.h"

#include <string>
#include <vector>

namespace glGrib
{

// Classes of an ISOFILL field drawn with patterns (hatches, dots) or symbols : class k holds
// the values with k levels <= value. Used by the field and by the colour bar
// (shaders/include/isofill/pattern.h).

class FillClasses
{
public:
  std::vector<float> levels;        // Sorted
  std::vector<glm::vec4> colors;    // levels.size () + 1
  std::vector<glm::vec4> patterns;  // levels.size () + 1 : kind, spacing, line width, dot size (pixels)
  glm::vec4 background = glm::vec4 (0.0f, 0.0f, 0.0f, 0.0f);

  // Symbols of the classes, or nothing
  struct symbol_t
  {
    std::string font, text;         // Empty : no symbol
    float size = 0.0f;              // Fraction of the height of the window
    OptionColor color;
    bool operator== (const symbol_t & o) const
    {
      return (font == o.font) && (text == o.text) && (size == o.size) && (color == o.color);
    }
  };
  std::vector<symbol_t> symbols;    // levels.size () + 1

  // Neither patterns nor symbols : classes of plain colours
  bool empty () const { return patterns.empty (); }
  // Class of a value
  int getClass (float) const;

  // Throws std::runtime_error when the options are inconsistent
  void setPatterns (const OptionsIsofillPattern &, size_t);
  void setSymbols (const OptionsIsofillSymbol &, const std::vector<OptionColor> &);

  bool operator== (const FillClasses & o) const
  {
    return (levels == o.levels) && (colors == o.colors) && (patterns == o.patterns)
        && (background == o.background) && (symbols == o.symbols);
  }
};

}
