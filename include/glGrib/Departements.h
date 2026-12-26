#pragma once

#include "glGrib/Options.h"
#include "glGrib/Lines.h"

namespace glGrib
{

class Departements : public Lines
{
public:
  void setup (const OptionsDepartements &);
  const OptionsDepartements & getOptions () const { return opts; }
private:
  const OptionsLines & getLinesOptions () const override { return opts.lines; }
  OptionsDepartements opts;
};



}
