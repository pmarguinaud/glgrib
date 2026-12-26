#include <png.h>
#include <pwd.h>
#include <unistd.h>
#include <time.h>

#include <iostream>
#include <exception>
#include <vector>

#include "glGrib/Png.h"

namespace glGrib
{

namespace
{

const std::string getUserName ()
{
  std::string User = "unknown";
  uid_t uid = geteuid ();
  struct passwd * pw = getpwuid (uid);

  if (pw)
    User = pw->pw_name;

  return User;
}

const std::string getHostName ()
{
  std::string Host = "unknown";
  const size_t len = 256;
  char host_[len+1];

  if (gethostname (host_, len) == 0)
    Host = host_;

  return Host;
}

const std::string getTime ()
{
  std::string Time = "unknown";
  const size_t len = 256;
  char time_[len+1];
  time_t t = time (nullptr);

  if (strftime (time_, len, "%H:%M:%S %d/%m/%Y", localtime (&t)) > 0)
    Time = time_;

  return Time;
}

}

namespace
{

// The libpng calls that may fail, with setjmp; libpng longjmps here on an error, 
// so no C++ object may live in these functions. They return false on an error.

// Read the header, and set the transformations to 8-bit RGBA
bool readInfo (png_structp png, png_infop info, FILE * fp, int * width, int * height, size_t * rowsize)
{
  if (setjmp (png_jmpbuf (png))) 
    return false;

  png_init_io (png, fp);
 
  png_read_info (png, info);
 
  *width = png_get_image_width  (png, info);
  *height = png_get_image_height (png, info);
  png_byte color_type = png_get_color_type   (png, info);
  png_byte bit_depth  = png_get_bit_depth    (png, info);
 
  // Read any color_type into 8bit depth, RGBA format.
  // See http://www.libpng.org/pub/png/libpng-manual.txt
 
  if(bit_depth == 16)
    png_set_strip_16 (png);
 
  if (color_type == PNG_COLOR_TYPE_PALETTE)
    png_set_palette_to_rgb (png);
 
  // PNG_COLOR_TYPE_GRAY_ALPHA is always 8 or 16bit depth.
  if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
    png_set_expand_gray_1_2_4_to_8 (png);
 
  if (png_get_valid (png, info, PNG_INFO_tRNS))
    png_set_tRNS_to_alpha (png);
 
  // These color_type don't have an alpha channel then fill it with 0xff.
  if(color_type == PNG_COLOR_TYPE_RGB  ||
     color_type == PNG_COLOR_TYPE_GRAY ||
     color_type == PNG_COLOR_TYPE_PALETTE)
    png_set_filler (png, 0xFF, PNG_FILLER_AFTER);
 
  if(color_type == PNG_COLOR_TYPE_GRAY ||
     color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
    png_set_gray_to_rgb (png);
 
  png_read_update_info (png, info);
 
  *rowsize = png_get_rowbytes (png, info);

  return true;
}

bool readImage (png_structp png, png_bytep * rows)
{
  if (setjmp (png_jmpbuf (png))) 
    return false;
  png_read_image (png, rows);
  return true;
}

bool writeImage (png_structp png, png_infop info, FILE * fp, png_text * text, int ntext,
                 int width, int height, png_bytep * rows)
{
  if (setjmp (png_jmpbuf (png))) 
    return false;

  png_init_io (png, fp);

  png_set_text (png, info, text, ntext);

  png_set_IHDR (png, info, width, height, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);

  png_write_info (png, info);
  png_write_image (png, rows);
  png_write_end (png, nullptr);

  return true;
}

// Close the file and destroy the libpng structures on every path
class pngRead
{
public:
  ~pngRead ()
  {
    if (fp != nullptr)
      fclose (fp);
    if (png != nullptr)
      png_destroy_read_struct (&png, info != nullptr ? &info : nullptr, nullptr);
  }
  png_structp png = nullptr;
  png_infop info = nullptr;
  FILE * fp = nullptr;
};

class pngWrite
{
public:
  ~pngWrite ()
  {
    if (fp != nullptr)
      fclose (fp);
    if (png != nullptr)
      png_destroy_write_struct (&png, info != nullptr ? &info : nullptr);
  }
  png_structp png = nullptr;
  png_infop info = nullptr;
  FILE * fp = nullptr;
};

}

void ReadPng (const std::string & filename, int * pwidth, int * pheight, 
              BufferPtr<unsigned char> & pixels, GLint format)
{
  auto fail = [&filename] (const std::string & mess)
  {
    throw std::runtime_error (mess + std::string (" : ") + filename);
  };

  if ((format != GL_RGB) && (format != GL_RGBA))
    fail ("Unexpected format");

  pngRead r;

  if (! (r.png = png_create_read_struct (PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr)))
    fail ("Failed creating PNG handle");

  if (! (r.info = png_create_info_struct (r.png)))
    fail ("Failed creating PNG info handle");

  if (! (r.fp = fopen (filename.c_str (), "r")))
    fail ("Cannot open file");

  int width = 0, height = 0;
  size_t rowsize = 0;

  if (! readInfo (r.png, r.info, r.fp, &width, &height, &rowsize))
    fail ("Failed decoding PNG image");

  Buffer<png_bytep> png_rows (height);
  Buffer<png_byte> png_bytes (rowsize * height);
 
  for(int j = 0; j < height; j++) 
    png_rows[j] = &png_bytes[0] + j * rowsize;
 
  if (! readImage (r.png, &png_rows[0]))
    fail ("Failed decoding PNG image");
 
  FILE * fp = r.fp;
  r.fp = nullptr;
  if (fclose (fp) != 0)
    fail ("Cannot close file");
 
  if (format == GL_RGB)
    {
      pixels = BufferPtr<unsigned char>(width * height * 3);
     
      for (int j = 0; j < height; j++)
        for (int i = 0; i < width; i++)
          {
            pixels[3*(width*j+i)+0] = png_rows[height-j-1][4*i+0];
            pixels[3*(width*j+i)+1] = png_rows[height-j-1][4*i+1];
            pixels[3*(width*j+i)+2] = png_rows[height-j-1][4*i+2];
          }
    }
  else
    {
      pixels = BufferPtr<unsigned char>(width * height * 4);
     
      for (int j = 0; j < height; j++)
        for (int i = 0; i < width; i++)
          {
            pixels[4*(width*j+i)+0] = png_rows[height-j-1][4*i+0];
            pixels[4*(width*j+i)+1] = png_rows[height-j-1][4*i+1];
            pixels[4*(width*j+i)+2] = png_rows[height-j-1][4*i+2];
            pixels[4*(width*j+i)+3] = png_rows[height-j-1][4*i+3];
          }
    }
 
  *pwidth = width;
  *pheight = height;
}

void WritePng (const std::string & filename, int width, int height, 
               const BufferPtr<unsigned char> & pixels, const std::string & options,
               bool metadata) 
{
  auto fail = [&filename] (const std::string & mess)
  {
    throw std::runtime_error (mess + std::string (" : ") + filename);
  };

  const size_t format_nchannels = 3;
  size_t nvals = format_nchannels * width * height;
  // Creator and Options always; Author and Time unless metadata is off
  const std::string user = metadata ? getUserName () + std::string ("@") + getHostName () : "",
	            time = metadata ? getTime () : "";
  std::vector<std::pair<const char *, const std::string *>> keys;
  const std::string creator = "glgrib";

  if (metadata)
    keys.push_back (std::make_pair ("Author", &user));
  keys.push_back (std::make_pair ("Creator", &creator));
  keys.push_back (std::make_pair ("Options", &options));
  if (metadata)
    keys.push_back (std::make_pair ("Time", &time));

  const int NTEXT = keys.size ();
  png_text text[4];

  for (int i = 0; i < NTEXT; i++)
    {
      text[i] = png_text ();
      text[i].key = (png_charp)keys[i].first;
      text[i].text = (png_charp)keys[i].second->c_str ();
      text[i].compression = PNG_TEXT_COMPRESSION_NONE;
    }

  Buffer<png_byte> png_bytes (nvals);
  Buffer<png_bytep> png_rows (height);

  for (size_t i = 0; i < nvals; i++)
    png_bytes[i] = pixels[i];

  for (int i = 0; i < height; i++)
     png_rows[height-i-1] = &png_bytes[i*width*format_nchannels];

  pngWrite w;

  if (! (w.png = png_create_write_struct (PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr)))
    fail ("Failed creating PNG handle");
  
  if (! (w.info = png_create_info_struct (w.png)))
    fail ("Failed creating PNG info handle");

  if (! (w.fp = fopen (filename.c_str (), "w")))
    fail ("Cannot open file");

  if (! writeImage (w.png, w.info, w.fp, text, NTEXT, width, height, &png_rows[0]))
    fail ("Failed creating PNG image");

  // The data is written by fclose : an error (eg a full disk) is reported there
  FILE * fp = w.fp;
  w.fp = nullptr;
  if (fclose (fp) != 0)
    fail ("Cannot write file");
}

}
