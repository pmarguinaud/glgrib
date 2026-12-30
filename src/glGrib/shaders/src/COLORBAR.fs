#include "version.h"
#include "palette.h"
#include "isofill/buffer_index.h"
#include "isofill/pattern.h"

flat in int rank;
in vec2 boxPos;

out vec4 color;

uniform int rank2rgba[256];
uniform vec4 frame_color;
uniform int nclass = 0;        // > 0 : boxes of classes filled with patterns
uniform bool rect = false;     // A single rectangle : 
uniform int rectClass = -1;    // class with a pattern,
uniform int rectRank = -1;     // or rank in the palette, 
uniform vec4 rectColor;        // or this colour
uniform vec4 rectOutline = vec4 (0., 0., 0., 0.);  // One pixel ; none if transparent
uniform vec4 background = vec4 (1., 1., 1., 1.);

// Box of a class : pattern over the background, outline of one pixel

vec4 boxColor ()
{
  float y = boxPos.y * nclass;
  int k = clamp (int (floor (y)), 0, nclass - 1);
  vec4 c = patternColor (k, gl_FragCoord.xy);
  c += vec4 (background.rgb, 1.) * background.a * (1. - c.a);

  vec2 w = vec2 (fwidth (boxPos.x), fwidth (y));
  vec2 e = vec2 (min (boxPos.x, 1. - boxPos.x), min (y - k, k + 1 - y)) / w;
  // Black or white, whichever is seen on the background
  float l = dot (background.rgb, vec3 (0.3, 0.59, 0.11)) * background.a;
  if (min (e.x, e.y) < 0.75)
    return vec4 (vec3 (l > 0.5 ? 0. : 1.), 1.);

  return patternFinish (c);
}

vec4 rectangleColor ()
{
  vec2 e = min (boxPos, 1. - boxPos) / vec2 (fwidth (boxPos.x), fwidth (boxPos.y));
  if ((rectOutline.a > 0.) && (min (e.x, e.y) < 1.))
    return rectOutline;
  if (rectClass >= 0)
    {
      vec4 c = patternColor (rectClass, gl_FragCoord.xy);
      c += vec4 (background.rgb, 1.) * background.a * (1. - c.a);
      return patternFinish (c);
    }
  return rectRank >= 0 ? rgba_[rectRank] : rectColor;
}

void main ()
{
  if (rect)
    {
      color = rectangleColor ();
      return;
    }
  if ((nclass > 0) && (rank >= 0))
    {
      color = boxColor ();
      return;
    }
  color = rank < 0 ? frame_color : rgba_[rank2rgba[rank]];
}
