#include "glGrib/Grid.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace glGrib
{

namespace
{

// Indices k of the multiples k * d in (lo, hi) if open, else [lo, hi)
void multiples (float d, float lo, float hi, bool open, int * k0, int * n)
{
  int ka = static_cast<int> (std::ceil (lo / d));
  if (open && (ka * d <= lo))
    ka++;
  int kb = static_cast<int> (std::floor (hi / d));
  if (kb * d >= hi)
    kb--;
  *k0 = ka;
  *n = std::max (0, kb - ka + 1);
}

}

std::vector<Grid::line_t> Grid::parallels (const OptionsGrid & o)
{
  std::vector<line_t> l;
  if (o.dlat > 0.0f)
    {
      // Multiples of dlat, poles excluded
      int k0, n;
      multiples (o.dlat, -90.0f, 90.0f, true, &k0, &n);
      for (int i = n - 1; i >= 0; i--)
        l.push_back ({(k0 + i) * o.dlat, k0 + i});
    }
  else
    {
      // GRID.vs : latitudes -90 + i * 180 / resolution, i = 1 .. resolution-1
      int jlat = o.resolution / 2;
      for (int i = 1; i < o.resolution; i++)
        {
          int ilat = o.resolution - i;
          int j = ((o.resolution % 2) && (ilat > o.resolution / 2)) ? jlat + 1 : jlat;
          l.push_back ({180.0f / 2 - i * 180.0f / o.resolution, ilat - j});
        }
    }
  return l;
}

std::vector<Grid::line_t> Grid::meridians (const OptionsGrid & o)
{
  std::vector<line_t> l;
  if (o.dlon > 0.0f)
    {
      // Multiples of dlon in [-180, 180)
      int k0, n;
      multiples (o.dlon, -180.0f, 180.0f, false, &k0, &n);
      for (int i = 0; i < n; i++)
        l.push_back ({(k0 + i) * o.dlon, k0 + i});
    }
  else
    {
      for (int i = -o.resolution; i < o.resolution; i++)
        l.push_back ({i * 360.0f / (2.0f * o.resolution), i});
    }
  return l;
}

std::string Grid::label (const OptionsGrid & o, float v, bool lat)
{
  auto format = [&o] (float x)
  {
    int len = snprintf (nullptr, 0, o.labels.format->c_str (), x);
    std::vector<char> tmp (std::max (len, 0) + 1);
    snprintf (tmp.data (), tmp.size (), o.labels.format->c_str (), x);
    return std::string (tmp.data ());
  };

  if (! o.labels.nswe.on)
    return format (v);

  // Absolute value without sign nor leading spaces, then N/S/E/W (none at 0 and 180)
  std::string s = format (std::abs (v)), t;
  for (char c : s)
    if ((c != '+') && ((c != ' ') || (t.length () > 0)))
      t += c;
  if (lat && (v != 0.0f))
    t += v > 0.0f ? "N" : "S";
  if ((! lat) && (v != 0.0f) && (std::abs (v) != 180.0f))
    t += v > 0.0f ? "E" : "W";
  return t;
}

void Grid::setup (const OptionsGrid & o)
{
  d.opts = o;

  if (! o.on)
    return;

  if (o.dlat > 0.0f)
    multiples (o.dlat, -90.0f, 90.0f, true, &klat0, &nlat);
  if (o.dlon > 0.0f)
    multiples (o.dlon, -180.0f, 180.0f, false, &klon0, &nlon);

  if (d.opts.labels.on)
    {
      FontPtr font = getGlGribFontPtr (d.opts.labels.font);

      std::vector<std::string> L;
      std::vector<float> X, Y, Z, A;

      X.reserve (d.opts.resolution); Y.reserve (d.opts.resolution);
      Z.reserve (d.opts.resolution); A.reserve (d.opts.resolution);
      L.reserve (d.opts.resolution);

      auto push = [&X, &Y, &Z, &A, &L, this] (float lon, float lat, const std::string & l)
      {
        float x, y, z; 
        float a = d.opts.labels.angle;
        lonlat2xyz (deg2rad * lon, deg2rad * lat, &x, &y, &z);
        X.push_back (x); Y.push_back (y);
	Z.push_back (z); A.push_back (a);
	L.push_back (l);
      };

      for (const auto & l : parallels (d.opts))
        push (d.opts.labels.lon, l.value, label (d.opts, l.value, true));

      for (const auto & l : meridians (d.opts))
        push (l.value, d.opts.labels.lat, label (d.opts, l.value, false));

      d.labels.setup (font, L, X, Y, Z, A, d.opts.labels.font.bitmap.scale, StringTypes::C);
      d.labels.setForegroundColor (d.opts.labels.font.color.foreground);
      d.labels.setBackgroundColor (d.opts.labels.font.color.background);
      d.labels.setHalo (d.opts.labels.font.halo.width);
      d.labels.setCollision (d.opts.labels.collision.on);
      // Labels on the grid, not under it
      d.labels.setScale (d.opts.scale);
    }

  setReady ();
}

void Grid::render (const View & view, const OptionsLight & light) const
{
  Program * program = Program::load ("GRID");
  program->use ();

  view.setMVP (program);
  program->set ("color0", d.opts.color);
  program->set ("scale", d.opts.scale);

  program->set ("resolution", d.opts.resolution);
  program->set ("nn", d.opts.points);
  program->set ("frag_nn", d.opts.points);
  program->set ("interval", d.opts.interval);
  program->set ("dash_length", d.opts.dash_length);
  program->set ("dlat", d.opts.dlat);
  program->set ("dlon", d.opts.dlon);
  program->set ("klat0", klat0);
  program->set ("klon0", klon0);

  // Number of parallels and of meridians
  int np = d.opts.dlat > 0.0f ? nlat : d.opts.resolution - 1;
  int nm = d.opts.dlon > 0.0f ? nlon : 2 * d.opts.resolution;

  VAID.bind ();

  program->set ("do_lat", 0);
  program->set ("frag_do_lat", 0);
  glDrawArrays (GL_LINE_STRIP, 0, np * (d.opts.points + 1));

  program->set ("do_lat", 1);
  program->set ("frag_do_lat", 1);
  glDrawArrays (GL_LINE_STRIP, 0, nm * (d.opts.points / 2 + 1));

  VAID.unbind ();

  view.delMVP (program);
}

void Grid::renderFront (const View & view, const OptionsLight &) const
{
  d.labels.render (view, OptionsLight ());
}

}
