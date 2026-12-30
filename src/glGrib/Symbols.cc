#include "glGrib/Symbols.h"
#include "glGrib/Utf8.h"

#include <stdexcept>
#include <utility>
#include <vector>

namespace glGrib
{

namespace
{

// Tables of weather symbols : their names, as in Magics
const char * const symbolTables[] = {"ww", "CL", "CM", "CH", "N", "a"};

// Shapes of fonts/shapes, made from DejaVu Sans (make shapes in src/fontAtlas)
const std::vector<std::pair<std::string,char32_t>> shapes =
{
  {"square",             0x25A0}, {"circle",             0x25CF}, {"triangle",      0x25B2},
  {"triangle_down",      0x25BC}, {"diamond",            0x25C6}, {"star",          0x2605},
  {"hexagram",           0x2736}, {"plus",               0x002B}, {"cross",         0x00D7},
  {"asterisk",           0x2731},
  {"square_open",        0x25A1}, {"circle_open",        0x25CB}, {"triangle_open", 0x25B3},
  {"triangle_down_open", 0x25BD}, {"diamond_open",       0x25C7}, {"star_open",     0x2606},
  {"circle_plus",        0x2295}, {"circle_cross",       0x2297}, {"circle_dot",    0x2299},
  {"square_plus",        0x229E}, {"square_cross",       0x22A0},
};

}

// Present weather as a WMO symbol of the weather symbol font (fonts/wx-symbols, made from
// MetPy's wx_symbols.ttf ; code points as in MetPy's metpy.plots.wx_symbols, BSD-3-Clause,
// Copyright (c) 2016,2017,2019 MetPy Developers) : code table 4677 (0 to 99) and 4680
// (automatic stations, 100 to 199) ; empty when there is no symbol
std::string weatherSymbol (int ww)
{
  char32_t cp = 0;
  if ((ww >= 4) && (ww <= 92))
    cp = 0xE9A2 + (ww - 4) + (ww >= 8 ? 2 : 0);   // 7 has two variants
  else if ((ww >= 93) && (ww <= 99))
    {
      static const char32_t last[7] = {0xE9FD, 0xEA00, 0xEA03, 0xEA06, 0xEA07, 0xEA0A, 0xEA0B};
      cp = last[ww - 93];
    }
  else if ((ww >= 100) && (ww <= 199))
    {
      // Offsets from 0xE94F, -1 : no symbol
      static const signed char automatic[100] =
      {
        -1, -1, -1, -2,  0,  1, -1, -1, -1, -1,   2,  3,  4, -1, -1, -1, -1, -1,  5, -1, // 100-119
         6,  7,  8,  9, 10, 11, 12, 13, 14, 15,  16, 17, 18, 19, 20, 21, -1, -1, -1, -1, // 120-139
        22, 23, 24, 25, 26, 27, 28, 29, 30, -1,  31, 32, 33, 34, 35, 36, 37, 38, 39, -1, // 140-159
        40, 41, 42, 43, 44, 45, 46, 47, 48, -1,  49, 50, 51, 52, 53, 54, 55, 56, 57, -1, // 160-179
        58, 59, 60, 61, 62, 63, 64, 65, -1, 66,  67, 68, 69, 72, 73, 74, 77, -1, -1, 78, // 180-199
      };
      const int o = automatic[ww - 100];
      if (o == -2)
        cp = 0xEA0C;
      else if (o >= 0)
        cp = 0xE94F + o;
    }
  return cp ? utf8::encode (std::u32string (1, cp)) : std::string ();
}

// Characteristic of the pressure tendency (code table 0200, 0 10 063 : 0 to 8)
std::string tendencySymbol (int a)
{
  if ((a < 0) || (a > 8))
    return "";
  return utf8::encode (std::u32string (1, static_cast<char32_t> (0xE900 + a)));
}

// Table of a symbol, and its code (-1 for a table alone)
std::string symbolTable (const std::string & name, int * code)
{
  const size_t i = name.find ('_');
  const std::string table = name.substr (0, i);
  *code = -1;
  bool ok = false;
  for (const auto t : symbolTables)
    ok = ok || (table == t);
  if (ok && (i != std::string::npos))
    {
      const std::string digits = name.substr (i + 1);
      ok = (digits != "") && (digits.size () <= 3) && (digits.find_first_not_of ("0123456789") == std::string::npos);
      if (ok)
        *code = std::stoi (digits);
    }
  if (! ok)
    throw std::runtime_error ("Unknown symbol " + name + " (ww_61, CL_1, CM_1, CH_1, N_4, a_2 ; or a table : ww, CL, CM, CH, N, a)");
  return table;
}

// The character of a symbol ; empty when the table has no symbol for this code
std::string symbolText (const std::string & table, int code)
{
  if (table == "ww")
    return weatherSymbol (code);
  if (table == "a")
    return tendencySymbol (code);
  char32_t cp = 0;
  if (table == "N")
    {
      // Octas ; 9 : sky obscured
      if ((code >= 0) && (code <= 9))
        cp = 0xE90A + code;
    }
  else if ((code >= 1) && (code <= 9))
    {
      if (table == "CL")
        cp = 0xE933 + (code - 1) + (code >= 8 ? 1 : 0);   // 7 has two variants
      else if (table == "CM")
        cp = 0xE93D + (code - 1);
      else if (table == "CH")
        cp = 0xE946 + (code - 1);
    }
  return cp ? utf8::encode (std::u32string (1, cp)) : std::string ();
}

Symbol findSymbol (const std::string & name)
{
  Symbol s;

  if (name == "none")
    return s;

  for (const auto & x : shapes)
    if (x.first == name)
      {
        s.font = "fonts/shapes.sdf.txt";
        s.text = utf8::encode (std::u32string (1, x.second));
        return s;
      }

  bool weather = false;
  for (const auto t : symbolTables)
    weather = weather || (name.substr (0, name.find ('_')) == t);

  if (! weather)
    {
      std::string list = "none";
      for (const auto & x : shapes)
        list += " " + x.first;
      throw std::runtime_error ("Unknown symbol " + name + "; known symbols : " + list 
                              + ", or a weather symbol (ww_61 CL_1 CM_1 CH_1 N_4 a_2)");
    }

  int code;
  const std::string table = symbolTable (name, &code);
  if (code < 0)
    throw std::runtime_error ("The weather symbol " + name + " needs a code (" + table + "_N)");
  s.text = symbolText (table, code);
  if (s.text == "")
    throw std::runtime_error ("No symbol " + name);
  s.font = "fonts/wx-symbols.sdf.txt";

  return s;
}

void centreInk (const_FontPtr font, const std::string & text, float size, float * cx, float * cy)
{
  const Font::glyph_t & g = font->getGlyph (utf8::decode (text)[0]);
  *cx = size * (0.5f * g.advance - g.bx - 0.5f * g.w);
  *cy = size * (0.5f * (1.0f - font->getPosAbove () + font->getPosBelow ()) - g.by - 0.5f * g.h);
}

}
