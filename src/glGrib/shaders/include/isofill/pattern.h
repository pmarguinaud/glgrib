// Classes filled with patterns (hatches, dots) : the position of the pixel in the window
// gives the pattern, so that its size does not depend on the map

layout (std430, binding=isofill_colors_idx) buffer isofill_colors
{
  vec4 colors[];      // One colour per class
};

layout (std430, binding=isofill_patterns_idx) buffer isofill_patterns
{
  vec4 patterns[];    // One per class : kind, spacing, line width, dot size (pixels)
};

uniform vec4 patternBackground = vec4 (0., 0., 0., 0.);

// Same order as in FillClasses.cc
// PATTERN_OUTSIDE : outside of the levels (isofill.outside.on), nothing is drawn, nor the background
const int PATTERN_OUTSIDE = -1, PATTERN_NONE = 0, PATTERN_SOLID = 1, PATTERN_HORIZONTAL = 2, PATTERN_VERTICAL = 3,
          PATTERN_GRID = 4, PATTERN_DIAGONAL_UP = 5, PATTERN_DIAGONAL_DOWN = 6, 
          PATTERN_CROSS = 7, PATTERN_DOTS = 8;

// Part of the pixel covered by lines of width w, repeated every s pixels along u

float patternLine (float u, float s, float w)
{
  // Axis of the line : middle of a pixel for odd widths, edge of a pixel for even ones,
  // so that horizontal and vertical lines are sharp
  float c = floor (s / 2.) + (mod (floor (w + 0.5), 2.) == 1. ? 0.5 : 0.);
  float d = abs (mod (u - c + s / 2., s) - s / 2.);
  return clamp (w / 2. + 0.5 - d, 0., min (w, 1.));
}

// Part of the pixel p covered by the pattern of class k

float patternCover (int k, vec2 p)
{
  int kind = int (patterns[k].x);
  float s = patterns[k].y, w = patterns[k].z, size = patterns[k].w;
  const float r = sqrt (0.5);

  switch (kind)
    {
      case PATTERN_SOLID:
        return 1.;
      case PATTERN_HORIZONTAL:
        return patternLine (p.y, s, w);
      case PATTERN_VERTICAL:
        return patternLine (p.x, s, w);
      case PATTERN_GRID:
        return max (patternLine (p.x, s, w), patternLine (p.y, s, w));
      case PATTERN_DIAGONAL_UP:
        return patternLine (r * (p.x - p.y), s, w);
      case PATTERN_DIAGONAL_DOWN:
        return patternLine (r * (p.x + p.y), s, w);
      case PATTERN_CROSS:
        return max (patternLine (r * (p.x - p.y), s, w), patternLine (r * (p.x + p.y), s, w));
      case PATTERN_DOTS:
        return clamp (size / 2. + 0.5 - length (mod (p, s) - s / 2.), 0., 1.);
    }
  return 0.;
}

// Colour of class k at pixel p, multiplied by its opacity

vec4 patternColor (int k, vec2 p)
{
  if (int (patterns[k].x) == PATTERN_OUTSIDE)
    return vec4 (0., 0., 0., 0.);
  float a = colors[k].a * patternCover (k, p);
  float b = patternBackground.a * (1. - a);
  return vec4 (colors[k].rgb * a + patternBackground.rgb * b, a + b);
}

// Back to a colour for the blending; pixels without colour do not hide what is behind

vec4 patternFinish (vec4 c)
{
  if (c.a < 1. / 512.)
    discard;
  return vec4 (c.rgb / c.a, c.a);
}
