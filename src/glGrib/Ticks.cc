#include "glGrib/Ticks.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Clear.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace glGrib
{

Ticks & Ticks::operator= (const Ticks & other)
{
  if (this == &other)
    return *this;

  if (other.isReady ())
    {
      clear (*this);
      opts = other.opts;
      ticks = other.ticks;
      frame = other.frame;
      setReady ();
    }
  else
    {
      // Reset (glGrib::clear) : the next reSize rebuilds labels and ticks
      Object2D::operator= (other);
      opts = other.opts;
      width = 0;
      height = 0;
      clear (labels);
      ticks.VAID.clear ();
      numberOfTicks = 0;
    }
  return *this;
}

void Ticks::setup (const OptionsTicks & o)
{
  if (o.lines.on)
    goto on;

  if (o.frame.on)
    goto on;

  if (o.labels.on)
    goto on;

  opts = o;

  return;

on:

  opts = o;
  setReady ();
}

template <>
void Ticks::ticks_t::render (const glm::mat4 & MVP) const
{
  Program * program = Program::load ("TICKS");
  program->use ();
  
  int kind = ticks->opts.lines.kind;
  
  program->set ("MVP", MVP);
  program->set ("N", float (StringTypes::N));
  program->set ("S", float (StringTypes::S));
  program->set ("W", float (StringTypes::W));
  program->set ("E", float (StringTypes::E));
  program->set ("color0", ticks->opts.lines.color);
  program->set ("length", ticks->opts.lines.length);
  program->set ("width", ticks->opts.lines.width);
  program->set ("kind", kind);
  
  if (ticks->opts.lines.width == 0.0f)
    {
      drawElementsInstanced (GL_LINES, {1, 2}, ticks->numberOfTicks);
    }
  else
    {
      if (kind == 0)
        {
          drawElementsInstanced (GL_TRIANGLES, {0, 1, 2, 0, 2, 3}, ticks->numberOfTicks);
        }
      else if (kind == 1)
        {
          drawElementsInstanced (GL_TRIANGLES, {0, 1, 2}, ticks->numberOfTicks);
        }
    }
  
}

template <>
void Ticks::frame_t::render (const glm::mat4 & MVP) const
{
  Program * program = Program::load ("FTICKS");
  program->use ();
  
  program->set ("MVP", MVP);
  
  float ratio = float (ticks->width) / float (ticks->height);
  
  program->set ("xmin", ticks->vopts.clip.xmin * ratio);
  program->set ("xmax", ticks->vopts.clip.xmax * ratio);
  program->set ("ymin", ticks->vopts.clip.ymin);
  program->set ("ymax", ticks->vopts.clip.ymax);
  program->set ("width", ticks->opts.frame.width);
  program->set ("color0", ticks->opts.frame.color);
  
  
  drawElementsInstanced (GL_TRIANGLES, {0, 1, 2, 0, 2, 3}, 4);
}

void Ticks::render (const glm::mat4 & MVP) const
{
  if ((! isReady ()) || (! opts.visible.on))
    return;

  if (opts.lines.on)
    ticks.VAID.render (MVP);

  if (opts.frame.on)
    frame.VAID.render (MVP);

  if (opts.labels.on)
    labels.render (MVP);

}


namespace
{

// The format has one floating point conversion (OptionNumberFormat)
std::string formatLabel (const OptionNumberFormat & format, double v)
{
  int len = snprintf (nullptr, 0, format->c_str (), v);
  std::vector<char> tmp (std::max (len, 0) + 1);
  snprintf (tmp.data (), tmp.size (), format->c_str (), v);
  std::string s = std::string (tmp.data ());
  // Labels are centred on their tick
  while ((s.length () > 0) && (s[0] == ' '))
    s = s.substr (1);
  return s;
}

}

void Ticks::createStr 
(const OptionsTicksSide & sopts,
 StringTypes::align_t _align, const View & view, 
 std::vector<std::string> & S, std::vector<float> & X, 
 std::vector<float> & Y, std::vector<float> & A,
 std::vector<StringTypes::align_t> & align)
{
  float ratio = float (width) / float (height);

  // Latitudes on the E and W sides, longitudes on the N and S sides
  bool ew;
  float p0, p1;

  switch (_align)
    {
      case StringTypes::E: 
      case StringTypes::W: 
        ew = true;
        p0 = height * vopts.clip.ymin; p1 = height * vopts.clip.ymax;
        break;
      case StringTypes::N: 
      case StringTypes::S: 
        ew = false;
        p0 = width * vopts.clip.xmin; p1 = width * vopts.clip.xmax;
        break;
      default: 
        throw std::runtime_error (std::string ("Unexpected alignment"));
        break;
    }

  // Ticks at -90 + k * dlat, k * dlon
  const float d = ew ? sopts.dlat : sopts.dlon;
  const float v0 = ew ? -90.0f : 0.0f;

  // Screen coordinates of position p along the side
  auto xy = [&] (float p, float * x, float * y)
  {
    switch (_align)
      {
        case StringTypes::E: *x = width * vopts.clip.xmax; *y = p; break;
        case StringTypes::W: *x = width * vopts.clip.xmin; *y = p; break;
        case StringTypes::N: *x = p; *y = height * vopts.clip.ymax; break;
        default:             *x = p; *y = height * vopts.clip.ymin; break;
      }
  };

  // Latitude or longitude at position p; false if off the Earth
  auto value = [&] (float p, float * v)
  {
    float x, y, lat = 0.0f, lon = 0.0f;
    xy (p, &x, &y);
    if (! view.getLatLonFromScreenCoords (x, y, &lat, &lon))
      return false;
    *v = ew ? lat : lon;
    return true;
  };

  // Longitudes : bring b within 180 degrees of a
  auto unwrap = [ew] (float a, float b)
  {
    if (! ew)
      {
        while (b - a > 180.0f) b -= 360.0f;
        while (a - b > 180.0f) b += 360.0f;
      }
    return b;
  };

  // Sample the side every 2 pixels, corners included
  const int n = std::max (1, static_cast<int> (std::ceil ((p1 - p0) / 2.0f)));

  const bool NSWE = sopts.nswe.on;

  auto push = [&] (float p, float val)
  {
    float x, y;
    xy (p, &x, &y);
    float lab = val;
    if (! ew)
      lab = std::fmod (std::fmod (val + 180.0f, 360.0f) + 360.0f, 360.0f) - 180.0f;
    std::string s;
    if (NSWE)
      s = formatLabel (opts.labels.format, std::abs (lab)) 
        + (ew ? (lab >= 0 ? "N" : "S") : (lab >= 0 ? "E" : "W"));
    else
      s = formatLabel (opts.labels.format, lab);
    S.push_back (s);
    X.push_back (x * ratio / width);
    Y.push_back (y / height);
    A.push_back (0.0f);
    align.push_back (_align);
  };

  bool havePrev = false;
  float pa = 0.0f, va = 0.0f;

  for (int i = 0; i <= n; i++)
    {
      const float ps = p0 + (p1 - p0) * float (i) / float (n);
      float pb = ps, vb;

      if (! value (pb, &vb))
        {
          if (havePrev)
            {
              // Last valid point before the limb
              float pv = pa, pn = pb;
              for (int k = 0; k < 30; k++)
                {
                  float pm = 0.5f * (pv + pn), vm;
                  if (value (pm, &vm))
                    pv = pm;
                  else
                    pn = pm;
                }
              pb = pv;
              value (pb, &vb);
            }
          else
            {
              continue;
            }
        }
      else if ((! havePrev) && (i > 0))
        {
          // First valid point after the limb
          float pv = pb, pn = p0 + (p1 - p0) * float (i - 1) / float (n);
          for (int k = 0; k < 30; k++)
            {
              float pm = 0.5f * (pv + pn), vm;
              if (value (pm, &vm))
                pv = pm;
              else
                pn = pm;
            }
          pa = pv;
          value (pa, &va);
          havePrev = true;
        }

      if (! havePrev)
        {
          // First point of a run : tick on the point itself
          float k = (vb - v0) / d;
          if (k == std::round (k))
            push (pb, vb);
        }
      else
        {
          float vc = unwrap (va, vb);
          float lo = std::min (va, vc), hi = std::max (va, vc);
          // Longitudes jump near a pole : no tick
          if ((! ew) && (hi - lo > 90.0f))
            hi = lo - 1.0f;
          // Values in (va, vc] : va was done with the previous interval
          for (int k = static_cast<int> (std::ceil ((lo - v0) / d)); v0 + k * d <= hi; k++)
            {
              float val = v0 + k * d;
              if (val == va)
                continue;
              // Bisection : f (p) = value (p) - val changes sign between pa and pb
              float pl = pa, ph = pb, fl = unwrap (val, va) - val;
              for (int it = 0; it < 30; it++)
                {
                  float pm = 0.5f * (pl + ph), vm;
                  if (! value (pm, &vm))
                    break;
                  float fm = unwrap (val, vm) - val;
                  if ((fm < 0.0f) == (fl < 0.0f))
                    {
                      pl = pm; fl = fm;
                    }
                  else
                    {
                      ph = pm;
                    }
                }
              push (0.5f * (pl + ph), val);
            }
        }

      // A point found at the limb ends the run
      havePrev = pb == ps;
      pa = pb; va = vb;
    }

}


glm::vec2 Ticks::labelOffset (StringTypes::align_t a) const
{
  // Kind 1 : the label sits inside the triangle
  if ((! opts.lines.on) || (opts.lines.kind != 0))
    return glm::vec2 (0.0f, 0.0f);

  const float l = opts.lines.length;

  switch (a)
    {
      case StringTypes::N: return glm::vec2 (0.0f, -l);
      case StringTypes::S: return glm::vec2 (0.0f, +l);
      case StringTypes::E: return glm::vec2 (-l, 0.0f);
      case StringTypes::W: return glm::vec2 (+l, 0.0f);
      default: return glm::vec2 (0.0f, 0.0f);
    }
}

void Ticks::reSize (const View & view)
{
  if ((! opts.labels.on) && (! opts.lines.on) && (! opts.frame.on))
    return;

  if (! isReady ())
    return;

  if ((vopts == view.getOptions ()) && 
      (width == view.getWidth ()) && 
      (height == view.getHeight ()))
    return;

  vopts = view.getOptions ();
  width = view.getWidth (); 
  height = view.getHeight ();

  // Create ticks labels
  std::vector<std::string> S; 
  std::vector<float> X, Y, A;
  std::vector<StringTypes::align_t> align;

  if (opts.E.on)
    createStr (opts.E, StringTypes::E, view, S, X, Y, A, align);
  if (opts.W.on)
    createStr (opts.W, StringTypes::W, view, S, X, Y, A, align);
  if (opts.N.on)
    createStr (opts.N, StringTypes::N, view, S, X, Y, A, align);
  if (opts.S.on)
    createStr (opts.S, StringTypes::S, view, S, X, Y, A, align);

  if (opts.labels.on)
    {
      clear (labels);

      FontPtr font = getGlGribFontPtr (opts.labels.font); 

      // Labels beyond the tick marks
      std::vector<float> XL (X), YL (Y);
      for (size_t i = 0; i < S.size (); i++)
        {
          glm::vec2 d = labelOffset (align[i]);
          XL[i] += d.x;
          YL[i] += d.y;
        }

      labels.setup (font, S, XL, YL, opts.labels.font.bitmap.scale, align, A);
      labels.setForegroundColor (opts.labels.font.color.foreground);
      labels.setBackgroundColor (opts.labels.font.color.background);
      labels.setHalo (opts.labels.font.halo.width);
    }


  if (opts.lines.on)
    {
      ticks.VAID.clear ();

      // Coordinates of ticks
      std::vector<glm::vec3> XYa (S.size ());

      for (size_t i = 0; i < XYa.size (); i++)
        {
          XYa[i].x = X[i];
          XYa[i].y = Y[i];
          XYa[i].z = align[i];
        }

      vertexbuffer = OpenGLBufferPtr<glm::vec3> (XYa);

      numberOfTicks = XYa.size ();
    }

}

template <>
void Ticks::ticks_t::setupVertexAttributes () const
{
  Program * program = Program::load ("TICKS");
  ticks->vertexbuffer->bind (GL_ARRAY_BUFFER);
  auto attr = program->getAttributeLocation ("xya");
  glEnableVertexAttribArray (attr); 
  glVertexAttribPointer (attr, 3, GL_FLOAT, GL_FALSE, 0, nullptr); 
  glVertexAttribDivisor (attr, 1);
}

template <>
void Ticks::frame_t::setupVertexAttributes () const
{
  // Needed to use a shader
}

}

