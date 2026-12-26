#pragma once

#include <glm/glm.hpp>

#include "glGrib/OpenGL.h"
#include "glGrib/Program.h"
#include "glGrib/Options.h"

#include <vector>
#include <string>

namespace glGrib
{

// A palette is a table : entry 0 for missing values, then
// - for a palette with classes (one more threshold than colours, fixed or not) :
//   one entry per class, the class of a value being given by the thresholds
// - otherwise : ncolors-1 entries for classes of equal width between getMin ()
//   and getMax ()
// The shaders look up the table with the functions of shaders/include/palette.h;
// getColorIndex computes the same index on the CPU.

class Palette
{
public:
  static float defaultMin () { return OptionsPalette::defaultMin (); }
  static float defaultMax () { return OptionsPalette::defaultMax (); }

  static bool isDefaultMin (float x) { return x > 0.9 * defaultMin (); }
  static bool isDefaultMax (float x) { return x < 0.9 * defaultMax (); }

  // min, max : range of the field, used when the options give none;
  // throws std::runtime_error when the options are inconsistent
  explicit Palette (const OptionsPalette &,
                    const float = defaultMin (),
                    const float = defaultMax ());

  Palette () {}

  const std::string & getName () const { return opts.name; }

  float getMin () const { return opts.min; }
  float getMax () const { return opts.max; }
  bool hasMin () const { return ! isDefaultMin (opts.min); }
  bool hasMax () const { return ! isDefaultMax (opts.max); }
  // Classes given by thresholds
  bool fixed () const { return exact; }

  // Bind the table and set the uniforms of palette.h
  void set (Program *) const;

  friend bool operator== (const Palette &, const Palette &);
  friend bool operator!= (const Palette &, const Palette &);

  bool isEqual (const Palette & p) const;

  // Options as given, with the range used
  const OptionsPalette & getOptions () const { return opts; }

  // Thresholds of the classes or positions of the colours (generated if needed)
  const std::vector<float> & getValues () const { return values; }

  const OptionColor getColor (const float) const;
  int getColorIndex (const float) const;

  bool isLinear () const
  {
    return opts.linear.on && (values.size () == colors.size () + 1);
  }

  float getScale () const { return opts.scale; }
  float getOffset () const { return opts.offset; }

  // Number of entries of the table
  size_t size () const { return rgba.size (); }

private:
  void createTable (bool);
  void createRainbow ();
  void checkOptions () const;
  static void widenRange (float *, float *);

  OptionsPalette opts;
  // Colours and thresholds (or positions of the colours) after generation
  std::vector<OptionColor> colors;
  std::vector<float> values;
  // Classes looked up with the thresholds
  bool exact = false;
  OptionColor rgba_mis = OptionColor (0, 0, 0, 0);
  std::vector<glm::vec4> rgba;
  // Created by the first call to set
  mutable OpenGLBufferPtr<glm::vec4> rgba_buffer;
  mutable OpenGLBufferPtr<float> values_buffer;
};

}
