#pragma once

#include <vector>
#include <memory>
#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include "glGrib/Program.h"


namespace glGrib
{

class Font
{
public:
  // A glyph : its rectangle in the atlas (texture coordinates), its box 
  // relative to the pen position on the baseline and the advance of the pen;
  // lengths are in units of the font size (the height of a line)
  class glyph_t
  {
  public:
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    float bx = 0.0f, by = 0.0f, w = 0.0f, h = 0.0f;
    float advance = 0.0f;
  };

  static void clearCache ();
  void setup (const OptionsFont &);
  const glyph_t & getGlyph (char32_t c) const
  {
    return glyphs[map (c)];
  }
  Program * getProgram () const { return Program::load ("FONT"); }
  void select () const;
  float getAspect () const { return aspect; }
  // Advance shared by all glyphs (fixed width font), or 0
  float getFixedAdvance () const { return fixedAdvance; }
  float getPosBelow () const { return posb; }
  float getPosAbove () const { return posu; }
  const OptionsFont & getOptions () const { return opts; }
private:
  // Rank of the cell of a character in the bitmap atlas (bottom row first);
  // characters out of 33-126 map to the empty cell of 127
  int map (char32_t c) const
  { 
    if ((c <= 32) || (c >= 127))
      return 15; 
    int ix =     (c - 32) % 16; 
    int iy = 5 - (c - 32) / 16;
    return iy * nx + ix;
  }
  OptionsFont opts;
  std::vector<glyph_t> glyphs;
  int nx, ny;  // Array of letters dimension
  bool ready = false;
  OpenGLTexturePtr texture;
  float aspect;
  float fixedAdvance = 0.0f;
  float posu;  // Size above line
  float posb;  // Size below line
};

typedef std::shared_ptr<Font> FontPtr;
typedef std::shared_ptr<const Font> const_FontPtr;

FontPtr getGlGribFontPtr (const OptionsFont &);

}
