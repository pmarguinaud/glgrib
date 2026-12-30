#include "glGrib/GridValues.h"
#include "glGrib/Font.h"
#include "glGrib/Utf8.h"
#include "glGrib/Symbols.h"

#include <cstdio>
#include <cstdlib>

namespace glGrib
{

void GridValues::setup (const OptionsFieldValues & o, const_GeometryPtr g, 
                        const BufferPtr<float> & d, float v)
{
  opts = o;
  data = d;

  GridPoints::options p;
  p.density = opts.density;
  p.step = opts.step;
  p.margin = 4.0f * opts.font.bitmap.scale;
  p.what = "grid values";
  p.name = "values.step";
  p.keep = [o] (float x)
  {
    const float s = x * o.scale + o.offset;
    return (s >= o.min) && (s <= o.max);
  };
  points.setup (p, g, d, v);

  labels.reset ();
  markers.reset ();
  ready = true;
}

void GridValues::setScale (float s)
{
  // The strings may be shared with a clone of the field : they are made again
  if (s != scale)
    points.reset ();
  scale = s;
}

std::string GridValues::format (float v) const
{
  v = v * opts.scale + opts.offset;

  // The format has one floating point conversion (OptionNumberFormat)
  const int len = snprintf (nullptr, 0, opts.format->c_str (), v);
  std::vector<char> tmp (len + 1);
  snprintf (tmp.data (), tmp.size (), opts.format->c_str (), v);
  std::string str = tmp.data ();

  // Leading and trailing blanks would shift the label
  const size_t i1 = str.find_first_not_of (' '), i2 = str.find_last_not_of (' ');
  str = i1 == std::string::npos ? "" : str.substr (i1, i2 - i1 + 1);

  // Negative value rounded to zero : no sign
  if ((str.size () > 1) && (str[0] == '-') && (str.find_first_of ("123456789") == std::string::npos))
    str = str.substr (1);

  return str;
}

void GridValues::choose (const View & view) const
{
  // Same points : the labels are kept
  if (! points.choose (view))
    return;

  const size_t n = points.size ();
  std::vector<float> X (n), Y (n), Z (n), A (n, 0.0f);
  for (size_t k = 0; k < n; k++)
    {
      const glm::vec3 & xyz = points.xyz (k);
      X[k] = xyz.x; Y[k] = xyz.y; Z[k] = xyz.z;
    }

  labels.reset ();
  markers.reset ();

  float dy = 0.0f;

  if ((n > 0) && opts.marker.on)
    {
      OptionsFont of = opts.font;
      of.bitmap.scale = opts.marker.size;
      FontPtr font = getGlGribFontPtr (of);
      // The ink of the symbol is centred on the point, not its cell
      const std::u32string u = utf8::decode (opts.marker.symbol);
      float cx = 0.0f, cy = 0.0f;
      if (u.size () == 1)
        {
          centreInk (font, opts.marker.symbol, opts.marker.size, &cx, &cy);
          dy = 0.5f * opts.marker.size * font->getGlyph (u[0]).h;
        }
      else
        dy = 0.5f * opts.marker.size;
      markers = std::make_shared<String3D<0,0>> ();
      markers->setup (font, std::vector<std::string> (n, opts.marker.symbol), X, Y, Z, A, 
                      opts.marker.size, StringTypes::C, cx, cy);
      markers->setForegroundColor (opts.marker.color);
      markers->setScale (scale);
    }

  if ((n > 0) && opts.text.on)
    {
      std::vector<std::string> L (n);
      for (size_t k = 0; k < n; k++)
        L[k] = format (data[points.index (k)]);
      labels = std::make_shared<String3D<0,0>> ();
      // Centred on the point, or above its marker
      labels->setup (getGlGribFontPtr (opts.font), L, X, Y, Z, A, opts.font.bitmap.scale, 
                     opts.marker.on ? StringTypes::S : StringTypes::C, 0.0f, dy);
      labels->setForegroundColor (opts.font.color.foreground);
      labels->setBackgroundColor (opts.font.color.background);
      labels->setHalo (opts.font.halo.width);
      labels->setCollision (opts.collision.on, std::vector<float> (), 0.15f * opts.font.bitmap.scale * view.getHeight ());
      labels->setScale (scale);
    }
}

void GridValues::render (const View & view) const
{
  if (! ready)
    return;

  choose (view);

  // On the globe, the labels are at the same height as the field, or under its relief : they are
  // always in front, the points of the far side being already left out. On the maps, the shader
  // puts the labels in front, all at the same depth : a label on the limit of two passes is
  // drawn by both, the second one is rejected
  GLint func;
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  glDepthFunc (view.isPlane () ? GL_LESS : GL_ALWAYS);

  if (markers)
    markers->render (view, OptionsLight ());
  if (labels)
    labels->render (view, OptionsLight ());

  glDepthFunc (func);
}

}
