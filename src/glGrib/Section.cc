#include "glGrib/Section.h"
#include "glGrib/Field.h"
#include "glGrib/FieldVertical.h"
#include "glGrib/Font.h"
#include "glGrib/Program.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Utf8.h"
#include "glGrib/View.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

namespace glGrib
{

namespace
{

const float nan_ = std::numeric_limits<float>::quiet_NaN ();

// Width of a text (fraction of the window height)
float textWidth (const_FontPtr font, const std::string & text, float size)
{
  float w = 0.0f;
  for (char32_t c : utf8::decode (text))
    w += font->getGlyph (c).advance;
  return size * w;
}

std::string format (const char * fmt, double x)
{
  char tmp[64];
  snprintf (tmp, sizeof (tmp), fmt, x);
  return tmp;
}

// Smallest step 1, 2 or 5 x 10^n which is not under x
double niceStep (double x)
{
  const double p = std::pow (10.0, std::floor (std::log10 (x)));
  for (double m : {1.0, 2.0, 5.0})
    if (m * p >= x * (1.0 - 1e-6))
      return m * p;
  return 10.0 * p;
}

// Point at a distance s (km) from the beginning of a part (radians)
glm::vec2 pointAt (const SectionData & data, int part, double s)
{
  const SectionData::leg_t * leg = nullptr;
  for (const auto & l : data.legs)
    if ((l.part == part) && (l.length > 0.0) && ((leg == nullptr) || (l.start <= s)))
      leg = &l;
  if (leg == nullptr)
    return glm::vec2 (0.0f, 0.0f);
  const glm::vec3 a = lonlat2xyz (leg->lon1, leg->lat1), b = lonlat2xyz (leg->lon2, leg->lat2);
  const double omega = std::atan2 (static_cast<double> (glm::length (glm::cross (a, b))), 
                                   static_cast<double> (glm::dot (a, b)));
  const double t = std::min (1.0, std::max (0.0, (s - leg->start) / leg->length));
  if (std::sin (omega) < 1e-7)
    return glm::vec2 (leg->lon1, leg->lat1);
  const float ca = std::sin ((1.0 - t) * omega) / std::sin (omega), cb = std::sin (t * omega) / std::sin (omega);
  return xyz2lonlat (glm::normalize (ca * a + cb * b));
}

std::string lonlatName (const glm::vec2 & p)
{
  const float lat = std::round (p.y * rad2deg * 10.0f) / 10.0f;
  float lon = std::round (p.x * rad2deg * 10.0f) / 10.0f;
  while (lon > 180.0f)
    lon -= 360.0f;
  while (lon <= -180.0f)
    lon += 360.0f;
  return format ("%.1f", std::abs (lat)) + (lat > 0.0f ? "°N " : lat < 0.0f ? "°S " : "° ")
       + format ("%.1f", std::abs (lon)) + ((lon > 0.0f) && (lon < 180.0f) ? "°E" : lon < 0.0f ? "°W" : "°");
}

// Pressures which may be written on the axis, the most useful first
std::vector<double> pressureTicks ()
{
  std::vector<double> list;
  for (const auto & m : std::vector<std::vector<double>> {{1.0, 5.0, 2.0}, {7.0, 3.0, 8.5}, {1.5, 2.5, 4.0, 9.25}, {6.0, 8.0, 9.0}})
    for (double x : m)
      for (double d : {1000.0, 100.0, 10.0, 1.0, 0.1, 0.01})
        if (x * d <= 1100.0)
          list.push_back (x * d);
  return list;
}

}

// Path on the map

void Section::Path::setup (const OptionsSection & o, const SectionData & data)
{
  OptionsGeoPoints opts;
  opts.points.scale = 1.01f;
  opts.track.width = o.path.width;
  opts.track.color = o.path.color;

  std::vector<float> seg;
  for (const auto & l : data.legs)
    {
      if (l.length <= 0.0)
        continue;
      // A point every half degree
      const int n = std::max (2, static_cast<int> (std::ceil (l.length / 55.0)));
      for (int i = 0; i < n; i++)
        for (int j : {i, i + 1})
          {
            const glm::vec2 p = pointAt (data, l.part, l.start + l.length * (j == 0 ? 1e-9 : static_cast<double> (j) / n));
            for (float x : {p.x, p.y, 0.0f, 0.0f})
              seg.push_back (x);
          }
    }

  tracks.setup (opts, seg);
  if (seg.size () > 0)
    setReady ();
}

void Section::Path::render (const View & view, const OptionsLight & light) const
{
  // A palette is needed, but not used : one colour
  tracks.render (view, light, Palette (), true);
}

// Triangles

void Section::mesh_t::setupVertexAttributes () const
{
  vertexbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (0);
  glVertexAttribPointer (0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  elementbuffer->bind (GL_ELEMENT_ARRAY_BUFFER);
}

void Section::mesh_t::addRect (float x0, float y0, float x1, float y1)
{
  const unsigned int k = vertices.size ();
  for (const auto & p : {glm::vec2 (x0, y0), glm::vec2 (x1, y0), glm::vec2 (x1, y1), glm::vec2 (x0, y1)})
    vertices.push_back (glm::vec3 (p, 0.0f));
  for (unsigned int i : {0, 1, 2, 2, 3, 0})
    indices.push_back (k + i);
}

void Section::mesh_t::upload ()
{
  count = indices.size ();
  if (count > 0)
    {
      vertexbuffer = OpenGLBufferPtr<glm::vec3> (vertices);
      elementbuffer = OpenGLBufferPtr<unsigned int> (indices);
    }
  std::vector<glm::vec3> ().swap (vertices);
  std::vector<unsigned int> ().swap (indices);
}

// Panel

Section & Section::operator= (const Section & section)
{
  // Everything is made again at the next update, in the OpenGL context of the copy
  if (this != &section)
    {
      Object2D::operator= (section);
      opts = section.opts;
      path = Path ();
      data = nullptr;
      title = "";
      width = height = 0;
      meshes.clear ();
      texts.clear ();
    }
  return *this;
}

void Section::setup (const OptionsSection & o)
{
  opts = o;
  if (o.on)
    setReady ();
}

Section::mesh_p Section::newMesh (const OptionColor & color, bool clip)
{
  mesh_p m = std::make_shared<mesh_t> ();
  m->color = color;
  m->clip = clip;
  meshes.push_back (m);
  return m;
}

void Section::update (const Field * field, const View & view)
{
  if (! isReady ())
    return;

  const FieldVertical * fld = dynamic_cast<const FieldVertical *> (field);
  const std::shared_ptr<const SectionData> data1 = fld == nullptr ? nullptr : fld->getSectionData ();

  if (data1 == nullptr)
    {
      data = nullptr;
      meshes.clear ();
      texts.clear ();
      path = Path ();
      return;
    }

  palette = fld->getPalette ();

  std::string title1;
  if (opts.title.on)
    {
      title1 = opts.title.text;
      if ((title1 == "") && (fld->getMeta ().size () > 0))
        {
          const FieldMetadata & meta = fld->getMeta ()[0];
          title1 = meta.getName () + (meta.units != "" ? " (" + meta.units + ")" : "");
        }
    }

  const int w = view.getWidth (), h = view.getHeight ();

  if (data1 != data)
    {
      path = Path ();
      if (opts.path.on)
        path.setup (opts, *data1);
    }
  else if ((title1 == title) && (w == width) && (h == height))
    {
      return;
    }

  data = data1;
  title = title1;
  width = w;
  height = h;
  build (*data, title);
}

void Section::build (const SectionData & data, const std::string & title)
{
  meshes.clear ();
  texts.clear ();

  const int Nx = data.Nx, Nz = data.Nz;
  const float pixel = 1.0f / height, ratio = static_cast<float> (width) / height;
  const float size = opts.font.bitmap.scale;
  const FontPtr font = getGlGribFontPtr (opts.font);

  const float X0 = opts.position.xmin, Y0 = opts.position.ymin, Y1 = opts.position.ymax;
  // A panel which starts at the left edge of the window ends at the right one
  const float X1 = opts.position.xmax > 0.0f ? opts.position.xmax : ratio - std::min (0.02f, std::max (0.0f, X0));

  // Vertical axis : the one asked for, or the other one; without any, the rank of the levels
  auto known = [&] (const std::vector<float> & y)
  {
    float min = +std::numeric_limits<float>::max (), max = -min;
    for (float v : y)
      if (std::isfinite (v))
        {
          min = std::min (min, v);
          max = std::max (max, v);
        }
    return min < max;
  };
  const bool lp = known (data.pressure), lh = known (data.height);
  enum { PRESSURE, HEIGHT, RANK } axis = RANK;
  if (opts.y.axis == "height")
    axis = lh ? HEIGHT : lp ? PRESSURE : RANK;
  else if (opts.y.axis == "pressure")
    axis = lp ? PRESSURE : lh ? HEIGHT : RANK;
  else
    axis = lp && data.pressureLevels ? PRESSURE : lh ? HEIGHT : lp ? PRESSURE : RANK;

  if (((opts.y.axis == "height") && (axis != HEIGHT)) || ((opts.y.axis == "pressure") && (axis != PRESSURE)))
    std::cerr << "Warning: section: the " << opts.y.axis << " of the levels is not known" << std::endl;

  std::vector<float> rank;
  if (axis == RANK)
    for (int k = 0; k < Nz; k++)
      rank.insert (rank.end (), Nx, static_cast<float> (k));
  const std::vector<float> & yy = axis == PRESSURE ? data.pressure : axis == HEIGHT ? data.height : rank;
  const std::vector<float> & gg = axis == PRESSURE ? data.gpressure : axis == HEIGHT ? data.gheight : rank;
  const bool ground = (axis != RANK) && (gg.size () > 0);

  // Range of the axis : the levels drawn, and the ground under them
  float ybot = nan_, ytop = nan_;
  {
    float min = +std::numeric_limits<float>::max (), max = -min;
    for (size_t i = 0; i < yy.size (); i++)
      if (std::isfinite (yy[i]) && std::isfinite (data.values[i]))
        {
          min = std::min (min, yy[i]);
          max = std::max (max, yy[i]);
        }
    if (min > max)
      min = max = 0.0f;
    // A single level, or no value
    if (min == max)
      max = min + 1.0f;
    ybot = axis == PRESSURE ? max : min;
    ytop = axis == PRESSURE ? min : max;
  }
  if (opts.y.bottom != opts.y.top)
    {
      if ((axis == PRESSURE) && ((opts.y.bottom <= 0.0f) || (opts.y.top <= 0.0f)))
        std::cerr << "Warning: section: y.bottom and y.top are pressures in hPa, and cannot be 0" << std::endl;
      else if (axis != RANK)
        {
          ybot = opts.y.bottom;
          ytop = opts.y.top;
        }
    }

  auto scaleY = [&] (float y) { return axis == PRESSURE ? std::log (y) : y; };

  // Room for the texts
  const float gap = 0.4f * size, mark = 0.35f * size;
  const std::string ytitle = axis == PRESSURE ? "Pressure (hPa)" : axis == HEIGHT ? "Height (km)" : "";
  const bool lonlat = opts.x.axis == "lonlat";
  const std::string xtitle = lonlat ? "" : "Distance (km)";
  const float by0 = Y0 + gap + (xtitle != "" ? size : 0.0f) + size + gap + mark;
  const float by1 = Y1 - gap - (title != "" ? 1.3f * size : 0.5f * size);

  auto posY = [&] (float y)
  {
    return by0 + (by1 - by0) * (scaleY (y) - scaleY (ybot)) / (scaleY (ytop) - scaleY (ybot));
  };

  // Ticks of the vertical axis
  std::vector<tick_t> yticks;
  if ((by1 > by0) && (axis != RANK))
    {
      auto inside = [&] (float y) { return (y >= by0 - 0.1f * pixel) && (y <= by1 + 0.1f * pixel); };
      auto add = [&] (double v, bool check)
      {
        if ((axis == PRESSURE) && (v <= 0.0))
          return;
        const float y = posY (v);
        if (! inside (y))
          return;
        if (check)
          for (const auto & t : yticks)
            if (std::abs (t.pos - y) < 1.2f * size)
              return;
        yticks.push_back ({y, format ("%g", v)});
      };
      if (opts.y.levels.size () > 0)
        {
          for (float v : opts.y.levels)
            add (v, false);
        }
      else if (axis == PRESSURE)
        {
          for (double v : pressureTicks ())
            add (v, true);
        }
      else
        {
          const double step = niceStep (std::abs (ytop - ybot) * 2.0 * size / (by1 - by0));
          const double min = std::min (ybot, ytop), max = std::max (ybot, ytop);
          for (double k = std::ceil (min / step - 1e-6); k * step <= max + 1e-6 * step; k++)
            add (k == 0.0 ? 0.0 : k * step, false); // Not -0
        }
    }

  float wy = 0.0f;
  for (const auto & t : yticks)
    wy = std::max (wy, textWidth (font, t.label, size));

  // Widest label of the horizontal axis
  double length = 0.0;
  int nparts = 0;
  for (const auto & l : data.legs)
    {
      length += l.length;
      nparts = std::max (nparts, l.part + 1);
    }
  const float wx = lonlat ? textWidth (font, "88.8°N 188.8°W", size) : textWidth (font, format ("%.0f", length), size);

  const float bx0 = X0 + gap + (ytitle != "" ? size + gap : 0.0f) + wy + gap + mark;
  const float bx1 = X1 - gap - 0.5f * wx;
  const float hole = 1.5f * size;       // Between two parts
  const float width1 = bx1 - bx0 - hole * (nparts - 1);

  if ((width1 < 2.0f * size) || (by1 - by0 < 2.0f * size) || (length <= 0.0))
    {
      std::cerr << "Warning: section: " << (length > 0.0 ? "no room for the panel in section.position" : "no path") << std::endl;
      return;
    }

  box = glm::vec4 (bx0, by0, bx1, by1);

  // Parts : first abscissa and length
  std::vector<float> px (nparts, bx0);
  std::vector<double> plen (nparts, 0.0);
  for (const auto & l : data.legs)
    plen[l.part] += l.length;
  const double scaleX = width1 / length;
  for (int p = 1; p < nparts; p++)
    px[p] = px[p-1] + plen[p-1] * scaleX + hole;
  auto posX = [&] (int part, double s) { return static_cast<float> (px[part] + s * scaleX); };

  // Lines of one pixel at least, on the pixels
  auto snap = [&] (float x) { return (std::floor (x / pixel) + 0.5f) * pixel; };
  auto vline = [&] (const mesh_p & m, float x, float y0, float y1)
  {
    x = snap (x);
    m->addRect (x - 0.5f * pixel, y0, x + 0.5f * pixel, y1);
  };
  auto hline = [&] (const mesh_p & m, float y, float x0, float x1)
  {
    y = snap (y);
    m->addRect (x0, y - 0.5f * pixel, x1, y + 0.5f * pixel);
  };

  newMesh (opts.background)->addRect (X0, Y0, X1, Y1);

  // Field : a triangle is drawn when its three points are known
  std::vector<float> xx (Nx, nan_);
  for (int i = 0; i < Nx; i++)
    if (data.leg[i] >= 0)
      xx[i] = posX (data.legs[data.leg[i]].part, data.x[i]);

  auto joined = [&] (int i)
  {
    return (data.leg[i] >= 0) && (data.leg[i+1] >= 0) && (data.legs[data.leg[i]].part == data.legs[data.leg[i+1]].part);
  };

  {
    mesh_p m = newMesh (OptionColor (), true);
    m->palette = true;
    m->vertices.resize (static_cast<size_t> (Nx) * Nz);
    std::vector<char> ok (m->vertices.size ());
    for (size_t j = 0; j < m->vertices.size (); j++)
      {
        const float x = xx[j % Nx], v = data.values[j];
        float y = yy[j];
        y = (axis == PRESSURE) && (! (y > 0.0f)) ? nan_ : posY (y);
        ok[j] = std::isfinite (x) && std::isfinite (y) && std::isfinite (v);
        m->vertices[j] = ok[j] ? glm::vec3 (x, y, v) : glm::vec3 (0.0f);
      }
    for (int k = 0; k + 1 < Nz; k++)
      for (int i = 0; i + 1 < Nx; i++)
        {
          if (! joined (i))
            continue;
          const unsigned int a = k * Nx + i, b = a + 1, c = a + Nx, d = c + 1;
          // The diagonal leaves out the missing point, if there is one
          const bool ad = ok[a] && ok[d];
          const unsigned int t[2][3] = {{a, b, ad ? d : c}, {ad ? a : b, d, c}};
          for (const auto & tri : t)
            if (ok[tri[0]] && ok[tri[1]] && ok[tri[2]])
              m->indices.insert (m->indices.end (), tri, tri + 3);
        }
  }

  // Ground
  if (ground)
    {
      mesh_p m = newMesh (opts.ground.color, true);
      auto posG = [&] (int i)
      {
        const float g = gg[i];
        if ((! std::isfinite (g)) || ((axis == PRESSURE) && (g <= 0.0f)))
          return nan_;
        return std::min (std::max (posY (g), by0), by1);
      };
      for (int i = 0; i + 1 < Nx; i++)
        {
          if (! joined (i))
            continue;
          const float y0 = posG (i), y1 = posG (i + 1);
          if ((! std::isfinite (y0)) || (! std::isfinite (y1)) || ((y0 <= by0) && (y1 <= by0)))
            continue;
          const unsigned int k = m->vertices.size ();
          m->vertices.push_back (glm::vec3 (xx[i+0], by0, 0.0f));
          m->vertices.push_back (glm::vec3 (xx[i+1], by0, 0.0f));
          m->vertices.push_back (glm::vec3 (xx[i+1],  y1, 0.0f));
          m->vertices.push_back (glm::vec3 (xx[i+0],  y0, 0.0f));
          for (unsigned int j : {0, 1, 2, 2, 3, 0})
            m->indices.push_back (k + j);
        }
    }

  // Ticks of the horizontal axis; each part starts at 0
  std::vector<tick_t> xticks;
  {
    const double room = 1.25 * wx / scaleX;  // km
    float last = -std::numeric_limits<float>::max ();
    for (int p = 0; p < nparts; p++)
      {
        if (plen[p] <= 0.0)
          continue;
        double step = opts.x.interval;
        // Positions : from one end to the other one; distances : round numbers
        if (step <= 0.0)
          step = lonlat ? plen[p] / std::max (1.0, std::floor (plen[p] / room)) : niceStep (room);
        if (plen[p] / step > 1000.0)
          step = plen[p];
        for (int k = 0; k * step <= plen[p] * (1.0 + 1e-6); k++)
          {
            const double s = std::min (k * step, plen[p]);
            const float x = posX (p, s);
            const std::string label = lonlat ? lonlatName (pointAt (data, p, s)) : format ("%.6g", s);
            const float w = 0.5f * textWidth (font, label, size);
            const bool free = x - w > last;
            xticks.push_back ({x, free ? label : ""});
            if (free)
              last = x + w + 0.3f * size;
          }
      }
  }

  if (opts.grid.on)
    {
      mesh_p m = newMesh (opts.grid.color);
      for (const auto & t : xticks)
        vline (m, t.pos, by0, by1);
      for (const auto & t : yticks)
        for (int p = 0; p < nparts; p++)
          if (plen[p] > 0.0)
            hline (m, t.pos, px[p], posX (p, plen[p]));
    }

  mesh_p frame = newMesh (opts.frame.color);

  // Turning points of the path : dashed lines
  for (const auto & l : data.legs)
    if ((l.start > 0.0) && (l.length > 0.0))
      for (float y = by0; y < by1; y += 0.8f * size)
        vline (frame, posX (l.part, l.start), y, std::min (y + 0.4f * size, by1));

  // Frame of each part, and ticks
  for (int p = 0; p < nparts; p++)
    {
      if (plen[p] <= 0.0)
        continue;
      const float x0 = px[p], x1 = posX (p, plen[p]);
      hline (frame, by0, x0 - pixel, x1 + pixel);
      hline (frame, by1, x0 - pixel, x1 + pixel);
      vline (frame, x0, by0, by1);
      vline (frame, x1, by0, by1);
    }
  for (const auto & t : xticks)
    vline (frame, t.pos, by0 - mark, by0);
  for (const auto & t : yticks)
    hline (frame, t.pos, bx0 - mark, bx0);

  // Texts
  std::vector<std::string> str;
  std::vector<float> x, y, a;
  std::vector<StringTypes::align_t> align;
  auto text = [&] (const std::string & s, float x1, float y1, StringTypes::align_t al, float angle)
  {
    if (s == "")
      return;
    str.push_back (s);
    x.push_back (x1);
    y.push_back (y1);
    align.push_back (al);
    a.push_back (angle);
  };
  for (const auto & t : xticks)
    text (t.label, t.pos, by0 - mark - 0.5f * gap, StringTypes::N, 0.0f);
  for (const auto & t : yticks)
    text (t.label, bx0 - mark - 0.5f * gap, t.pos, StringTypes::E, 0.0f);
  text (xtitle, 0.5f * (bx0 + bx1), Y0 + 0.5f * gap, StringTypes::S, 0.0f);
  // Rotated texts are placed by their centre
  text (ytitle, X0 + gap + 0.5f * size, 0.5f * (by0 + by1), StringTypes::C, 90.0f);
  text (title, 0.5f * (bx0 + bx1), by1 + 0.75f * gap, StringTypes::S, 0.0f);

  if (str.size () > 0)
    {
      String2D<0,0> s;
      s.setup (font, str, x, y, size, align, a);
      s.setForegroundColor (opts.font.color.foreground);
      s.setBackgroundColor (opts.font.color.background);
      s.setHalo (opts.font.halo.width);
      texts.push_back (s);
    }

  for (auto & m : meshes)
    m->upload ();
}

void Section::render (const glm::mat4 & MVP) const
{
  if ((! isReady ()) || meshes.empty ())
    return;

  Program * program = Program::load ("SECTION");
  program->use ();

  palette.set (program);
  program->set ("MVP", MVP);
  program->set ("box", box);

  // Over the map, whatever its depth
  GLint func;
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  glDepthFunc (GL_ALWAYS);
  glDisable (GL_CULL_FACE);

  for (const auto & m : meshes)
    {
      if (m->count == 0)
        continue;
      program->set ("lpalette", m->palette);
      program->set ("color0", m->color);
      program->set ("clip", m->clip);
      m->VAID.bind ();
      glDrawElements (GL_TRIANGLES, m->count, GL_UNSIGNED_INT, nullptr);
      m->VAID.unbind ();
    }

  for (const auto & t : texts)
    t.render (MVP);

  glEnable (GL_CULL_FACE);
  glDepthFunc (func);
}

}
