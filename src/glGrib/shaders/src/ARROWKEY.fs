#include "version.h"

in vec3 cap;

out vec4 color;

uniform vec4 color0 = vec4 (0.0, 0.0, 0.0, 1.0);

#include "thicklinefrag.h"

void main ()
{
  if (outsideThickLine (cap))
    discard;
  color = color0;
}
