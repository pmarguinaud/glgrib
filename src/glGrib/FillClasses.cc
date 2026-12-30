#include "glGrib/FillClasses.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace glGrib
{

void FillClasses::setPatterns (const OptionsIsofillPattern & o, size_t n)
{
  // Same order as in shaders/include/isofill/pattern.h
  static const std::vector<std::string> kinds =
    {"none", "solid", "horizontal", "vertical", "grid", "diagonal_up", "diagonal_down", "cross", "dots"};
  // Without names : the six hatches, in turn
  static const std::vector<std::string> hatches =
    {"horizontal", "vertical", "grid", "diagonal_up", "diagonal_down", "cross"};

  const std::vector<std::string> & names = o.names.empty () ? hatches : o.names;

  if (o.names.size () > n)
    std::cerr << "Warning: isofill.pattern.names has " << o.names.size () << " names for "
              << n << " classes; the last ones are not used" << std::endl;

  auto check = [] (const std::vector<float> & v, const std::string & name)
  {
    if (v.empty ())
      throw std::runtime_error ("isofill.pattern." + name + " is empty");
    for (float x : v)
      if (! (x > 0.0f))
        throw std::runtime_error ("isofill.pattern." + name + " must be greater than 0");
  };

  check (o.spacing, "spacing");
  check (o.width, "width");
  check (o.size, "size");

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
