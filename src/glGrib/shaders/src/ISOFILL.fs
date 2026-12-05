
#include "version.h"
#include "isofill/buffer_index.h"

// Isofill : band = number of levels <= value; one colour per band;
// the edges of the bands are blended over about one pixel

in 
#include "ISOFILL_VS.h"

out vec4 color;

layout (std430, binding=isofill_levels_idx) buffer isofill_levels
{
  float levels[];     // Sorted, nlevels
};

layout (std430, binding=isofill_colors_idx) buffer isofill_colors
{
  vec4 colors[];      // nlevels + 1
};

uniform int nlevels = 0;
uniform bool smoothed = true;

uniform bool light = false;
uniform vec3 lightDir = vec3 (0., 1., 0.);
uniform float frac = 0.1;

// Number of levels <= v (binary search)
int band (float v)
{
  int lo = 0, hi = nlevels;
  while (lo < hi)
    {
      int mid = (lo + hi) / 2;
      if (levels[mid] <= v)
        lo = mid + 1;
      else
        hi = mid;
    }
  return lo;
}

void main ()
{
  if (isofill_vs.fragmentMis > 0.)
    discard;

  float v = isofill_vs.fragmentVal;
  // Change of the value over one pixel (derivatives in uniform control flow)
  float w = fwidth (v);

  int k = band (v);

  color = colors[k];

  if (smoothed && (nlevels > 0) && (w > 0.))
    {
      // Nearest level : below (levels[k-1] <= v) or above (v < levels[k])
      float dl = k > 0       ? v - levels[k-1] : 1e30;
      float du = k < nlevels ? levels[k] - v   : 1e30;
      if (dl <= du)
        color = mix (colors[k-1], colors[k], clamp (0.5 + dl / w, 0., 1.));
      else
        color = mix (colors[k], colors[k+1], clamp (0.5 - du / w, 0., 1.));
    }

  if (light)
    {
      float total = frac + (1.0 - frac) * max (dot (isofill_vs.fragmentPos, lightDir), 0.0);
      color.rgb = total * color.rgb;
    }
}
