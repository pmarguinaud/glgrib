#include "glGrib/Font.h"
#include "glGrib/Shader.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Resolve.h"
#include "glGrib/Buffer.h"

#include <map>

namespace glGrib
{

namespace
{
class cache_t : public std::map <std::string,FontPtr>
{
};
cache_t cache;
};

void Font::clearCache ()
{
  cache.clear ();
}


FontPtr getGlGribFontPtr (const OptionsFont & opts)
{
  auto it = cache.find (opts.bitmap.path);
  FontPtr font;
  if (it != cache.end ())
    { 
      font = it->second;
    }
  else
    {
      font = std::make_shared<Font> ();
      font->setup (opts);
      cache.insert (std::pair<std::string,FontPtr> (opts.bitmap.path, font));
    }
  return font;
}

void Font::select () const
{
  Program * program = Program::load ("FONT");
  program->use ();
  texture->bind (0);
  program->set ("tex", 0);

}

void Font::setup (const OptionsFont & o)
{
  opts = o;
  BufferPtr<unsigned char> rgb;
  int w, h;
  std::vector<int> ioff, joff;
  std::vector<float> xoff, yoff;

  Bitmap (Resolve (opts.bitmap.path), rgb, &w, &h);

  for (int i = 0, p = w * (h - 2); i < w; i++, p += 1)
    if ((rgb[3*p+0] == 255) && (rgb[3*p+1] == 0) && (rgb[3*p+2] == 0))
      {
        xoff.push_back (static_cast<float> (i+1)/ static_cast<float> (w));
        ioff.push_back (i+1);
      }

  for (int j = 0, p = 1; j < h; j++, p += w)
    if ((rgb[3*p+0] == 255) && (rgb[3*p+1] == 0) && (rgb[3*p+2] == 0))
      {
        yoff.push_back (static_cast<float> (j+1)/ static_cast<float> (h));
        joff.push_back (j+1);
      }

  for (int p = 0; p < w * h; p++)
    if ((rgb[3*p+0] == 255) && (rgb[3*p+1] == 0) && (rgb[3*p+2] == 0))
      { 
        rgb[3*p+0] = 255;
	rgb[3*p+1] = 255; 
	rgb[3*p+2] = 255;
      }

  nx = xoff.size ()-1;
  ny = yoff.size ()-1;


  int rank, ix, iy, pp;

  // Look at nuber of pixels below letter 'i'
  rank = map ('i'); ix = rank % nx; iy = rank / nx;

  pp = 0;
  for (int j = joff[iy]; j < joff[iy+1]; j++)
    for (int i = ioff[ix]; i < ioff[ix+1]; i++)
      {
        int p = j * w + i;
        if (rgb[3*p+0] < 200)
          {
            pp = j - joff[iy];
            goto found_b;
          }
      }
found_b:
  posb = static_cast<float> (pp) / static_cast<float> (joff[1] - joff[0]);
  
  // Look at number of pixels above letter 'F'
  rank = map ('F'); ix = rank % nx; iy = rank / nx;

  pp = 0;
  for (int j = joff[iy+1]-1; j > joff[iy]; j--)
   for (int i = ioff[ix]; i < ioff[ix+1]; i++)
      {
        int p = j * w + i;
        if (rgb[3*p+0] < 200)
          {
            pp = joff[iy+1]-1 - j;
            goto found_u;
          }
      }
found_u:
  posu = static_cast<float> (pp) / static_cast<float> (joff[1] - joff[0]);

  
  aspect = (static_cast<float> (w) / static_cast<float> (nx)) / (static_cast<float> (h) / static_cast<float> (ny));

  // One glyph per cell : the cell is the box of the glyph, and all glyphs 
  // have the same advance
  glyphs.resize (nx * ny);
  for (int iy = 0; iy < ny; iy++)
    for (int ix = 0; ix < nx; ix++)
      {
        glyph_t & g = glyphs[iy * nx + ix];
        g.u0 = xoff[ix]; g.u1 = xoff[ix+1];
        g.v0 = yoff[iy]; g.v1 = yoff[iy+1];
        g.w = aspect; g.h = 1.0f;
        g.advance = aspect;
      }
  fixedAdvance = aspect;

  // Box for missing characters : outline from the baseline to the top of the
  // capitals, in a cell
  {
    glyph_t g;
    g.u0 = -0.1f; g.v0 = posb; g.u1 = 1.0f - posu; g.v1 = 0.06f;
    g.bx = 0.0f; g.by = 0.0f; g.w = aspect; g.h = 1.0f;
    g.advance = aspect;
    box = glyphs.size ();
    glyphs.push_back (g);
  }

  texture = OpenGLTexturePtr (w, h, rgb, GL_RED);

  ready = true;
}

}
