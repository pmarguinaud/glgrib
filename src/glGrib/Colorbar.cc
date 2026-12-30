#include "glGrib/Colorbar.h"
#include "glGrib/Shader.h"
#include "glGrib/Clear.h"
#include "glGrib/Symbols.h"
#include "glGrib/Utf8.h"

#include <algorithm>
#include <cmath>
#include <iostream>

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

namespace
{

std::string trim (const std::string & s)
{
  const size_t i = s.find_first_not_of (' ');
  return i == std::string::npos ? "" : s.substr (i, s.find_last_not_of (' ') - i + 1);
}

// Width of a text (fraction of the window height)
float textWidth (const_FontPtr font, const std::string & text, float size)
{
  float w = 0.0f;
  for (char32_t c : utf8::decode (text))
    w += font->getGlyph (c).advance;
  return size * w;
}

const float gap = 0.01f;     // Between the bar, the numbers and the title

}

// Number of a label ; the format has one floating point conversion (OptionNumberFormat)
std::string Colorbar::number (float val) const
{
  double v = d.palette.getOffset () + val * d.palette.getScale ();
  int len = snprintf (nullptr, 0, d.opts.format->c_str (), v);
  std::vector<char> tmp (std::max (len, 0) + 1);
  snprintf (tmp.data (), tmp.size (), d.opts.format->c_str (), v);
  return std::string (tmp.data ());
}

// x, y : for a horizontal bar, y is not used here (update)
void Colorbar::createLabels (std::vector<float> & x, std::vector<float> & y, 
                             std::vector<std::string> & str,
                             const std::vector<float> & values, const bool nonlinear)
{
  const float min = isHorizontal () ? d.xmin : d.ymin, max = isHorizontal () ? d.xmax : d.ymax;

  for (size_t i = 0; i < values.size (); i++)
    {
      float val = values[i];
      std::string s = number (val);
      while (s.length () < 6)
        s += " ";
      str.push_back (s);
      x.push_back (d.xmin-0.01f);

      float yv;

      if (nonlinear)
        yv = (max - min) * (val - d.palette.getMin ()) 
                    / (d.palette.getMax () - d.palette.getMin ()) + min;
      else
        yv = (max - min) * static_cast<float> (i)
                    / (values.size () - 1) + min;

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

  const float min = isHorizontal () ? d.xmin : d.ymin, max = isHorizontal () ? d.xmax : d.ymax;

  for (size_t i = 0; i < n; i++)
    y[i] = min + (max - min) * static_cast<float> (i + 1) / (n + 1);

  // Symbols in the middle of the boxes
  const float h = (max - min) / (n + 1);
  const float w = isHorizontal () ? d.ymax - d.ymin : d.xmax - d.xmin;

  for (size_t i = 0; i < d.classes.symbols.size (); i++)
    {
      const float t = min + (i + 0.5f) * h;
      if (isHorizontal ())
        addSymbol (i, t, 0.5f * (d.ymin + d.ymax), std::min (h, w));
      else
        addSymbol (i, 0.5f * (d.xmin + d.xmax), t, std::min (h, w));
    }
}

// Symbol of a class, with its size on the map if the box (size : its smallest side) is large enough
void Colorbar::addSymbol (size_t i, float x, float y, float box)
{
  if (i >= d.classes.symbols.size ())
    return;
  const auto & s = d.classes.symbols[i];
  if (s.text == "")
    return;
  const float size = std::min (s.size, 0.9f * box);
  FontPtr font = getGlGribFontPtr (OptionsFont (s.font, size));
  float cx, cy;
  centreInk (font, s.text, size, &cx, &cy);
  String2D<0,0> str;
  str.setup (font, std::vector<std::string>{s.text}, x + cx, y + cy, size, StringTypes::C);
  str.setForegroundColor (s.color);
  str.setBackgroundColor (OptionColor (0, 0, 0, 0));
  d.symbols.push_back (str);
}

// Text, and its place in the panel ; angle : 0 or 90 degrees
void Colorbar::addText (const std::string & text, float x, float y, float size, 
                        StringTypes::align_t align, float angle)
{
  if (text == "")
    return;

  FontPtr font = getGlGribFontPtr (d.opts.font);
  const float w = textWidth (font, text, size);
  // Position of the anchor in the text, from 0 to 1
  const float u = align & StringTypes::CX ? 0.5f : align & StringTypes::EX ? 1.0f : 0.0f;
  const float v = align & StringTypes::CY ? 0.5f : align & StringTypes::NY ? 1.0f : 0.0f;
  float x0 = x - u * w, x1 = x0 + w, y0 = y - v * size, y1 = y0 + size;

  // Rotated texts are placed by their centre
  if (angle != 0.0f)
    {
      x0 = x - (1.0f - v) * size; x1 = x0 + size;
      y0 = y - u * w; y1 = y0 + w;
      x = 0.5f * (x0 + x1); y = 0.5f * (y0 + y1);
      align = StringTypes::C;
    }

  String2D<0,0> str;
  str.setup (font, std::vector<std::string>{text}, std::vector<float>{x}, std::vector<float>{y}, 
             size, align, std::vector<float>{angle});
  str.setForegroundColor (d.opts.font.color.foreground);
  str.setBackgroundColor (d.opts.font.color.background);
  str.setHalo (d.opts.font.halo.width);
  str.setSide (getSide ());
  d.texts.push_back (str);

  d.bx0 = std::min (d.bx0, x0); d.bx1 = std::max (d.bx1, x1);
  d.by0 = std::min (d.by0, y0); d.by1 = std::max (d.by1, y1);
}

// Classes of the palette or of the patterns ; a gradient is cut in n intervals, or at the values of 
// the options if n = 0
std::vector<Colorbar::class_t> Colorbar::getClasses (int n) const
{
  std::vector<class_t> list;
  const float inf = std::numeric_limits<float>::infinity ();

  if (! d.classes.empty ())
    {
      const std::vector<float> & levels = d.classes.levels;
      for (size_t i = 0; i <= levels.size (); i++)
        {
          class_t c;
          c.lo = i == 0 ? -inf : levels[i-1];
          c.hi = i == levels.size () ? inf : levels[i];
          c.fill = i;
          c.s0 = static_cast<float> (i) / (levels.size () + 1);
          c.s1 = static_cast<float> (i + 1) / (levels.size () + 1);
          list.push_back (c);
        }
      return list;
    }

  const float min = d.palette.getMin (), max = d.palette.getMax ();
  std::vector<float> values;
  if (d.palette.fixed ())
    values = d.palette.getValues ();
  else
    {
      if (n == 0)
        {
          for (float v : d.opts.levels.values)
            if ((min <= v) && (v <= max))
              values.push_back (v);
          std::sort (values.begin (), values.end ());
        }
      if (values.size () < 2)
        {
          values.clear ();
          const int m = n > 0 ? n : std::max (1, d.opts.levels.number - 1);
          for (int i = 0; i <= m; i++)
            values.push_back (min + (max - min) * i / m);
        }
    }

  for (size_t i = 0; i + 1 < values.size (); i++)
    {
      class_t c;
      c.lo = values[i]; c.hi = values[i+1];
      c.rank = d.palette.getColorIndex (0.5f * (c.lo + c.hi));
      if (d.palette.isLinear ())
        {
          c.s0 = static_cast<float> (i) / (values.size () - 1);
          c.s1 = static_cast<float> (i + 1) / (values.size () - 1);
        }
      else if (max > min)
        {
          c.s0 = std::min (std::max ((c.lo - min) / (max - min), 0.0f), 1.0f);
          c.s1 = std::min (std::max ((c.hi - min) / (max - min), 0.0f), 1.0f);
        }
      list.push_back (c);
    }
  return list;
}

std::string Colorbar::className (const class_t & c) const
{
  if (! std::isfinite (c.lo) && ! std::isfinite (c.hi))
    return "";
  if (! std::isfinite (c.lo))
    return "< " + trim (number (c.hi));
  if (! std::isfinite (c.hi))
    return "> " + trim (number (c.lo));
  return trim (number (c.lo)) + " to " + trim (number (c.hi));
}

// Place of the bar, or of the boxes ; n : number of rows of boxes
void Colorbar::setLayout (size_t n, const std::vector<class_t> & list)
{
  const OptionsColorbar def;
  const auto & p = d.opts.position, & q = def.position;
  const float size = d.opts.font.bitmap.scale;

  d.xmin = p.xmin; d.xmax = p.xmax; d.ymin = p.ymin; d.ymax = p.ymax;

  // Position not given
  if ((p.xmin == q.xmin) && (p.xmax == q.xmax) && (p.ymin == q.ymin) && (p.ymax == q.ymax))
    {
      if (isHorizontal ())
        {
          d.xmin = 0.05f; d.xmax = d.source.ratio - 0.05f;
          d.ymin = 0.02f + gap + 1.2f * size;
          d.ymax = d.ymin + 0.03f;
          if (isBoxes ())
            {
              d.ymin = 0.02f;
              d.ymax = d.ymin + 2.0f * size * n;
            }
        }
      else if (isBoxes ())
        {
          d.xmin = 0.03f; d.xmax = 0.08f;
          d.ymin = 0.05f; d.ymax = std::min (0.95f, d.ymin + 2.0f * size * n);
        }
      else if (isRight () || (! d.opts.labels.list.empty ()))
        {
          // Room for the longest text between the bar and the edge of the window
          FontPtr font = getGlGribFontPtr (d.opts.font);
          float w = 0.0f;
          for (const auto & name : d.opts.labels.list)
            w = std::max (w, textWidth (font, name, size));
          if (d.opts.labels.list.empty ())
            for (const auto & c : list)
              for (float v : {c.lo, c.hi})
                if (std::isfinite (v))
                  w = std::max (w, textWidth (font, trim (number (v)), size));
          const float shift = std::max (0.0f, w + 2.0f * gap + 0.005f - d.xmin);
          d.xmin += shift; d.xmax += shift;
        }
    }

  // Counted from the right edge of the window, which is x = 1 (Scene::setViewport)
  if (isRight ())
    {
      const float x = d.xmin;
      d.xmin = 1.0f - d.xmax; d.xmax = 1.0f - x;
    }
}

// Boxes with a text on their right
void Colorbar::addBoxes (const std::vector<class_t> & list)
{
  const int n = list.size ();
  const float size = d.opts.font.bitmap.scale;
  const bool column = (! isHorizontal ()) && (d.opts.boxes.columns <= 1);
  const int nx = column ? 1 : d.opts.boxes.columns > 0 ? std::min (d.opts.boxes.columns, n) : n;
  const int ny = (n + nx - 1) / nx;
  const float h = (d.ymax - d.ymin) / ny, dx = (d.xmax - d.xmin) / nx;
  const float hb = 0.7f * h, wb = column ? d.xmax - d.xmin : std::min (2.0f * hb, 0.4f * dx);

  for (int i = 0; i < n; i++)
    {
      // One column : the highest class at the top, as in the bar ; otherwise from left to right
      const float x = column ? d.xmin : d.xmin + (i % nx) * dx;
      const float y = column ? d.ymin + (i + 0.5f) * h : d.ymax - (i / nx + 0.5f) * h;
      rect_t r;
      r.x0 = x; r.x1 = x + wb; r.y0 = y - 0.5f * hb; r.y1 = y + 0.5f * hb;
      r.rank = list[i].rank; r.fill = list[i].fill;
      r.outline = d.opts.font.color.foreground;
      d.rects.push_back (r);
      if (list[i].fill >= 0)
        addSymbol (list[i].fill, x + 0.5f * wb, y, std::min (wb, hb));

      const auto & names = d.opts.labels.list;
      const std::string text = i < static_cast<int> (names.size ()) ? names[i] : names.empty () ? className (list[i]) : "";
      if (column && isRight ())
        addText (text, x - gap, y, size, StringTypes::E);
      else
        addText (text, x + wb + gap, y, size, StringTypes::W);
    }
}

// Texts of the options in the middle of the classes, in place of the numbers
void Colorbar::addClassLabels (const std::vector<class_t> & list)
{
  const float size = d.opts.font.bitmap.scale;
  for (size_t i = 0; i < std::min (list.size (), d.opts.labels.list.size ()); i++)
    {
      const float s = 0.5f * (list[i].s0 + list[i].s1);
      const std::string & text = d.opts.labels.list[i];
      if (isHorizontal ())
        addText (text, d.xmin + s * (d.xmax - d.xmin), d.ymin - gap, size, StringTypes::N);
      else if (isRight ())
        addText (text, d.xmax + gap, d.ymin + s * (d.ymax - d.ymin), size, StringTypes::W);
      else
        addText (text, d.xmin - gap, d.ymin + s * (d.ymax - d.ymin), size, StringTypes::E);
    }
}

// Columns along the bar, on the side opposite to the numbers ; a value is counted in the class 
// which gives its colour on the map
void Colorbar::addHistogram (const std::vector<class_t> & list)
{
  const size_t n = d.source.values.allocated () ? d.source.values->size () : 0;
  std::vector<long int> count (list.size (), 0);

  if ((n == 0) || list.empty ())
    {
      std::cerr << "Warning: no values for the histogram of the colour bar" << std::endl;
      return;
    }

  const float min = d.palette.getMin (), max = d.palette.getMax ();
  const int nc = list.size ();
  const bool fixed = d.palette.fixed ();
  for (size_t i = 0; i < n; i++)
    {
      const float v = d.source.values[i];
      if ((v == d.source.valmis) || (! std::isfinite (v)))
        continue;
      int k = 0;
      if (! d.classes.empty ())
        k = d.classes.getClass (v);
      else if (fixed)
        k = d.palette.getColorIndex (v) - 1;
      else if (max > min)
        k = static_cast<int> (std::min (std::max (nc * (v - min) / (max - min), 0.0f), nc - 1.0f));
      count[std::min (std::max (k, 0), nc - 1)]++;
    }

  const long int top = std::max (1L, *std::max_element (count.begin (), count.end ()));
  const float g = 0.5f * gap, size = d.opts.histogram.size;

  // Line at the foot of the columns, and columns ; t : distance from the foot
  auto add = [&] (float s0, float s1, float t0, float t1, rect_t r)
  {
    if (isHorizontal ())
      {
        r.x0 = d.xmin + s0 * (d.xmax - d.xmin); r.x1 = d.xmin + s1 * (d.xmax - d.xmin);
        r.y0 = d.ymax + g + t0; r.y1 = d.ymax + g + t1;
      }
    else
      {
        r.y0 = d.ymin + s0 * (d.ymax - d.ymin); r.y1 = d.ymin + s1 * (d.ymax - d.ymin);
        r.x0 = isRight () ? d.xmin - g - t1 : d.xmax + g + t0;
        r.x1 = isRight () ? d.xmin - g - t0 : d.xmax + g + t1;
      }
    d.rects.push_back (r);
  };

  for (int k = 0; k < nc; k++)
    if (count[k] > 0)
      {
        rect_t r;
        r.rank = list[k].rank; r.fill = list[k].fill;
        if (nc <= 30)
          r.outline = d.opts.font.color.foreground;
        add (list[k].s0, list[k].s1, 0.0f, size * count[k] / top, r);
      }
  rect_t foot;
  foot.color = d.opts.font.color.foreground;
  add (0.0f, 1.0f, -0.0015f, 0.0f, foot);

  if (isHorizontal ())
    d.by1 = std::max (d.by1, d.ymax + g + size);
  else if (isRight ())
    d.bx0 = std::min (d.bx0, d.xmin - g - size);
  else
    d.bx1 = std::max (d.bx1, d.xmax + g + size);
}

// Above the bar if horizontal or above the boxes ; along a vertical bar, opposite to the numbers
void Colorbar::addTitle ()
{
  std::string text = d.opts.title.text;
  if (text == "")
    {
      text = d.source.title;
      // The scale and the offset of the palette change the units
      if ((d.source.units != "") && (d.palette.getScale () == 1.0f) && (d.palette.getOffset () == 0.0f))
        text += " (" + d.source.units + ")";
    }
  const float size = d.opts.title.scale * d.opts.font.bitmap.scale;
  const float x = 0.5f * (d.xmin + d.xmax), y = 0.5f * (d.ymin + d.ymax);
  if (isHorizontal ())
    addText (text, x, d.by1 + gap, size, StringTypes::S);
  else if (isBoxes ())
    addText (text, isRight () ? d.bx1 : d.bx0, d.by1 + gap, size, isRight () ? StringTypes::SE : StringTypes::SW);
  else if (isRight ())
    addText (text, d.bx0 - gap, y, size, StringTypes::S, 90.0f);
  else
    addText (text, d.bx1 + gap, y, size, StringTypes::N, 90.0f);
}

void Colorbar::update (const source_t & source) 
{

  if (! isReady ())
    return;

  const Palette & p = *source.palette;
  const FillClasses classes = source.classes ? *source.classes : FillClasses ();

  // The histogram keeps the values : the address of those of another field is different
  if ((p == d.palette) && (classes == d.classes) && (source.values == d.source.values)
   && ((! d.opts.title.on) || ((source.title == d.source.title) && (source.units == d.source.units)))
   && ((source.ratio == d.source.ratio) || (! isHorizontal ())))
    return;

  d.palette = p;
  d.classes = classes;
  d.source = source;
  d.source.palette = nullptr;
  d.source.classes = nullptr;

  d.rank2rgba.assign (256, 0);

  clear (d.label);
  d.symbols.clear ();
  d.texts.clear ();
  d.rects.clear ();

  if (! d.classes.empty ())
    {
      d.colorbuffer = OpenGLBufferPtr<glm::vec4> (d.classes.colors.size (), d.classes.colors.data ());
      d.patternbuffer = OpenGLBufferPtr<glm::vec4> (d.classes.patterns.size (), d.classes.patterns.data ());
    }

  const std::vector<class_t> list = getClasses (0);
  const std::vector<std::string> & names = d.opts.labels.list;
  if ((! names.empty ()) && (names.size () != list.size ()))
    std::cerr << "Warning: colour bar: " << names.size () << " texts in labels.list for " 
              << list.size () << " classes" << std::endl;

  const int columns = d.opts.boxes.columns, n = list.size ();
  const int nx = columns > 0 ? columns : isHorizontal () ? std::max (n, 1) : 1;
  setLayout (std::max (1, (n + nx - 1) / nx), list);

  d.bx0 = d.xmin; d.bx1 = d.xmax; d.by0 = d.ymin; d.by1 = d.ymax;

  if (isBoxes ())
    {
      addBoxes (list);
    }
  else
    {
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
      
      if (! names.empty ())
        {
          addClassLabels (list);
        }
      else if (isHorizontal ())
        {
          // Numbers under the bar ; those which would touch the previous one are not written
          float last = -std::numeric_limits<float>::infinity ();
          for (size_t i = 0; i < str.size (); i++)
            {
              const std::string text = trim (str[i]);
              const float w = textWidth (font, text, d.opts.font.bitmap.scale);
              if (y[i] - 0.5f * w < last)
                continue;
              addText (text, y[i], d.ymin - gap, d.opts.font.bitmap.scale, StringTypes::N);
              last = y[i] + 0.5f * w + 0.5f * d.opts.font.bitmap.scale;
            }
        }
      else if (isRight ())
        {
          for (size_t i = 0; i < str.size (); i++)
            addText (trim (str[i]), d.xmax + gap, y[i], d.opts.font.bitmap.scale, StringTypes::SW);
        }
      else
        {
          float w = 0.0f;
          for (const auto & t : str)
            w = std::max (w, textWidth (font, t, d.opts.font.bitmap.scale));
          d.bx0 = std::min (d.bx0, d.xmin - gap - w);
          d.by1 = std::max (d.by1, d.ymax + d.opts.font.bitmap.scale);

          d.label.setup (font, str, x, y, d.opts.font.bitmap.scale, StringTypes::SE);
          d.label.setForegroundColor (d.opts.font.color.foreground);
          d.label.setBackgroundColor (d.opts.font.color.background);
          d.label.setHalo (d.opts.font.halo.width);
          
          d.label.update (str);
        }

      if (d.opts.histogram.on)
        addHistogram (d.palette.fixed () || (! d.classes.empty ()) ? list : getClasses (40));
    }

  if (d.opts.title.on)
    addTitle ();
}

void Colorbar::setRect (Program * program, const rect_t & r) const
{
  program->set ("xmin", r.x0);
  program->set ("xmax", r.x1);
  program->set ("ymin", r.y0);
  program->set ("ymax", r.y1);
  program->set ("rectRank", r.rank);
  program->set ("rectClass", r.fill);
  program->set ("rectColor", r.color);
  program->set ("rectOutline", r.outline);
}

void Colorbar::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  Program * program = Program::load ("COLORBAR");

  auto drawRects = [&] (const std::vector<rect_t> & rects)
  {
    program->set ("rect", true);
    VAID.bind ();
    for (const auto & rect : rects)
      {
        setRect (program, rect);
        glDrawElements (GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
      }
    VAID.unbind ();
    program->set ("rect", false);
  };

  // Over the map, whatever its depth, when there is more than a bar and its numbers
  GLint func;
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  const bool above = d.opts.panel.on || (! d.rects.empty ()) || (! d.texts.empty ());
  if (above)
    glDepthFunc (GL_ALWAYS);

  if (d.opts.panel.on)
    {
      rect_t panel;
      panel.x0 = d.bx0 - gap; panel.x1 = d.bx1 + gap;
      panel.y0 = d.by0 - gap; panel.y1 = d.by1 + gap;
      panel.color = d.opts.panel.color;
      program->use ();
      program->set ("MVP", MVP);
      program->set ("frame", false);
      program->set ("horizontal", false);
      drawRects ({panel});
    }

  if (d.label.isReady ())
    d.label.render (MVP);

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
  program->set ("xmin", d.xmin);
  program->set ("xmax", d.xmax);
  program->set ("ymin", d.ymin);
  program->set ("ymax", d.ymax);
  program->set ("rect", false);
  program->set ("horizontal", isHorizontal ());

  // Boxes of classes : over the symbols of the map, which are in front, and under their own
  if (! d.classes.empty ())
    glDepthFunc (GL_ALWAYS);

  VAID.bind ();

  if (d.opts.frame.on && (! isBoxes ()))
    {
      // A rectangle wider than the bar by the width of the frame, under the bar
      program->set ("frame", true);
      program->set ("frame_width", d.opts.frame.width);
      program->set ("frame_color", d.opts.frame.color);
      glDrawElements (GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
      program->set ("frame", false);
    }

  if (! isBoxes ())
    glDrawElements (GL_TRIANGLES, 3 * d.nt, GL_UNSIGNED_INT, nullptr);
  VAID.unbind ();

  program->set ("horizontal", false);
  drawRects (d.rects);

  for (const auto & s : d.symbols)
    s.render (MVP);

  for (const auto & t : d.texts)
    t.render (MVP);

  glDepthFunc (func);

}

}
