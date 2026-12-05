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
  float a;

  // Derivatives outside of the branch below
  float fx = max (fwidth (tx), 1e-6f), fy = max (fwidth (ty), 1e-6f);

  if (uv.x < 0.0f)
    {
      // Box drawn for a missing character : outline from x = - uv.x to 
      // 1 + uv.x, from y = uv.y to uv.z, edges of width uv.w (relative to the
      // height); distances in pixels, antialiased over one pixel
      float mx = - uv.x;
      float ey = uv.w, ex = uv.w * font_vs.fletterSize.y / font_vs.fletterSize.x;
      float dx = min (tx - mx, 1.0f - mx - tx) / fx;
      float dy = min (ty - uv.y, uv.z - ty) / fy;
      float outer = clamp (min (dx, dy) + 0.5f, 0.0f, 1.0f);
      float inner = clamp (min (dx - ex / fx, dy - ey / fy) + 0.5f, 0.0f, 1.0f);
      a = 1.0f - (outer - inner);
    }
  else
    {
      tx = uv.x + tx * (uv.z - uv.x);
      ty = uv.y + ty * (uv.w - uv.y);
      vec4 col = texture (tex, vec2 (tx, ty));
      a = col.r;
    }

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
