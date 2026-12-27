#include "glGrib/Jpeg.h"

#include <cstdio>
#include <csetjmp>
#include <stdexcept>
#include <string>
#include <jpeglib.h>

namespace glGrib
{

namespace
{

// libjpeg reports errors through a callback : jump back to the caller
struct error_t
{
  jpeg_error_mgr pub;
  jmp_buf jmp;
  char message[JMSG_LENGTH_MAX];
};

void errorExit (j_common_ptr cinfo)
{
  error_t * err = reinterpret_cast<error_t *> (cinfo->err);
  (*cinfo->err->format_message) (cinfo, err->message);
  longjmp (err->jmp, 1);
}

}

void ReadJpeg (const std::string & filename, int * pwidth, int * pheight,
               BufferPtr<unsigned char> & pixels, int sizemax)
{
  FILE * fp = fopen (filename.c_str (), "rb");
  if (fp == nullptr)
    throw std::runtime_error ("Cannot open file : " + filename);

  jpeg_decompress_struct cinfo;
  error_t err;
  cinfo.err = jpeg_std_error (&err.pub);
  err.pub.error_exit = errorExit;

  if (setjmp (err.jmp))
    {
      jpeg_destroy_decompress (&cinfo);
      fclose (fp);
      throw std::runtime_error ("Failed decoding JPEG image " + filename + " : " + err.message);
    }

  jpeg_create_decompress (&cinfo);
  jpeg_stdio_src (&cinfo, fp);
  jpeg_read_header (&cinfo, TRUE);

  const int width = cinfo.image_width, height = cinfo.image_height;

  if ((sizemax > 0) && ((width > sizemax) || (height > sizemax)))
    {
      jpeg_destroy_decompress (&cinfo);
      fclose (fp);
      throw std::runtime_error ("Image is too large to be used as a texture (" + std::to_string (width)
                              + "x" + std::to_string (height) + ", maximum " + std::to_string (sizemax) 
                              + ") : " + filename);
    }

  cinfo.out_color_space = JCS_RGB;
  jpeg_start_decompress (&cinfo);

  const size_t rowsize = 3 * static_cast<size_t> (width);

  pixels = BufferPtr<unsigned char> (rowsize * height);

  // Rows are decoded bottom-up into the final buffer
  while (cinfo.output_scanline < cinfo.output_height)
    {
      JSAMPROW row = &pixels[0] + (height - 1 - cinfo.output_scanline) * rowsize;
      jpeg_read_scanlines (&cinfo, &row, 1);
    }

  jpeg_finish_decompress (&cinfo);
  jpeg_destroy_decompress (&cinfo);
  fclose (fp);

  *pwidth  = width;
  *pheight = height;
}

bool IsJpeg (const std::string & filename)
{
  unsigned char magic[3] = {0, 0, 0};
  FILE * fp = fopen (filename.c_str (), "rb");
  if (fp == nullptr)
    return false;
  const size_t n = fread (magic, 1, 3, fp);
  fclose (fp);
  return (n == 3) && (magic[0] == 0xFF) && (magic[1] == 0xD8) && (magic[2] == 0xFF);
}

}
