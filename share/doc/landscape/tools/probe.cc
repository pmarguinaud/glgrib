// Probe of the landscape image loading: decoding time (ReadPng, Bitmap),
// upload time (OpenGLTexture), peak memory, GL limits.
// Usage : probe limits | probe load FILE [RGB|RGBA] | probe direct FILE (prototype of a faster PNG reader)
// See tools/run.sh

#include <glm/glm.hpp>
#include "glGrib/Options.h"
#include "glGrib/Batch.h"
#include "glGrib/Backend.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Png.h"
#include "glGrib/Bitmap.h"

#include <png.h>
#include <sys/resource.h>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <stdexcept>

namespace
{

double now ()
{
  using namespace std::chrono;
  return duration_cast<duration<double>> (steady_clock::now ().time_since_epoch ()).count ();
}

long maxrssMB ()
{
  struct rusage ru;
  getrusage (RUSAGE_SELF, &ru);
  return ru.ru_maxrss / 1024;
}

// Prototype of a faster ReadPng : RGB rows decoded directly into the
// final buffer, bottom-up, without the RGBA filler and the copy
void readPngDirect (const std::string & file, int * pw, int * ph,
                    glGrib::BufferPtr<unsigned char> & pixels)
{
  FILE * fp = fopen (file.c_str (), "rb");
  if (fp == nullptr)
    throw std::runtime_error ("Cannot open " + file);
  png_structp png = png_create_read_struct (PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct (png);
  if (setjmp (png_jmpbuf (png)))
    throw std::runtime_error ("Cannot decode " + file);
  png_init_io (png, fp);
  png_read_info (png, info);
  int w = png_get_image_width (png, info), h = png_get_image_height (png, info);
  png_set_expand (png);
  png_set_strip_16 (png);
  png_set_strip_alpha (png);
  png_set_gray_to_rgb (png);
  png_read_update_info (png, info);
  pixels = glGrib::BufferPtr<unsigned char> (size_t (w) * h * 3);
  std::vector<png_bytep> rows (h);
  for (int j = 0; j < h; j++)
    rows[j] = &pixels[0] + size_t (h - 1 - j) * w * 3;
  png_read_image (png, rows.data ());
  png_destroy_read_struct (&png, &info, nullptr);
  fclose (fp);
  *pw = w; *ph = h;
}

bool endsWith (const std::string & s, const std::string & e)
{
  return (s.size () >= e.size ()) && (s.compare (s.size () - e.size (), e.size (), e) == 0);
}

}

int main (int argc, const char * argv[])
{
  std::string what = argc > 1 ? argv[1] : "limits";

  glGrib::Options opts;
  opts.render.width = 64;
  opts.render.height = 64;
  opts.render.backend = "egl";
  glGrib::glStart (opts.render);
  glGrib::Batch batch (opts);
  auto ctx = batch.getContext ();

  if (what == "limits")
    {
      GLint size, align;
      glGetIntegerv (GL_MAX_TEXTURE_SIZE, &size);
      glGetIntegerv (GL_UNPACK_ALIGNMENT, &align);
      std::cout << "GL_RENDERER          " << glGetString (GL_RENDERER) << std::endl;
      std::cout << "GL_MAX_TEXTURE_SIZE  " << size << std::endl;
      std::cout << "GL_UNPACK_ALIGNMENT  " << align << std::endl;
      return 0;
    }

  std::string file = argv[2];
  GLint format = ((argc > 3) && (std::string (argv[3]) == "RGBA")) ? GL_RGBA : GL_RGB;
  long rss0 = maxrssMB ();

  glGrib::BufferPtr<unsigned char> data;
  int w = 0, h = 0;
  double t0 = now ();
  if (what == "direct")
    readPngDirect (file, &w, &h, data);
  else if (endsWith (file, ".png"))
    glGrib::ReadPng (file, &w, &h, data, format);
  else
    glGrib::Bitmap (file, data, &w, &h);
  double t1 = now ();
  long rss1 = maxrssMB ();

  glGrib::OpenGLTexturePtr tex (w, h, data, format, format);
  glFinish ();
  double t2 = now ();

  int nc = format == GL_RGBA ? 4 : 3;
  std::cout << std::fixed << std::setprecision (2)
            << std::setw (6) << w << " x " << std::setw (5) << h
            << "  decode " << std::setw (5) << (t1 - t0) << " s"
            << "  upload " << std::setw (5) << (t2 - t1) << " s"
            << "  buffer " << std::setw (4) << (long (w) * h * nc) / (1024 * 1024) << " MB"
            << "  peak RSS of decoding " << std::setw (4) << (rss1 - rss0) << " MB"
            << "  texture (RGBA8 in GPU memory) " << std::setw (4) << (long (w) * h * 4) / (1024 * 1024) << " MB"
            << std::endl;
  return 0;
}
