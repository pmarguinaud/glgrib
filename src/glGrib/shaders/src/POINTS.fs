#include "version.h"
#include "palette.h"

in float pointVal;
in vec2 pointXY;
in vec3 lightNormal;
out vec4 color;

uniform vec4 color0;

uniform bool lcolor0;

// Shapes, in the order of the option points.shape.name (Points.cc)
const int SQUARE        = 0;
const int CIRCLE        = 1;
const int TRIANGLE      = 2;
const int TRIANGLE_DOWN = 3;
const int DIAMOND       = 4;
const int STAR          = 5;
const int HEXAGRAM      = 6;
const int PLUS          = 7;
const int CROSS         = 8;
const int ASTERISK      = 9;

uniform int shape = 0;
uniform bool fill = true;
uniform bool outline = false;
uniform float outlineWidth = 1.5f;     // Pixels
uniform vec4 outlineColor = vec4 (0.0f, 0.0f, 0.0f, 1.0f);

#include "light.h"

float triangle (vec2 p)
{
  return max (-p.y - 1.0f, (2.0f * abs (p.x) + p.y - 1.0f) / sqrt (5.0f));
}

// Two bars of half width w along the axes
float bars (vec2 p, float w)
{
  return min (abs (p.x), abs (p.y)) - w;
}

// Five branches, a tip upwards : the point is folded into half a branch, whose edge joins the
// tip (radius 1) to the notch (radius r, 36 degrees further)
float star (vec2 p)
{
  const float a = 3.1415926f / 5.0f;
  const float r = 0.382f;
  if (length (p) < 1.0e-6f)
    return - r;
  float t = mod (atan (p.x, p.y) + a, 2.0f * a) - a;
  vec2 q = length (p) * vec2 (cos (t), abs (sin (t)));
  vec2 e = r * vec2 (cos (a), sin (a)) - vec2 (1.0f, 0.0f);
  return dot (q - vec2 (1.0f, 0.0f), normalize (vec2 (e.y, -e.x)));
}

// Distance to the edge of the shape, negative inside
float distanceToEdge (vec2 p)
{
  float box = max (abs (p.x), abs (p.y)) - 1.0f;
  vec2 q = vec2 (p.x + p.y, p.x - p.y) / sqrt (2.0f);
  if (shape == CIRCLE)
    return length (p) - 1.0f;
  if (shape == TRIANGLE)
    return triangle (p);
  if (shape == TRIANGLE_DOWN)
    return triangle (vec2 (p.x, -p.y));
  if (shape == DIAMOND)
    return (abs (p.x) + abs (p.y) - 1.0f) / sqrt (2.0f);
  if (shape == STAR)
    return star (p);
  if (shape == HEXAGRAM)
    {
      // Two equilateral triangles in the circle
      const vec2 c = vec2 (0.0f, 0.25f), s = vec2 (0.866f, 0.75f);
      return min (triangle ((p - c) / s), triangle ((vec2 (p.x, -p.y) - c) / s));
    }
  if (shape == PLUS)
    return max (bars (p, 0.2f), box);
  if (shape == CROSS)
    return max (bars (q, 0.2f), box);
  if (shape == ASTERISK)
    return max (min (bars (p, 0.13f), bars (q, 0.13f)), length (p) - 1.0f);
  return box;
}


void main()
{
  if (lcolor0)
    {
      color.r = color0.r;
      color.g = color0.g;
      color.b = color0.b;
      color.a = color0.a;
    }
  else
    {
      color = paletteColor (pointVal);
    }
  if (color.r == 0. && color.g == 0. 
   && color.b == 0. && color.a == 0.)
    discard;

  if (light)
    color.rgb = lightFactor (normalize (lightNormal)) * color.rgb;

  // Plain squares fill the whole quad
  if ((shape == SQUARE) && fill && (! outline))
    return;

  // Distance to the edge in pixels, negative inside
  float d = distanceToEdge (pointXY);
  d = d / max (fwidth (d), 1.0e-6f);

  // Coverage of the shape, and of its inside without the outline : antialiased
  float a = clamp (0.5f - d, 0.0f, 1.0f);
  float b = clamp (0.5f - (d + outlineWidth), 0.0f, 1.0f);

  if (outline)
    {
      vec4 edge = outlineColor;
      if (light)
        edge.rgb = lightFactor (normalize (lightNormal)) * edge.rgb;
      if (fill)
        color = mix (edge, color, b);
      else
        color = vec4 (edge.rgb, edge.a * (1.0f - b));
    }
  else if (! fill)
    {
      color.a = color.a * (1.0f - b);
    }

  color.a = color.a * a;

  if (color.a <= 0.0f)
    discard;
}
