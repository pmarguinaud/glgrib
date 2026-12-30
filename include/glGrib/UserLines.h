#pragma once

#include "glGrib/Options.h"
#include "glGrib/Lines.h"

namespace glGrib
{

// Lines of a file of the user : fronts, tracks, limits of an area...
class UserLines : public Lines
{
public:
  void setup (const OptionsUserLines &);
  const OptionsUserLines & getOptions () const { return opts; }
private:
  const OptionsLines & getLinesOptions () const override { return opts.lines; }
  OptionsUserLines opts;
};

}
