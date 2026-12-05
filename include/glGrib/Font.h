#pragma once

#include <vector>
#include <memory>
#include <map>
#include <unordered_map>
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
  // lengths are in units of the font size (the height of a line). The box 
  // drawn for missing characters has no rectangle in the atlas : its glyph 
  // covers a whole cell (so that the background is continuous), and the 
  // outline is drawn inside : u0 = - side margin, v0 = bottom, u1 = top,
  // v1 = width of the edges (relative to the width and height of the glyph)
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
    return glyphs[index (c)];
  }
  // Kerning between two consecutive characters (units of the font size)
  float getKerning (char32_t a, char32_t b) const
  {
    if (kerning.empty ())
      return 0.0f;
    auto it = kerning.find (std::make_pair (a, b));
    return it == kerning.end () ? 0.0f : it->second;
  }
  Program * getProgram () const { return Program::load ("FONT"); }
  void select () const;
  float getAspect () const { return aspect; }
  // Advance shared by all glyphs (fixed width font), or 0
  float getFixedAdvance () const { return fixedAdvance; }
  float getPosBelow () const { return posb; }
  float getPosAbove () const { return posu; }
  const OptionsFont & getOptions () const { return opts; }
  // Signed distance field atlas
  bool isSDF () const { return sdf > 0.0f; }
  // Widest halo of an SDF atlas (units of the font size)
  float getMaxHalo () const { return maxHalo; }
private:
  // Atlas with its metrics (fontatlas) : NAME.txt and NAME.png
  void setupMetrics (const std::string &);

  // Rank of the glyph of a character
  int index (char32_t c) const
  {
    if (cmap.empty ())
      return map (c);
    auto it = cmap.find (c);
    if (it != cmap.end ())
      return it->second;
    if ((c < 32) || (c == 127))
      return blank;
    return box;
  }

  // Rank of the cell of a character in the bitmap atlas (bottom row first);
  // space, control characters and no-break space map to the empty cell of 127,
  // characters out of ASCII to the box
  int map (char32_t c) const
  { 
    if ((c <= 32) || (c == 127) || (c == 0xA0))
      return 15; 
    if (c > 127)
      return box;
    int ix =     (c - 32) % 16; 
    int iy = 5 - (c - 32) / 16;
    return iy * nx + ix;
  }
  OptionsFont opts;
  std::vector<glyph_t> glyphs;
  std::unordered_map<char32_t,int> cmap;                 // Code point -> glyph (atlases with metrics)
  std::map<std::pair<char32_t,char32_t>,float> kerning;  // Kerning pairs
  int blank = 0;  // Glyph of control characters
  int nx, ny;  // Array of letters dimension
  int box = 15; // Glyph drawn for missing characters
  bool ready = false;
  OpenGLTexturePtr texture;
  float aspect;
  float fixedAdvance = 0.0f;
  float sdf = 0.0f;      // SDF atlas : distance (units of the font size) per unit of texture value
  float maxHalo = 0.0f;  // SDF atlas : distance covered by the field outside the outline
  float posu;  // Size above line
  float posb;  // Size below line
};

typedef std::shared_ptr<Font> FontPtr;
typedef std::shared_ptr<const Font> const_FontPtr;

FontPtr getGlGribFontPtr (const OptionsFont &);

}
