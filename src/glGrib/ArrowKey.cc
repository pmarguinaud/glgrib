#include "glGrib/ArrowKey.h"

#include <cstdio>
#include <cmath>
#include <algorithm>

namespace glGrib
{

void ArrowKey::setup (const OptionsArrowKey & o)
{
  opts = o;

  if (! o.on)
    return;

  FontPtr font = getGlGribFontPtr (opts.font);
  aspect = font->getAspect ();

  // Label above the right end of the arrow
  label.setup (font, std::string (20, ' '), opts.position.x, opts.position.y + 0.015, 
               opts.font.bitmap.scale, StringTypes::SE);
  label.setForegroundColor (opts.font.color.foreground);
  label.setBackgroundColor (opts.font.color.background);

  setReady ();
}

void ArrowKey::update (const View & view, float length, float speed, float head, float head_min, float width_)
{
  if (! isReady ())
    return;

  width = width_;
  viewport = glm::vec2 (view.getWidth (), view.getHeight ());

  if (length <= 0.0f)
    {
      frac = 0.0f;
      return;
    }

  // Distance on the sphere per fraction of the height of the window, at the centre of the view
  const float f0 = 0.01f;
  float dist = view.fracToDistAtNadir (f0) / f0;

  frac = length / dist;

  float height = static_cast<float> (view.getHeight ());
  y0 = (std::floor (opts.position.y * height) + 0.5f) / height;
  pad = 6.0f / height;
  hfrac = std::max (head * frac, head_min / height);
  hfrac = std::min (hfrac, std::max (head, 0.5f) * frac);

  char buf[32];
  snprintf (buf, sizeof (buf), "%.3g", speed);
  std::string str = buf;
  if (opts.units != "")
    str = str + " " + opts.units;
  // Right-justified : the label has 20 characters, its right end above the tip of the arrow
  str = str.substr (0, 20);
  str = std::string (20 - str.length (), ' ') + str;

  if (label_str != str)
    {
      label.update (str);
      label_str = str;
    }
}

void ArrowKey::render (const glm::mat4 & MVP) const
{
  if ((! isReady ()) || (frac <= 0.0f))
    return;

  Program * program = Program::load ("ARROWKEY");

  program->use ();

  program->set ("MVP", MVP);
  program->set ("x0", opts.position.x - frac);
  program->set ("x1", opts.position.x);
  program->set ("y0", y0);
  program->set ("head", hfrac);

  program->set ("line_width", width);
  program->set ("viewport", viewport);

  // Drawn on top of the scene
  glDisable (GL_DEPTH_TEST);

  VAID.bind ();

  // Box behind the arrow and its label
  if (opts.background.a > 0)
    {
      size_t nchar = label_str.length () - label_str.find_first_not_of (' ');
      float wlabel = static_cast<float> (nchar) * opts.font.bitmap.scale * aspect;
      float w = std::max (frac, wlabel);
      program->set ("box", true);
      program->set ("line_width", 0.0f);
      program->set ("bx0", opts.position.x - w - pad);
      program->set ("bx1", opts.position.x + pad);
      program->set ("by0", y0 - hfrac - pad);
      program->set ("by1", opts.position.y + 0.015f + opts.font.bitmap.scale + pad);
      program->set ("color0", opts.background);
      glDrawArrays (GL_TRIANGLES, 0, 6);
      program->set ("line_width", width);
    }

  program->set ("box", false);
  program->set ("color0", opts.color);
  if (width > 0.0f)
    glDrawArrays (GL_TRIANGLES, 0, 18);
  else
    glDrawArrays (GL_LINES, 0, 6);

  VAID.unbind ();

  label.render (MVP);

  glEnable (GL_DEPTH_TEST);
}

}
