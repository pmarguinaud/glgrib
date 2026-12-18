#include "version.h"

in
#include "FONT_VS.h"

out vec4 color;

uniform sampler2D tex;

uniform vec4 color0;
uniform vec4 color1;
uniform int pass = 1;  // 0 : cells (background), 1 : glyphs
uniform float sdf = 0.0f;   // > 0 : SDF atlas, distance per unit of texture value
uniform float halo = 0.0f;  // > 0 : width of the halo (SDF), same units

void main ()
{
  if (pass == 0)
    {
      color = color1;
      return;
    }

  // Position in the box of the letter, then in its rectangle of the atlas
  float tx = (font_vs.fragmentPos.x - font_vs.fletterPos.x) / font_vs.fletterSize.x;
  float ty = (font_vs.fragmentPos.y - font_vs.fletterPos.y) / font_vs.fletterSize.y;

  vec4 uv = font_vs.fletterUV;
  float a;
  float h = 0.0f;  // Halo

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
      if (sdf > 0.0f)
        {
          // Distance to the outline (positive inside), thresholded over a pixel
          float dist = (col.r - 128.0f / 255.0f) * sdf;
          float w = max (fwidth (dist), 1e-6f);
          a = 1.0f - clamp (dist / w + 0.5f, 0.0f, 1.0f);
          if (halo > 0.0f)
            h = clamp ((dist + halo) / w + 0.5f, 0.0f, 1.0f);
        }
      else
        {
          a = col.r;
        }
    }

  // Ink, on the halo, transparent elsewhere (the background box is drawn by pass 0)
  if (halo > 0.0f)
    {
      color = mix (vec4 (color1.rgb, color1.a * h), color0, 1.0f - a);
    }
  else
    {
      color.r = color0.r;
      color.g = color0.g;
      color.b = color0.b;
      color.a = color0.a * (1.0f - a);
    }

  // Transparent fragments must not write the depth buffer : they would hide
  // overlapping strings drawn later at the same depth; the threshold drops the
  // faint fringe of linear filtering (atlas texels slightly below white)
  if (color.a < 0.05f)
    discard;

}
