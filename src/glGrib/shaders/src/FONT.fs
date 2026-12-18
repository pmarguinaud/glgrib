#include "version.h"

in
#include "FONT_VS.h"

out vec4 color;

uniform sampler2D tex;

uniform vec4 color0;
uniform vec4 color1;

void main ()
{
  // Position in the box of the letter, then in its rectangle of the atlas
  float tx = (font_vs.fragmentPos.x - font_vs.fletterPos.x) / font_vs.fletterSize.x;
  float ty = (font_vs.fragmentPos.y - font_vs.fletterPos.y) / font_vs.fletterSize.y;

  vec4 uv = font_vs.fletterUV;
  tx = uv.x + tx * (uv.z - uv.x);
  ty = uv.y + ty * (uv.w - uv.y);

  vec4 col = texture (tex, vec2 (tx, ty));


  float a = col.r;

  bool usebg = color1.a > 0.0f;

  if (usebg)
    {
      color.r = color1.r * a + (1.0 - a) * color0.r;
      color.g = color1.g * a + (1.0 - a) * color0.g;
      color.b = color1.b * a + (1.0 - a) * color0.b;
      color.a = color1.a * a + (1.0 - a) * color0.a;
    }
  else
    {
      color.r = color0.r;
      color.g = color0.g;
      color.b = color0.b;
      color.a = 1 - a;
    }

  // Transparent fragments must not write the depth buffer : they would hide
  // overlapping strings drawn later at the same depth; the threshold drops the
  // faint fringe of linear filtering (atlas texels slightly below white)
  if (color.a < 0.05f)
    discard;

}
