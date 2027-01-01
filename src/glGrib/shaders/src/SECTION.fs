#include "version.h"
#include "palette.h"

in vec2 pos;
in float val;

out vec4 color;

uniform bool lpalette = false;
uniform vec4 color0;
uniform bool clip = false;     // Draw only what is inside the frame
uniform vec4 box;              // xmin, ymin, xmax, ymax

void main ()
{
  if (clip && (any (lessThan (pos, box.xy)) || any (greaterThan (pos, box.zw))))
    discard;
  color = lpalette ? paletteColor (val) : color0;
}
