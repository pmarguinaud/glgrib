#pragma once

#include "glGrib/Options.h"
#include "glGrib/Lines.h"

namespace glGrib
{

class Border : public Lines
{
public:
  void setup (const OptionsBorder &);
  const OptionsBorder & getOptions () const { return opts; }
private:
  const OptionsLines & getLinesOptions () const override { return opts.lines; }
  OptionsBorder opts;
};



}
