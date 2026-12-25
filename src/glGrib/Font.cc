#include "glGrib/Font.h"
#include "glGrib/Shader.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Resolve.h"
#include "glGrib/Buffer.h"
#include "glGrib/Png.h"

#include <map>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace glGrib
{

namespace
{
class cache_t : public std::map <std::string,FontPtr>
{
};
// Never destroyed at exit, where no context is current : cleared with the last context (glContextDestroyed)
cache_t & cache = * new cache_t ();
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
  program->set ("sdf", sdf);

}

void Font::setupMetrics (const std::string & path)
{
  std::ifstream fh (path);
  if (! fh)
    throw std::runtime_error (std::string ("Cannot open font ") + path);

  std::string dir = path.substr (0, path.find_last_of ('/') + 1);

  // Metrics in em units, atlas rectangles in pixels (top-left origin)
  struct entry_t { unsigned cp; int x, y, w, h; float bx, by, advance; };
  std::vector<entry_t> entries;
  std::string atlas;
  int W = 0, H = 0, em = 0;
  float ascender = 0.0f, descender = 0.0f, capheight = 0.0f;
  int spread = 0;
  std::vector<std::pair<std::pair<unsigned,unsigned>,float>> kerns;

  std::string line;
  while (std::getline (fh, line))
    {
      std::istringstream is (line);
      std::string key;
      if (! (is >> key) || (key[0] == '#'))
        continue;
      if (key == "atlas")
        is >> atlas >> W >> H;
      else if (key == "em")
        is >> em;
      else if (key == "ascender")
        is >> ascender;
      else if (key == "descender")
        is >> descender;
      else if (key == "capheight")
        is >> capheight;
      else if (key == "sdf")
        is >> spread;
      else if (key == "glyph")
        {
          entry_t e;
          is >> e.cp >> e.x >> e.y >> e.w >> e.h >> e.bx >> e.by >> e.advance;
          entries.push_back (e);
        }
      else if (key == "kern")
        {
          unsigned a, b; float k;
          is >> a >> b >> k;
          kerns.push_back (std::make_pair (std::make_pair (a, b), k));
        }
    }

  if ((atlas == "") || (em == 0) || entries.empty ())
    throw std::runtime_error (std::string ("Bad font ") + path);

  BufferPtr<unsigned char> rgb;
  int w, h;
  ReadPng (dir + atlas, &w, &h, rgb, GL_RGB);
  if ((w != W) || (h != H))
    throw std::runtime_error (std::string ("Bad atlas size in ") + path);

  // Unit of length : the height of a line; the pen is at the bottom of the
  // line, posb below the baseline
  float lh = ascender - descender;
  posb = - descender / lh;
  posu = (ascender - capheight) / lh;

  // SDF : texture value 128 / 255 on the outline, 128 / spread per pixel
  // of the atlas (em pixels per em)
  if (spread > 0)
    {
      sdf = (255.0f * spread) / (128.0f * em * lh);
      maxHalo = 0.8f * spread / (em * lh);
    }

  glyphs.clear ();
  for (const auto & e : entries)
    {
      glyph_t g;
      // The image is stored bottom row first
      g.u0 = static_cast<float> (e.x) / W;
      g.u1 = static_cast<float> (e.x + e.w) / W;
      g.v0 = static_cast<float> (H - e.y - e.h) / H;
      g.v1 = static_cast<float> (H - e.y) / H;
      g.bx = e.bx / lh;
      g.by = e.by / lh + posb;
      g.w = static_cast<float> (e.w) / em / lh;
      g.h = static_cast<float> (e.h) / em / lh;
      g.advance = e.advance / lh;
      cmap[e.cp] = glyphs.size ();
      glyphs.push_back (g);
    }

  for (const auto & k : kerns)
    kerning[std::make_pair (static_cast<char32_t> (k.first.first), static_cast<char32_t> (k.first.second))] = k.second / lh;

  blank = cmap.count (U' ') ? cmap[U' '] : 0;

  // Typical width : the advance of a digit
  aspect = cmap.count (U'0') ? glyphs[cmap[U'0']].advance : 0.5f;

  // Fixed width font : all advances equal
  fixedAdvance = glyphs[0].advance;
  for (const auto & g : glyphs)
    if (g.advance != fixedAdvance)
      fixedAdvance = 0.0f;

  // Box for missing characters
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

void Font::setup (const OptionsFont & o)
{
  opts = o;

  // Atlas with metrics
  const std::string & path = opts.bitmap.path;
  if ((path.size () > 4) && (path.substr (path.size () - 4) == ".txt"))
    {
      setupMetrics (Resolve (path));
      return;
    }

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
