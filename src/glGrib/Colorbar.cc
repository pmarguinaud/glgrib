#include "glGrib/Colorbar.h"
#include "glGrib/Shader.h"
#include "glGrib/Clear.h"
#include "glGrib/Symbols.h"

namespace glGrib
{

Colorbar & Colorbar::operator= (const Colorbar & colorbar)
{
  if (this != &colorbar)
    {
      clear (d);
      Object2D::operator= (colorbar);
      VAID.clear ();
      if (colorbar.isReady ())
        setup (colorbar.d.opts);
    }
  return *this;
}

void Colorbar::setup (const OptionsColorbar & o)
{
  d.opts = o;

  if (! o.on)
    return;

  d.nt = 2 * 256;

  Buffer<unsigned int> ind (3 * d.nt);

  for (int i = 0, ii = 0, jj = 0; i < 256; i++)
    {
      ind[3*ii+0] = jj+2; ind[3*ii+1] = jj+0; ind[3*ii+2] = jj+1; ii++;
      ind[3*ii+0] = jj+3; ind[3*ii+1] = jj+2; ind[3*ii+2] = jj+1; ii++;
      jj += 4;
    }

  d.elementbuffer = OpenGLBufferPtr<unsigned int> (ind);

  setReady ();
}

void Colorbar::setupVertexAttributes () const
{
  d.elementbuffer->bind (GL_ELEMENT_ARRAY_BUFFER);
}

void Colorbar::createLabels (std::vector<float> & x, std::vector<float> & y, 
                             std::vector<std::string> & str,
                             const std::vector<float> & values, const bool nonlinear)
{
  for (size_t i = 0; i < values.size (); i++)
    {
      float val = values[i];
      // The format has one floating point conversion (OptionNumberFormat)
      double v = d.palette.getOffset () + val * d.palette.getScale ();
      int len = snprintf (nullptr, 0, d.opts.format->c_str (), v);
      std::vector<char> tmp (std::max (len, 0) + 1);
      snprintf (tmp.data (), tmp.size (), d.opts.format->c_str (), v);
      std::string s = std::string (tmp.data ());
      while (s.length () < 6)
        s += " ";
      str.push_back (s);
      x.push_back (d.opts.position.xmin-0.01f);

      float yv;

      if (nonlinear)
        yv = (d.opts.position.ymax - d.opts.position.ymin) * (val - d.palette.getMin ()) 
                    / (d.palette.getMax () - d.palette.getMin ()) + d.opts.position.ymin;
      else
        yv = (d.opts.position.ymax - d.opts.position.ymin) * static_cast<float> (i)
                    / (values.size () - 1) + d.opts.position.ymin;

      y.push_back (yv);

    }
}

void Colorbar::updateNonLinear (const float min, const float max, 
                                std::vector<float> & x, std::vector <float> & y,
                                std::vector<std::string> & str) 
{
  const std::vector<float> & values_pal = d.palette.getValues ();
  std::vector<float> values;

  if (d.opts.levels.values.size () > 0)
    {
      // Take values passed as options in [min..max]
      for (size_t i = 0; i < d.opts.levels.values.size (); i++)
        if ((min <= d.opts.levels.values[i]) && (d.opts.levels.values[i] <= max))
          values.push_back (d.opts.levels.values[i]);
    }
  else if (values_pal.size () > 0)
    {
      // Take values from palette
      for (size_t i = 0; i < values_pal.size (); i++)
        if ((min <= values_pal[i]) && (values_pal[i] <= max))
          values.push_back (values_pal[i]);
    }
  else
    {
      // Create a range
      float e = (max - min) / (d.opts.levels.number - 1);
      for (int i = 0; i < d.opts.levels.number; i++)
        values.push_back (min + e * i);
    }
  
  createLabels (x, y, str, values, true);

  // Colour of the value of the middle of each band
  for (int i = 0; i < 256; i++)
    d.rank2rgba[i] = d.palette.getColorIndex (min + (max - min) * (i + 0.5f) / 256.0f);
}

void Colorbar::updateLinear (const float min, const float max, 
                             std::vector<float> & x, std::vector <float> & y,
                             std::vector<std::string> & str) 
{
  const std::vector<float> & values_pal = d.palette.getValues ();

  createLabels (x, y, str, values_pal, false);

  // Classes of equal heights : colour of the middle of each class
  const int nclass = values_pal.size () - 1;
  for (int j = 0; j < 256; j++)
    {
      int i = std::min ((j * nclass) / 256, nclass - 1);
      d.rank2rgba[j] = d.palette.getColorIndex (0.5f * (values_pal[i] + values_pal[i+1]));
    }
}

void Colorbar::updateClasses (std::vector<float> & x, std::vector <float> & y,
                              std::vector<std::string> & str)
{
  // Boxes of equal heights; each level is written at the limit of two boxes
  const std::vector<float> & levels = d.classes.levels;
  const size_t n = levels.size ();

  createLabels (x, y, str, levels, false);

  for (size_t i = 0; i < n; i++)
    y[i] = d.opts.position.ymin + (d.opts.position.ymax - d.opts.position.ymin) 
         * static_cast<float> (i + 1) / (n + 1);

  d.colorbuffer = OpenGLBufferPtr<glm::vec4> (d.classes.colors.size (), d.classes.colors.data ());
  d.patternbuffer = OpenGLBufferPtr<glm::vec4> (d.classes.patterns.size (), d.classes.patterns.data ());

  // Symbols in the middle of the boxes, with their size on the map if the boxes are large enough
  const float h = (d.opts.position.ymax - d.opts.position.ymin) / (n + 1);
  const float w = d.opts.position.xmax - d.opts.position.xmin;

  for (size_t i = 0; i < d.classes.symbols.size (); i++)
    {
      const auto & s = d.classes.symbols[i];
      if (s.text == "")
        continue;
      const float size = std::min (s.size, 0.9f * std::min (h, w));
      FontPtr font = getGlGribFontPtr (OptionsFont (s.font, size));
      float cx, cy;
      centreInk (font, s.text, size, &cx, &cy);
      String2D<0,0> str;
      str.setup (font, std::vector<std::string>{s.text}, 0.5f * (d.opts.position.xmin + d.opts.position.xmax) + cx, 
                 d.opts.position.ymin + (i + 0.5f) * h + cy, size, StringTypes::C);
      str.setForegroundColor (s.color);
      str.setBackgroundColor (OptionColor (0, 0, 0, 0));
      d.symbols.push_back (str);
    }
}

void Colorbar::update (const Palette & p, const FillClasses * c) 
{

  if (! isReady ())
    return;

  const FillClasses classes = c ? *c : FillClasses ();

  if ((p == d.palette) && (classes == d.classes))
    return;

  d.palette = p;
  d.classes = classes;

  d.rank2rgba.resize (256);

  clear (d.label);
  d.symbols.clear ();
  
  const float min = d.palette.getMin (), max = d.palette.getMax ();
  
  FontPtr font = getGlGribFontPtr (d.opts.font);
  
  std::vector<std::string> str;
  std::vector<float> x, y;
  
  if (! d.classes.empty ())
    updateClasses (x, y, str);
  else if (! d.palette.isLinear ())
    updateNonLinear (min, max, x, y, str);
  else
    updateLinear (min, max, x, y, str);
  
  d.label.setup (font, str, x, y, d.opts.font.bitmap.scale, StringTypes::SE);
  d.label.setForegroundColor (d.opts.font.color.foreground);
  d.label.setBackgroundColor (d.opts.font.color.background);
  d.label.setHalo (d.opts.font.halo.width);
  
  d.label.update (str);

}

void Colorbar::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  d.label.render (MVP);

  Program * program = Program::load ("COLORBAR");

  program->use ();

  d.palette.set (program);

  program->set ("MVP", MVP);
  program->set ("rank2rgba", d.rank2rgba);
  program->set ("nclass", static_cast<int> (d.classes.patterns.size ()));
  if (! d.classes.empty ())
    {
#include "shaders/include/isofill/buffer_index.h"
      program->set ("patternBackground", d.classes.background);
      program->set ("background", d.opts.background);
      d.colorbuffer->bind (GL_SHADER_STORAGE_BUFFER, isofill_colors_idx);
      d.patternbuffer->bind (GL_SHADER_STORAGE_BUFFER, isofill_patterns_idx);
    }
  program->set ("xmin", d.opts.position.xmin);
  program->set ("xmax", d.opts.position.xmax);
  program->set ("ymin", d.opts.position.ymin);
  program->set ("ymax", d.opts.position.ymax);

  // Boxes of classes : over the symbols of the map, which are in front, and under their own
  GLint func;
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  if (! d.classes.empty ())
    glDepthFunc (GL_ALWAYS);

  VAID.bind ();

  if (d.opts.frame.on)
    {
      // A rectangle wider than the bar by the width of the frame, under the bar
      program->set ("frame", true);
      program->set ("frame_width", d.opts.frame.width);
      program->set ("frame_color", d.opts.frame.color);
      glDrawElements (GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
      program->set ("frame", false);
    }

  glDrawElements (GL_TRIANGLES, 3 * d.nt, GL_UNSIGNED_INT, nullptr);
  VAID.unbind ();

  for (const auto & s : d.symbols)
    s.render (MVP);

  glDepthFunc (func);

}

}
