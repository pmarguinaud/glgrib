// Lines with a width in pixels : each segment A B is drawn as two triangles (6 vertices), a
// band widened on the screen by half of the width on all sides; the fragment shader rounds its
// ends (thicklinefrag.h), so that the segments of a line are joined

uniform float line_width = 0.0;            // Pixels; 0 : thin lines (GL_LINES, GL_LINE_STRIP)
uniform vec2  viewport = vec2 (1.0, 1.0);  // Size of the window, pixels

// Vertices of the band : is this corner at the end B of the segment ?
bool thickLineAtB (int corner)
{
  return (corner >= 1) && (corner <= 3);
}

// A, B : ends of the segment (clip coordinates)
// cap : position along the segment from A and across it, and length of the segment (pixels)
vec4 thickLine (vec4 A, vec4 B, int corner, out vec3 cap)
{
  cap = vec3 (0.0, 0.0, 0.0);

  // Behind the eye
  if ((A.w <= 0.0) || (B.w <= 0.0))
    return vec4 (0.0, 0.0, 0.0, 1.0);

  vec2 a = 0.5 * viewport * A.xy / A.w;
  vec2 b = 0.5 * viewport * B.xy / B.w;
  float len = length (b - a);
  bool atB = thickLineAtB (corner);
  vec4 P = atB ? B : A;

  // Unused segments are points : nothing to draw
  if (len < 1.0e-4)
    return P;

  float h = 0.5 * line_width;
  vec2 t = (b - a) / len, n = vec2 (-t.y, +t.x);
  float side = ((corner >= 2) && (corner <= 4)) ? +1.0 : -1.0;
  float x = atB ? +h : -h;

  cap = vec3 (atB ? len + h : -h, side * h, len);
  P.xy = P.xy + P.w * 2.0 * (x * t + side * h * n) / viewport;

  return P;
}
