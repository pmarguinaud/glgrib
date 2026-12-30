#pragma once

#include "glGrib/Font.h"

#include <string>

namespace glGrib
{

// Weather symbol of a code, a character of fonts/wx-symbols ; empty when there is none
std::string weatherSymbol (int ww);
std::string tendencySymbol (int a);

// Table of a weather symbol named as in Magics (CM_6), and its code (-1 for a table alone)
std::string symbolTable (const std::string & name, int * code);
// The character of a weather symbol ; empty when the table has no symbol for this code
std::string symbolText (const std::string & table, int code);

// A shape or a weather symbol : font and character (both empty for "none")
struct Symbol
{
  std::string font, text;
};

// Throws std::runtime_error when the name is unknown
Symbol findSymbol (const std::string & name);

// Offsets which put the centre of the ink of a character on the anchor of a string of alignment C
void centreInk (const_FontPtr, const std::string & text, float size, float * cx, float * cy);

}
