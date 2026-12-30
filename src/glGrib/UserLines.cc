#include "glGrib/UserLines.h"

#include <stdexcept>

namespace glGrib
{

void UserLines::setup (const OptionsUserLines & o)
{
  opts = o;

  if (! o.on)
    return;

  if (o.lines.path == "")
    throw std::runtime_error ("No file for the lines (give path)");

  prepare ();

  Lines::setup ();
}

}
