
#include "palette.h"

uniform vec4 RGBAM = vec4 (0.0f, 0.0f, 0.0f, 0.0f);
uniform float valmin, valmax;
uniform float palmin, palmax;

uniform vec3 lightDir = vec3 (0., 1., 0.);
uniform vec3 lightCol = vec3 (1., 1., 1.);
uniform bool light = false;
uniform float frac = 0.1;
uniform bool smoothed = false;
uniform bool discrete = false;
uniform bool dinteger = false;
uniform bool lreverse = false;
uniform float breverse = 0.2f;
uniform float creverse = 15.0f;

// Colour of a value (not packed); dval : variation of the value
// between neighbouring pixels (fwidth)

vec4 paletteColor (float val, float dval)
{
  if (rgba_fixed)
    {
      // Thresholds looked up for each fragment; in smooth mode, the 
      // boundaries between classes are blended over one pixel
      float f;
      int k = fixedPaletteClass (val, f);
      if ((! smoothed) || (dval <= 0.0))
        return rgba_[k];
      float fd = dval * 0.5;
      float vlo, vhi;
      int kd = fixedPaletteClass (val - fd, vlo), ku = fixedPaletteClass (val + fd, vhi);
      if (kd == ku)
        return rgba_[k];
      // Fraction of the pixel above the threshold between kd and ku
      float t = clamp (0.5 + (val - rgba_values_[kd]) / dval, 0.0, 1.0);
      return mix (rgba_[kd], rgba_[ku], t);
    }

  float rgba_size1 = float (rgba_size - 1);
  float rgba_size2 = float (rgba_size - 2);
  float pal = palmax > palmin ? 1.0f + rgba_size2 * (val - palmin) / (palmax - palmin) 
                              : 0.5f * (1.0f + rgba_size1);
  pal = max (1.0f, min (pal, rgba_size1));
     
  if (smoothed)
    {
      int pal0 = int (floor (pal)), pal1 = int (ceil (pal));
      return mix (rgba_[pal0], rgba_[pal1], pal - float (pal0));
    }

  return rgba_[int (round (pal))];
}

// normal: normal to the surface, used by the light
// fragmentVal: packed value, 0 at missing grid points
// missingFlag: weight of the missing corners of the triangle; the part of
// the triangle nearer to the valid corners (weight < 0.5) is drawn, with the
// value interpolated between the valid corners
// fragmentValFlat: packed value of the provoking vertex (discrete mode)

vec4 enlightFragment (vec3 normal, float fragmentVal, 
                      float missingFlag, float fragmentValFlat)
{
  if (missingFlag >= 0.5)
    discard;

  if (missingFlag > 0.)
    fragmentVal = fragmentVal / (1.0 - missingFlag);

  vec4 color;

  float val = unpack (fragmentVal, valmin, valmax);
  float dval = fwidth (val);

  if ((discrete) && (abs (fragmentValFlat - fragmentVal) > 0.0001))
    {
      if (dinteger)
        {
          val = round (val);
        }
      else
        {
          if ((RGBAM.r == 0.0f) && (RGBAM.g == 0.0f) && (RGBAM.b == 0.0f) && (RGBAM.a == 0.0f))
            discard;
          color = RGBAM;
          return color;
        }
    }

  color = paletteColor (val, dval);

  if (light && lreverse)
    {
      float scal = min (+1., max (-1., dot (normal, lightDir)));
      color.a = color.a * tanh (breverse - creverse * scal);
//    color.a = color.a * (1. - scal) / 2;
    }
  else if (light) 
    {
      float total = frac + (1.0 - frac) * max (dot (normal, lightDir), 0.0);
      color.rgb = total * color.rgb;
    }

  if (discrete)
    {
      if ((color.r == 0.0f) && (color.g == 0.0f) && (color.b == 0.0f) && (color.a == 0.0f))
        discard;
    }

  return color;
}

// Normal to the relief from the derivatives of the position in screen space
// (one normal per triangle); pos is the normal to the sphere

vec3 reliefNormal (vec3 relief, vec3 pos)
{
  vec3 n = cross (dFdx (relief), dFdy (relief));
  float l = length (n);
  if (l == 0.0)
    return pos;
  n = n / l;
  return dot (n, pos) < 0.0 ? -n : n;
}

