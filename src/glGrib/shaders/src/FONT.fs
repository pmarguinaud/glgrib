#include "version.h"

in
#include "FONT_VS.h"

out vec4 color;

uniform sampler2D tex;

uniform float xoff[30];
uniform float yoff[30];
uniform int nx = 0;
uniform int ny = 0;
uniform float aspect = 1.0;
uniform float scale = 1.0;
uniform vec4 color0;
uniform vec4 color1;

void main ()
{
  float dx = scale * aspect;
  float dy = scale;
  int letterVal = int (round (font_vs.fletterVal));

  int ix = int (mod (letterVal, nx));
  int iy = int (letterVal / nx);

  float tx = (font_vs.fragmentPos.x - font_vs.fletterPos.x) / dx;
  float ty = (font_vs.fragmentPos.y - font_vs.fletterPos.y) / dy;

  tx = xoff[ix] + tx * (xoff[ix+1] - xoff[ix]);
  ty = yoff[iy] + ty * (yoff[iy+1] - yoff[iy]);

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
