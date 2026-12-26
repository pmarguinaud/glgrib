#include "version.h"

// Cloud cover in octas, as in the WMO station model : 0 empty circle, 1 vertical bar, 2 a
// quarter, 3 a quarter and a bar, 4 a half, 5 a half and a bar, 6 three quarters, 7 full
// but a vertical gap, 8 full, 9 (sky obscured) a cross ; missing : an oblique bar

in vec2 stationXY;
flat in float stationN;
in vec3 lightNormal;
out vec4 color;

uniform vec4 color0;
uniform float radius = 5.0f;
uniform float width = 1.5f;

#include "light.h"

const float pi = 3.1415926;

// Coverage of a band of half width w around the distance d (pixels), antialiased
float band (float d, float w)
{
  return clamp (w + 0.5f - abs (d), 0.0f, 1.0f);
}

void main ()
{
  float r = length (stationXY);
  float w = 0.5f * width;
  int N = int (round (stationN));

  // Circle
  float a = band (r - radius, w);

  // Inside
  float inside = clamp (radius - r + 0.5f, 0.0f, 1.0f);
  // Angle from the north, clockwise
  float theta = atan (stationXY.x, stationXY.y);
  if (theta < 0.0f)
    theta = theta + 2.0f * pi;
  float f = 0.0f;
  if ((N == 2) || (N == 3))
    f = theta < 0.5f * pi ? 1.0f : 0.0f;
  else if ((N == 4) || (N == 5))
    f = theta < pi ? 1.0f : 0.0f;
  else if (N == 6)
    f = theta < 1.5f * pi ? 1.0f : 0.0f;
  else if (N == 7)
    f = abs (stationXY.x) > 0.25f * radius ? 1.0f : 0.0f;
  else if (N == 8)
    f = 1.0f;
  // Bars
  if ((N == 1) || (N == 3))
    f = max (f, band (stationXY.x, w));
  if (N == 5)
    f = max (f, stationXY.x < 0.0f ? band (stationXY.y, w) : 0.0f);
  if (N == 9)
    f = max (band ((stationXY.x - stationXY.y) / sqrt (2.0f), w), band ((stationXY.x + stationXY.y) / sqrt (2.0f), w));
  if (N < 0)
    f = band ((stationXY.x - stationXY.y) / sqrt (2.0f), w);
  a = max (a, inside * f);

  if (a <= 0.0f)
    discard;
  color = vec4 (color0.rgb, color0.a * a);
  if (light)
    color.rgb = lightFactor (normalize (lightNormal)) * color.rgb;
}
