#pragma once

#include "glGrib/Options.h"
#include "glGrib/Lines.h"

namespace glGrib
{

class Rivers : public Lines
{
public:
  void setup (const OptionsRivers &);
  const OptionsRivers & getOptions () const { return opts; }
private:
  const OptionsLines & getLinesOptions () const override { return opts.lines; }
  OptionsRivers opts;
};



}
