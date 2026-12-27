#include "palette/buffer_index.h"

// Palette : table of rgba_size entries (entry 0 : missing value; entries
// 1 .. rgba_size-1 : colours from palmin to palmax), set by Palette::set.
// A fixed palette has one entry per class, and its thresholds in rgba_values_.
// Palette::getColorIndex computes the same index on the CPU.

uniform int rgba_size = 0;
uniform bool rgba_fixed = false;
uniform int rgba_nvalues = 0;
uniform float palmin, palmax;
layout (std430, binding=palette_buffer_idx) buffer rgba_buffer
{
  vec4 rgba_[];
};
layout (std430, binding=palette_values_buffer_idx) buffer rgba_values_buffer
{
  float rgba_values_[];
};

// Class of a value in a fixed palette: values[i] <= val < values[i+1]
// gives 1 + i; the fraction is the position of the value in its class,
// 0.5 below the first threshold and above the last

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

// Entry of a fraction x of the range: rgba_size-1 classes of equal width

int paletteIndexFrac (float x)
{
  int n1 = rgba_size - 1;
  return clamp (1 + int (floor (float (n1) * x)), 1, n1);
}

// Entry of a value; a range reduced to a value takes the middle entry

int paletteIndex (float val)
{
  if (rgba_fixed)
    {
      float f;
      return fixedPaletteClass (val, f);
    }
  if (palmax > palmin)
    return paletteIndexFrac ((val - palmin) / (palmax - palmin));
  return rgba_size / 2;
}

// Colour of a value; smooth : blend of the two nearest entries (not for
// fixed palettes, see paletteColorSmooth in enlight.h)

vec4 paletteColor (float val)
{
  return rgba_[paletteIndex (val)];
}
