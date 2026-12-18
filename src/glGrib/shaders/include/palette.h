#include "palette/buffer_index.h"

uniform int rgba_size = 0;
uniform bool rgba_fixed = false;
uniform int rgba_nvalues = 0;
layout (std430, binding=palette_buffer_idx) buffer rgba_buffer
{
  vec4 rgba_[];
};
layout (std430, binding=palette_values_buffer_idx) buffer rgba_values_buffer
{
  float rgba_values_[];
};

// Class of a value in a fixed palette: values[i] <= val < values[i+1]
// gives 1 + i (as Palette::getColorIndex); the fraction is the position
// of the value in its class, 0.5 below the first threshold and above the last

int fixedPaletteClass (float val, out float frac)
{
  int last = rgba_size - 1;
  frac = 0.5;
  if (val < rgba_values_[0])
    return 1;
  if (val >= rgba_values_[rgba_nvalues-1])
    return last;
  int lo = 0, hi = rgba_nvalues - 1;
  // rgba_values_[lo] <= val < rgba_values_[hi]
  while (hi - lo > 1)
    {
      int mid = (lo + hi) / 2;
      if (val < rgba_values_[mid])
        hi = mid;
      else
        lo = mid;
    }
  frac = (val - rgba_values_[lo]) / (rgba_values_[hi] - rgba_values_[lo]);
  return min (1 + lo, last);
}
