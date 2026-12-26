
#include "version.h"
#include "palette.h"

in 
#include "PARTICLE_VS.h"

out vec4 color;

uniform float valmax;

#include "light.h"

void main ()
{
  if (particle_vs.alpha <= 0.0f)
    discard;

  float rgba_size2 = float (rgba_size - 2);
  float n = particle_vs.norm / valmax;
  int k = min (rgba_size - 1, 1 + int (n * rgba_size2));

  color = rgba_[k];
  color.a = color.a * particle_vs.alpha;

  if (light)
    color.rgb = lightFactor (normalize (particle_vs.normal)) * color.rgb;
}
