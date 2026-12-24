#include "glGrib/Bitmap.h"

#include <stdexcept>
#include <fstream>
#include <iostream>
#include <vector>
#include <cstdlib>

namespace glGrib
{

namespace
{

int S4 (const unsigned char * h)
{
  return static_cast<int> (h[0] + 256u * (h[1] + 256u * (h[2] + 256u * h[3])));
}

int S2 (const unsigned char * h)
{
  return h[0] + 256 * h[1];
}
  
}
  
// An uncompressed BMP file, 24 or 32 bits (BGR or BGRX), bottom-up or top-down;
// rgb holds the RGB pixels, bottom row first
void Bitmap (const std::string & file, 
             BufferPtr<unsigned char> & rgb, 
             int * width, int * height)
{
  auto fail = [&file] (const std::string & mess)
  {
    throw std::runtime_error (mess + " : " + file);
  };

  unsigned char h[54];
  std::ifstream fh (file, std::ios::in | std::ifstream::binary);

  if (! fh)
    fail ("Cannot open BMP file");

  if (! fh.read (reinterpret_cast<char*> (&h[0]), sizeof (h)))
    fail ("Cannot read BMP file");

  if ((h[0] != 'B') || (h[1] != 'M'))
    fail ("Not a BMP file");

  int ioff = S4 (&h[10]); 
  int hsiz = S4 (&h[14]);
  int ncol = S4 (&h[18]);
  int nrow = S4 (&h[22]);
  int bpp  = S2 (&h[28]);
  int comp = S4 (&h[30]);

  // BITMAPINFOHEADER or a later version
  if (hsiz < 40)
    fail ("Unsupported BMP header");

  // BI_RGB; BI_BITFIELDS is accepted for 32 bits with the masks of BGRX
  bool masks = false;
  if ((comp == 3) && (bpp == 32))
    {
      unsigned char m[12];
      if (! fh.read (reinterpret_cast<char*> (&m[0]), sizeof (m)))
        fail ("Cannot read BMP file");
      masks = (S4 (&m[0]) == 0x00ff0000) && (S4 (&m[4]) == 0x0000ff00) && (S4 (&m[8]) == 0x000000ff);
    }

  if (! ((comp == 0) || masks))
    fail ("Compressed BMP files are not supported");

  if ((bpp != 24) && (bpp != 32))
    fail ("Only 24 and 32-bit BMP files are supported, not " + std::to_string (bpp));

  // A negative height : rows are stored top-down
  bool topdown = nrow < 0;
  nrow = std::abs (nrow);

  if ((ncol <= 0) || (nrow <= 0) || (ncol > 65536) || (nrow > 65536))
    fail ("Bad BMP image size");

  // Rows are padded to 4 bytes
  const int nbyte = bpp / 8;
  const size_t stride = ((static_cast<size_t> (ncol) * nbyte) + 3) & ~static_cast<size_t> (3);

  std::vector<unsigned char> data (stride * nrow);

  if (! fh.seekg (ioff))
    fail ("Cannot seek BMP file");

  if (! fh.read (reinterpret_cast<char*> (data.data ()), data.size ()))
    fail ("Cannot read BMP file");

  rgb = BufferPtr<unsigned char> (3 * ncol * nrow);

#pragma omp parallel for
  for (int j = 0; j < nrow; j++)
    {
      const unsigned char * row = &data[stride * (topdown ? nrow - 1 - j : j)];
      for (int i = 0; i < ncol; i++)
        {
          const unsigned char * p = &row[nbyte * i];
          rgb[3*(ncol*j+i)+0] = p[2];
          rgb[3*(ncol*j+i)+1] = p[1];
          rgb[3*(ncol*j+i)+2] = p[0];
        }
    }
  
  *width = ncol;
  *height = nrow;
}
  
}
