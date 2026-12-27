#pragma once

#include "glGrib/Options.h"
#include "glGrib/Lines.h"

namespace glGrib
{

class Coast : public Lines
{
public:
  void setup (const OptionsCoast &);
  const OptionsCoast & getOptions () const { return opts; }
private:
  const OptionsLines & getLinesOptions () const override { return opts.lines; }
  OptionsCoast opts;
};



}
