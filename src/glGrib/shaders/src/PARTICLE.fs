
#include "version.h"
#include "palette.h"

in 
#include "PARTICLE_VS.h"

out vec4 color;

#include "light.h"

void main ()
{
  if (particle_vs.alpha <= 0.0f)
    discard;

  color = paletteColor (particle_vs.norm);
  color.a = color.a * particle_vs.alpha;

  if (light)
    color.rgb = lightFactor (normalize (particle_vs.normal)) * color.rgb;
}
