// fontatlas : make a glgrib font atlas from a TrueType/OpenType font.
//
// Writes NAME.png (glyphs packed in a grayscale image, black ink on a white
// background, as the bitmap atlases) and NAME.txt (metrics : font, glyphs,
// kerning pairs; lengths in em units). See share/doc/string/PLAN.md.
//
// With --sdf SPREAD, the image holds a signed distance field (FreeType SDF
// renderer): 128 on the outline, brighter inside, 128 / SPREAD per pixel of
// the atlas, 0 beyond SPREAD pixels outside.
//
// usage : fontatlas [--sdf SPREAD] [--all | --chars LIST] FONT.ttf NAME [EM]
//   EM : size of the em in the atlas, in pixels (default 48)
//
// The character set is set S2 of PLAN.md (5.1). Characters missing from the
// font are skipped (glgrib draws them as a box). With --all, every character
// of the font is taken instead (symbol fonts, such as the weather symbols); with
// --chars, the characters of LIST (hexadecimal code points, separated by commas).

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H

#include <png.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

// Character set S2
std::vector<char32_t> characterSet ()
{
  std::vector<char32_t> cps;
  auto range = [&cps] (char32_t a, char32_t b) { for (char32_t c = a; c <= b; c++) cps.push_back (c); };
  range (0x0020, 0x007E);  // ASCII
  range (0x00A0, 0x00FF);  // Latin-1
  range (0x0100, 0x017F);  // Latin Extended-A
  range (0x0218, 0x021B);  // Romanian comma below
  range (0x0384, 0x03CE);  // Greek
  range (0x0400, 0x045F);  // Cyrillic
  range (0x0490, 0x0491);  // Ukrainian Ghe with upturn
  range (0x2070, 0x2071);  // Superscripts
  range (0x2074, 0x207F);
  range (0x2080, 0x208E);  // Subscripts
  for (char32_t c : {0x2030, 0x2032, 0x2033, 0x2190, 0x2191, 0x2192, 0x2193, 0x2196, 0x2197,
                     0x2198, 0x2199, 0x2212, 0x2248, 0x2260, 0x2264, 0x2265, 0x221E, 0x2103,
                     0x2022, 0x2026})
    cps.push_back (c);
  return cps;
}

class glyph_t
{
public:
  char32_t cp = 0;
  FT_UInt index = 0;
  int w = 0, h = 0;          // Size of the bitmap (pixels)
  int left = 0, top = 0;     // Bitmap offset from the pen (pixels, top is upwards)
  float advance = 0.0f;      // Pixels
  std::vector<unsigned char> pixels;  // Coverage, w * h, top row first
  int x = 0, y = 0;          // Position in the atlas (top-left origin)
};

void die (const std::string & mess)
{
  fprintf (stderr, "fontatlas: %s\n", mess.c_str ());
  exit (1);
}

void writePng (const std::string & file, int width, int height, const std::vector<unsigned char> & gray)
{
  FILE * fp = fopen (file.c_str (), "wb");
  if (fp == nullptr)
    die ("cannot open " + file);
  png_structp png = png_create_write_struct (PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct (png);
  if (setjmp (png_jmpbuf (png)))
    die ("cannot write " + file);
  png_init_io (png, fp);
  png_set_IHDR (png, info, width, height, 8, PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info (png, info);
  for (int j = 0; j < height; j++)
    png_write_row (png, const_cast<png_bytep> (&gray[j * width]));
  png_write_end (png, nullptr);
  png_destroy_write_struct (&png, &info);
  fclose (fp);
}

}

int main (int argc, char * argv[])
{
  int spread = 0;  // SDF if > 0
  if ((argc > 2) && (std::string (argv[1]) == "--sdf"))
    {
      spread = atoi (argv[2]);
      if ((spread < 2) || (spread > 32))
        die ("the spread must be between 2 and 32");
      argc -= 2; argv += 2;
    }
  bool all = false;  // Every character of the font
  if ((argc > 1) && (std::string (argv[1]) == "--all"))
    {
      all = true;
      argc -= 1; argv += 1;
    }

  std::vector<char32_t> chars;  // Given characters
  if ((argc > 2) && (std::string (argv[1]) == "--chars"))
    {
      for (const char * p = argv[2]; *p; )
        {
          char * q;
          chars.push_back (strtoul (p, &q, 16));
          if ((q == p) || ((*q != ',') && (*q != 0)))
            die (std::string ("wrong list of characters ") + argv[2]);
          p = *q ? q + 1 : q;
        }
      argc -= 2; argv += 2;
    }

  if ((argc < 3) || (argc > 4))
    die ("usage : fontatlas [--sdf SPREAD] [--all | --chars LIST] FONT.ttf NAME [EM]");

  const std::string ttf = argv[1], name = argv[2];
  const int em = argc > 3 ? atoi (argv[3]) : 48;
  const int pad = 2;  // Blank pixels around each glyph (no bleeding with linear filtering)

  FT_Library lib;
  FT_Face face;
  if (FT_Init_FreeType (&lib))
    die ("cannot initialize FreeType");
  if (spread > 0)
    {
      FT_Int s = spread;
      if (FT_Property_Set (lib, "sdf", "spread", &s) || FT_Property_Set (lib, "bsdf", "spread", &s))
        die ("cannot set the spread");
    }
  if (FT_New_Face (lib, ttf.c_str (), 0, &face))
    die ("cannot open " + ttf);
  if (FT_Set_Pixel_Sizes (face, 0, em))
    die ("cannot set the size");

  const float upem = face->units_per_EM;

  // Render the glyphs
  std::vector<char32_t> cps;
  if (all)
    {
      FT_UInt index;
      for (FT_ULong c = FT_Get_First_Char (face, &index); index != 0; c = FT_Get_Next_Char (face, c, &index))
        cps.push_back (static_cast<char32_t> (c));
    }
  else if (! chars.empty ())
    cps = chars;
  else
    cps = characterSet ();

  const bool symbols = all || (! chars.empty ());

  std::vector<glyph_t> glyphs;
  for (char32_t cp : cps)
    {
      FT_UInt index = FT_Get_Char_Index (face, cp);
      if (index == 0)
        continue;
      if (FT_Load_Glyph (face, index, FT_LOAD_DEFAULT))
        die ("cannot load a glyph");
      // Symbol fonts have contours which overlap, and the distances computed from the outline
      // are wrong there (parts missing or filled) : they are computed from the bitmap instead
      if (((spread == 0) || symbols) && FT_Render_Glyph (face->glyph, FT_RENDER_MODE_NORMAL))
        die ("cannot render a glyph");
      if ((spread > 0) && ((! symbols) || (face->glyph->bitmap.width > 0)) && FT_Render_Glyph (face->glyph, FT_RENDER_MODE_SDF))
        die ("cannot render the distance field of a glyph");
      const FT_GlyphSlot slot = face->glyph;
      const FT_Bitmap & bm = slot->bitmap;
      glyph_t g;
      g.cp = cp; g.index = index;
      g.w = bm.width; g.h = bm.rows;
      g.left = slot->bitmap_left; g.top = slot->bitmap_top;
      g.advance = slot->advance.x / 64.0f;
      g.pixels.resize (g.w * g.h);
      for (int j = 0; j < g.h; j++)
        for (int i = 0; i < g.w; i++)
          g.pixels[j * g.w + i] = bm.buffer[j * bm.pitch + i];
      glyphs.push_back (g);
    }

  // Cap height : top of 'H' (the SDF bitmap extends spread pixels beyond the outline)
  float capHeight = 0.0f;
  for (const auto & g : glyphs)
    if (g.cp == U'H')
      capHeight = (g.top - spread) / static_cast<float> (em);
  // No 'H' (symbol fonts) : the top of the tallest glyph
  if (capHeight == 0.0f)
    for (const auto & g : glyphs)
      capHeight = std::max (capHeight, (g.top - spread) / static_cast<float> (em));

  // Shelf packing, tallest glyphs first, into the smallest square (multiple of 64)
  std::vector<glyph_t *> order;
  for (auto & g : glyphs)
    order.push_back (&g);
  std::sort (order.begin (), order.end (), [] (const glyph_t * a, const glyph_t * b) { return a->h > b->h; });

  int side = 64;
  while (true)
    {
      int x = 0, y = 0, row = 0;
      bool ok = true;
      for (auto g : order)
        {
          int w = g->w + 2 * pad, h = g->h + 2 * pad;
          if (x + w > side)
            {
              x = 0; y += row; row = 0;
            }
          if (y + h > side)
            {
              ok = false;
              break;
            }
          g->x = x + pad; g->y = y + pad;
          x += w; row = std::max (row, h);
        }
      if (ok)
        break;
      side += 64;
    }

  // Atlas : white background, black ink; SDF : as rendered, 0 outside
  std::vector<unsigned char> atlas (side * side, spread > 0 ? 0 : 255);
  for (const auto & g : glyphs)
    for (int j = 0; j < g.h; j++)
      for (int i = 0; i < g.w; i++)
        atlas[(g.y + j) * side + g.x + i] = spread > 0 ? g.pixels[j * g.w + i] : 255 - g.pixels[j * g.w + i];

  writePng (name + ".png", side, side, atlas);

  // Metrics
  FILE * fp = fopen ((name + ".txt").c_str (), "w");
  if (fp == nullptr)
    die ("cannot open " + name + ".txt");

  std::string base = name.substr (name.find_last_of ('/') + 1);

  fprintf (fp, "# glgrib font atlas, made by fontatlas from %s (%s %s)\n",
           ttf.substr (ttf.find_last_of ('/') + 1).c_str (), face->family_name, face->style_name);
  fprintf (fp, "# Lengths in em units; glyph : code point, rectangle in the atlas (pixels, top-left origin),\n");
  fprintf (fp, "# box of the rectangle relative to the pen on the baseline (left, bottom), advance\n");
  if (spread > 0)
    fprintf (fp, "# Signed distance field : 128 on the outline, 128 / spread per pixel, brighter inside\n");
  fprintf (fp, "atlas %s.png %d %d\n", base.c_str (), side, side);
  fprintf (fp, "em %d\n", em);
  fprintf (fp, "ascender %.6f\n", face->ascender / upem);
  fprintf (fp, "descender %.6f\n", face->descender / upem);
  fprintf (fp, "capheight %.6f\n", capHeight);
  if (spread > 0)
    fprintf (fp, "sdf %d\n", spread);

  for (const auto & g : glyphs)
    {
      // Rectangle with its padding : the box starts pad pixels before the ink
      int x = g.x - pad, y = g.y - pad, w = g.w + 2 * pad, h = g.h + 2 * pad;
      float bx = (g.left - pad) / static_cast<float> (em);
      float by = (g.top - g.h - pad) / static_cast<float> (em);
      fprintf (fp, "glyph %u %d %d %d %d %.6f %.6f %.6f\n", static_cast<unsigned> (g.cp),
               x, y, w, h, bx, by, g.advance / em);
    }

  // Kerning pairs (kern table)
  int nkern = 0;
  if (FT_HAS_KERNING (face))
    for (const auto & a : glyphs)
      for (const auto & b : glyphs)
        {
          FT_Vector k;
          if (FT_Get_Kerning (face, a.index, b.index, FT_KERNING_UNSCALED, &k))
            continue;
          if (k.x == 0)
            continue;
          fprintf (fp, "kern %u %u %.6f\n", static_cast<unsigned> (a.cp), static_cast<unsigned> (b.cp), k.x / upem);
          nkern++;
        }

  fclose (fp);

  printf ("%s : %zu glyphs, %d kerning pairs, atlas %d x %d\n", name.c_str (), glyphs.size (), nkern, side, side);

  FT_Done_Face (face);
  FT_Done_FreeType (lib);
  return 0;
}
