#include "glGrib/Image.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Buffer.h"
#include "glGrib/Resolve.h"

#include <iostream>
#include <cmath>

namespace glGrib
{

void Image::setup (const OptionsImage & o)
{
  opts = o;

  if (! o.on)
    return;

  BufferPtr<unsigned char> rgb;
  int w, h;

  // Same search path as the landscape and the fonts; a bad image is not fatal
  try
    {
      Bitmap (Resolve (opts.path), rgb, &w, &h);
    }
  catch (const std::exception & e)
    {
      std::cout << "Cannot load image : " << e.what () << std::endl;
      return;
    }

  texture = OpenGLTexturePtr (w, h, rgb);
  width = w;
  height = h;

  setReady ();
}

void Image::box (float * x0, float * y0, float * x1, float * y1) const
{
  *x0 = opts.x0; *y0 = opts.y0;
  *x1 = opts.x1; *y1 = opts.y1;

  // No alignment : the picture is stretched over the box
  if ((opts.align == "") || (width <= 0) || (height <= 0))
    return;

  // Keep the aspect ratio of the picture inside the box (x and y in window heights)
  const float bw = opts.x1 - opts.x0, bh = opts.y1 - opts.y0;
  float w = bw, h = bw * height / width;
  if (std::abs (h) > std::abs (bh))
    {
      h = bh;
      w = bh * width / height;
    }

  const int a = str2align (opts.align);

  if (a & CX)
    *x0 = opts.x0 + 0.5f * (bw - w);
  else if (a & EX)
    *x0 = opts.x1 - w;
  *x1 = *x0 + w;

  if (a & CY)
    *y0 = opts.y0 + 0.5f * (bh - h);
  else if (a & NY)
    *y0 = opts.y1 - h;
  *y1 = *y0 + h;
}

void Image::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  Program * program = Program::load ("IMAGE");
  program->use ();

  program->set ("MVP", MVP);
  float x0, y0, x1, y1;
  box (&x0, &y0, &x1, &y1);

  program->set ("x0", x0);
  program->set ("y0", y0);
  program->set ("x1", x1);
  program->set ("y1", y1);

  VAID.bind ();

  texture->bind (0);
  program->set ("tex", 0); 

  drawElements (GL_TRIANGLES, {0, 1, 2, 2, 3, 0});

  VAID.unbind ();

}

}

