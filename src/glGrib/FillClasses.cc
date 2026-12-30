#include "glGrib/FillClasses.h"
#include "glGrib/Symbols.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace glGrib
{

namespace
{

void checkNames (const std::vector<std::string> & names, size_t n, const std::string & option)
{
  if (names.size () > n)
    std::cerr << "Warning: isofill." << option << " has " << names.size () << " names for "
              << n << " classes; the last ones are not used" << std::endl;
}

void checkSizes (const std::vector<float> & v, const std::string & option)
{
  if (v.empty ())
    throw std::runtime_error ("isofill." + option + " is empty");
  for (float x : v)
    if (! (x > 0.0f))
      throw std::runtime_error ("isofill." + option + " must be greater than 0");
}

}

int FillClasses::getClass (float v) const
{
  return std::upper_bound (levels.begin (), levels.end (), v) - levels.begin ();
}

void FillClasses::setSymbols (const OptionsIsofillSymbol & o, const std::vector<OptionColor> & c)
{
  const size_t n = c.size ();

  if (o.names.empty ())
    throw std::runtime_error ("isofill.symbol.names is empty");
  checkNames (o.names, n, "symbol.names");
  checkSizes (o.size, "symbol.size");

  symbols.resize (n);

  // Lists shorter than the number of classes are repeated
  for (size_t i = 0; i < n; i++)
    {
      const Symbol s = findSymbol (o.names[i % o.names.size ()]);
      symbols[i].font = s.font;
      symbols[i].text = s.text;
      symbols[i].size = o.size[i % o.size.size ()];
      symbols[i].color = o.colors.empty () ? c[i] : o.colors[i % o.colors.size ()];
    }

  // Without patterns, the classes are not filled
  if (patterns.empty ())
    patterns.assign (n, glm::vec4 (0.0f, 1.0f, 1.0f, 1.0f));
}

void FillClasses::setPatterns (const OptionsIsofillPattern & o, size_t n)
{
  // Same order as in shaders/include/isofill/pattern.h
  static const std::vector<std::string> kinds =
    {"none", "solid", "horizontal", "vertical", "grid", "diagonal_up", "diagonal_down", "cross", "dots"};
  // Without names : the six hatches, in turn
  static const std::vector<std::string> hatches =
    {"horizontal", "vertical", "grid", "diagonal_up", "diagonal_down", "cross"};

  const std::vector<std::string> & names = o.names.empty () ? hatches : o.names;

  checkNames (o.names, n, "pattern.names");
  checkSizes (o.spacing, "pattern.spacing");
  checkSizes (o.width, "pattern.width");
  checkSizes (o.size, "pattern.size");

  patterns.clear ();

  // Lists shorter than the number of classes are repeated
  for (size_t i = 0; i < n; i++)
    {
      const std::string & name = names[i % names.size ()];
      const auto it = std::find (kinds.begin (), kinds.end (), name);
      if (it == kinds.end ())
        {
          std::string list;
          for (const auto & k : kinds)
            list += " " + k;
          throw std::runtime_error ("Unknown pattern " + name + "; known patterns :" + list);
        }
      patterns.push_back (glm::vec4 (static_cast<float> (it - kinds.begin ()), o.spacing[i % o.spacing.size ()],
                                     o.width[i % o.width.size ()], o.size[i % o.size.size ()]));
    }

  const OptionColor & b = o.background;
  background = glm::vec4 (b.r / 255.0f, b.g / 255.0f, b.b / 255.0f, b.a / 255.0f);
}

}
