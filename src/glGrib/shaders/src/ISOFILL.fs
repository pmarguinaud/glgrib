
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

uniform int nlevels = 0;
uniform bool smoothed = true;
uniform bool patterned = false;

#include "isofill/pattern.h"

#include "light.h"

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

  color = patterned ? patternColor (k, gl_FragCoord.xy) : colors[k];

  if (smoothed && (nlevels > 0) && (w > 0.))
    {
      // Nearest level : below (levels[k-1] <= v) or above (v < levels[k])
      float dl = k > 0       ? v - levels[k-1] : 1e30;
      float du = k < nlevels ? levels[k] - v   : 1e30;
      if (patterned)
        {
          int j = dl <= du ? k - 1 : k + 1;
          color = mix (patternColor (j, gl_FragCoord.xy), color, clamp (0.5 + min (dl, du) / w, 0., 1.));
        }
      else if (dl <= du)
        color = mix (colors[k-1], colors[k], clamp (0.5 + dl / w, 0., 1.));
      else
        color = mix (colors[k], colors[k+1], clamp (0.5 - du / w, 0., 1.));
    }

  if (patterned)
    color = patternFinish (color);

  if (light)
    {
      color.rgb = lightFactor (isofill_vs.fragmentPos) * color.rgb;
    }
}
