#include "glGrib/GridValues.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Font.h"
#include "glGrib/Utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace glGrib
{

namespace
{

// More labels than this in the window cannot be read : the step is increased
const size_t maxLabels = 20000;

}

void GridValues::setup (const OptionsFieldValues & o, const_GeometryPtr g, 
                        const BufferPtr<float> & d, float v)
{
  opts = o;
  geometry = g;
  data = d;
  valmis = v;
  sampled.npts = sampled.step = -1;
  chosen.done = false;
  warned = false;
  labels.reset ();
  markers.reset ();
  ready = true;
}

void GridValues::setScale (float s)
{
  // The strings may be shared with a clone of the field : they are made again
  if (s != scale)
    chosen.done = false;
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

void GridValues::sample (int npts, int step) const
{
  if ((npts == sampled.npts) && (step == sampled.step))
    return;

  std::vector<int> kept;
  if (step > 0)
    geometry->sampleStep (kept, step);
  else
    geometry->sample (kept, npts);

  sampled.npts = npts;
  sampled.step = step;
  sampled.index.clear ();

  for (int i : kept)
    {
      const float v = data[i];
      if ((v == valmis) || (! std::isfinite (v)))
        continue;
      const float s = v * opts.scale + opts.offset;
      if ((s < opts.min) || (s > opts.max))
        continue;
      sampled.index.push_back (i);
    }

  const int n = sampled.index.size ();
  sampled.xyz.resize (n);

#pragma omp parallel for
  for (int j = 0; j < n; j++)
    {
      float lon, lat;
      geometry->index2latlon (sampled.index[j], &lat, &lon);
      sampled.xyz[j] = lonlat2xyz (lon, lat);
    }
}

std::vector<int> GridValues::cull (const View & view) const
{
  const int n = sampled.index.size ();
  const float width = view.getWidth (), height = view.getHeight ();
  // A label may be seen when its point is just outside of the window
  const float margin = 4.0f * opts.font.bitmap.scale * height;

  std::vector<char> in (n, 0);

#pragma omp parallel for
  for (int j = 0; j < n; j++)
    {
      const glm::vec3 & xyz = sampled.xyz[j];
      if (! view.isOnVisibleSide (xyz))
        continue;
      float x, y;
      view.getScreenCoordsFromXYZ (&x, &y, xyz);
      in[j] = (x > -margin) && (y > -margin) && (x < width + margin) && (y < height + margin);
    }

  std::vector<int> index;
  for (int j = 0; j < n; j++)
    if (in[j])
      index.push_back (j);

  return index;
}

void GridValues::choose (const View & view) const
{
  const OptionsView & o = view.getOptions ();

  if (chosen.done && (chosen.MVP == view.getMVP ()) && (chosen.width == view.getWidth ()) 
   && (chosen.height == view.getHeight ()) && (chosen.lon == static_cast<float> (o.lon)) && (chosen.lat == static_cast<float> (o.lat)))
    return;

  // Height of the window (radians), and points from pole to pole for opts.density points over it
  const float h = o.distance * deg2rad * o.fov;
  const int npts = std::max (1.0f, std::min (1.0e6f, static_cast<float> (pi) * opts.density / h));

  int step = opts.step;
  std::vector<int> in;
  while (true)
    {
      sample (step > 0 ? 0 : npts, step);
      in = cull (view);
      if (in.size () <= maxLabels)
        break;
      step = std::max (1, 2 * step);
    }

  if ((step != opts.step) && (! warned))
    {
      std::cerr << "Warning: too many grid values in the window; values.step is raised to " << step << std::endl;
      warned = true;
    }

  // Same points : the labels are kept
  std::vector<int> index (in.size ());
  for (size_t k = 0; k < in.size (); k++)
    index[k] = sampled.index[in[k]];

  if ((! chosen.done) || (index != chosen.index))
    {
      const size_t n = in.size ();
      std::vector<float> X (n), Y (n), Z (n), A (n, 0.0f);
      for (size_t k = 0; k < n; k++)
        {
          const glm::vec3 & xyz = sampled.xyz[in[k]];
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
              const Font::glyph_t & g = font->getGlyph (u[0]);
              cx = opts.marker.size * (0.5f * g.advance - g.bx - 0.5f * g.w);
              cy = opts.marker.size * (0.5f * (1.0f - font->getPosAbove () + font->getPosBelow ()) - g.by - 0.5f * g.h);
              dy = 0.5f * opts.marker.size * g.h;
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
            L[k] = format (data[index[k]]);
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

  chosen.done = true;
  chosen.MVP = view.getMVP ();
  chosen.width = view.getWidth ();
  chosen.height = view.getHeight ();
  chosen.lon = o.lon;
  chosen.lat = o.lat;
  chosen.index = index;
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
