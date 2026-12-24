#include "version.h"
#include "palette.h"

flat in int rank;

out vec4 color;

uniform int rank2rgba[256];
uniform vec4 frame_color;

void main ()
{
  color = rank < 0 ? frame_color : rgba_[rank2rgba[rank]];
}
