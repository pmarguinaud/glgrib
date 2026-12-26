#include "glGrib/Departements.h"

namespace glGrib
{

void Departements::setup (const OptionsDepartements & o)
{
  opts = o;

  if (! o.on)
    return;

  Lines::setup ();
}

}
