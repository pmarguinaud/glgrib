#include "glGrib/Image.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Buffer.h"
#include "glGrib/Resolve.h"

#include <iostream>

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

  setReady ();
}

void Image::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  Program * program = Program::load ("IMAGE");
  program->use ();

  program->set ("MVP", MVP);
  program->set ("x0", opts.x0);
  program->set ("y0", opts.y0);
  program->set ("x1", opts.x1);
  program->set ("y1", opts.y1);

  VAID.bind ();

  texture->bind (0);
  program->set ("tex", 0); 

  drawElements (GL_TRIANGLES, {0, 1, 2, 2, 3, 0});

  VAID.unbind ();

}

}

