
#include "version.h"
#include "palette.h"

in 
#include "STREAM_VS.h"

out vec4 color;

uniform float valmax;
uniform float timea;
uniform float width; // From linevertex.h
uniform bool motion = false;
uniform float accelt = 10000.0f;
uniform float nwaves = 10.0f;       // 10 waves over 1000km

#include "light.h"

void main ()
{
  if (stream_vs.alpha == 0.0f)
    discard;

  if (motion)
    {
      const float ra = 6371229.0f; // Earth radius, m
      const float distref = 1000000.0f; // = 1000 km
      float distrefovervalmax = distref / valmax;
      float tscale = distrefovervalmax / nwaves;
      float y = (1 + sin ((ra * stream_vs.dist - timea * accelt) / tscale)) / 2;
      color = rgba_[paletteIndexFrac (y)];
    }
  else
    {
      color = paletteColor (stream_vs.norm);
    }

  if (light)
    color.rgb = lightFactor (normalize (stream_vs.normal)) * color.rgb;
}

