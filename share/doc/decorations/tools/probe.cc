// Probe of the map decorations : runs the CPU part of glGrib::Ticks and
// glGrib::Mapscale on a View built from glgrib options, without OpenGL, and
// compares the result with exact values.
//
// Usage : probe ticks    OPTIONS... : tick positions vs exact positions
//         probe mapscale OPTIONS... : mapscale length vs local scale
//         probe grid     OPTIONS... : latitudes of grid lines and of grid labels
//         probe labels   OPTIONS... : tick labels of each side
//         probe offsets  OPTIONS... : offset of the tick labels of each side (DP13)
//         probe gridlines OPTIONS... : parallels, meridians and their labels (DP14)
//         probe polar    OPTIONS... : angles of the grid labels in a polar view (DP15)
//
// The tick positions are computed by Ticks::createStr (the code of glgrib);
// the exact positions by sampling each side of the window every 1/20 pixel.

// Standard headers first : the glGrib headers are read with "private" defined as "public"
#include <sstream>
#include <fstream>
#include <list>
#include <limits>
#include <thread>
#include <mutex>
#include <atomic>
#include <type_traits>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <cstring>
#include <cstdio>
#include <functional>
#include <iterator>
#include <tuple>
#include <utility>
#include <deque>
#include <queue>
#include <condition_variable>
#include <regex>
#include <chrono>
#include <exception>
#include <numeric>
#include <unordered_set>
#include <stack>
#include <bitset>
#include <random>
#include <complex>
#include <initializer_list>
#include <typeinfo>
#include <streambuf>
#include <ostream>
#include <istream>
#include <ios>
#include <locale>
#include <codecvt>
#include <future>
#include <valarray>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <stdexcept>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define private public
#include "glGrib/Ticks.h"
#include "glGrib/View.h"
#include "glGrib/Mapscale.h"
#include "glGrib/Grid.h"
#undef private
#include "glGrib/Options.h"

namespace
{

struct tick_t
{
  float pos;      // Pixels along the side
  float value;    // Latitude or longitude
};

const char * sideName (glGrib::StringTypes::align_t a)
{
  switch (a)
    {
      case glGrib::StringTypes::N: return "N";
      case glGrib::StringTypes::S: return "S";
      case glGrib::StringTypes::E: return "E";
      case glGrib::StringTypes::W: return "W";
      default: return "?";
    }
}

// Exact ticks of one side : sample the side every 1/20 pixel
std::vector<tick_t> exactTicks (const glGrib::View & view, const glGrib::OptionsView & vopts,
                                glGrib::StringTypes::align_t a, float dlat, float dlon)
{
  const int W = view.getWidth (), H = view.getHeight ();
  const bool ew = (a == glGrib::StringTypes::E) || (a == glGrib::StringTypes::W);
  const float p0 = ew ? H * vopts.clip.ymin : W * vopts.clip.xmin;
  const float p1 = ew ? H * vopts.clip.ymax : W * vopts.clip.xmax;
  const int n = static_cast<int> ((p1 - p0) * 20);
  std::vector<tick_t> t;
  bool havePrev = false;
  float vprev = 0.0f, pprev = 0.0f;
  for (int i = 0; i <= n; i++)
    {
      float p = p0 + (p1 - p0) * i / n;
      float x, y;
      switch (a)
        {
          case glGrib::StringTypes::E: x = W * vopts.clip.xmax; y = p; break;
          case glGrib::StringTypes::W: x = W * vopts.clip.xmin; y = p; break;
          case glGrib::StringTypes::N: x = p; y = H * vopts.clip.ymax; break;
          default:                     x = p; y = H * vopts.clip.ymin; break;
        }
      float lat, lon;
      if (! view.getLatLonFromScreenCoords (x, y, &lat, &lon))
        {
          havePrev = false;
          continue;
        }
      float v = ew ? lat : lon;
      if (havePrev)
        {
          float d = ew ? dlat : dlon;
          float va = vprev, vb = v;
          if (! ew)
            {
              // Longitudes : unwrap vb near va
              while (vb - va > 180.0f) vb -= 360.0f;
              while (va - vb > 180.0f) vb += 360.0f;
            }
          float lo = std::min (va, vb), hi = std::max (va, vb);
          for (int k = static_cast<int> (std::ceil (lo / d)); k * d <= hi; k++)
            {
              float val = k * d;
              if ((val == va) && (i > 1))   // Counted with the previous segment
                continue;
              float f = (vb == va) ? 0.0f : (val - va) / (vb - va);
              float vv = val;
              if (! ew)
                vv = std::fmod (std::fmod (val + 180.0f, 360.0f) + 360.0f, 360.0f) - 180.0f;
              t.push_back ({pprev + f * (p - pprev), vv});
            }
        }
      havePrev = true;
      vprev = v;
      pprev = p;
    }
  return t;
}

int probeTicks (const glGrib::Options & opts)
{
  glGrib::View view;
  view.setup (opts.view);
  view.setViewport (opts.render.width, opts.render.height);

  glGrib::Ticks ticks;
  ticks.opts = opts.ticks;
  ticks.vopts = view.getOptions ();
  ticks.width = view.getWidth ();
  ticks.height = view.getHeight ();

  const float W = view.getWidth (), H = view.getHeight ();
  const float ratio = W / H;

  struct side_t { const glGrib::OptionsTicksSide * o; glGrib::StringTypes::align_t a; };
  std::vector<side_t> sides = {{&opts.ticks.N, glGrib::StringTypes::N}, {&opts.ticks.S, glGrib::StringTypes::S},
                               {&opts.ticks.W, glGrib::StringTypes::W}, {&opts.ticks.E, glGrib::StringTypes::E}};

  int total_missing = 0, total_extra = 0;
  float total_err = 0.0f;

  for (const auto & s : sides)
    {
      std::vector<std::string> S;
      std::vector<float> X, Y, A;
      std::vector<glGrib::StringTypes::align_t> align;
      ticks.createStr (*s.o, s.a, view, S, X, Y, A, align);

      const bool ew = (s.a == glGrib::StringTypes::E) || (s.a == glGrib::StringTypes::W);
      std::vector<tick_t> code;
      for (size_t i = 0; i < S.size (); i++)
        {
          float pos = ew ? Y[i] * H : X[i] / ratio * W;
          code.push_back ({pos, std::stof (S[i])});
        }
      std::vector<tick_t> exact = exactTicks (view, ticks.vopts, s.a, s.o->dlat, s.o->dlon);

      // Match each exact tick with the nearest code tick of the same value
      std::vector<bool> used (code.size (), false);
      int missing = 0;
      float maxerr = 0.0f;
      std::string missed;
      for (const auto & e : exact)
        {
          int best = -1;
          for (size_t i = 0; i < code.size (); i++)
            if ((! used[i]) && (std::abs (code[i].value - e.value) < 1.0e-3f))
              if ((best < 0) || (std::abs (code[i].pos - e.pos) < std::abs (code[best].pos - e.pos)))
                best = i;
          if ((best < 0) || (std::abs (code[best].pos - e.pos) > 50.0f))
            {
              missing++;
              char tmp[64];
              snprintf (tmp, sizeof (tmp), " %g@%.0fpx", e.value, e.pos);
              missed += tmp;
              continue;
            }
          used[best] = true;
          maxerr = std::max (maxerr, std::abs (code[best].pos - e.pos));
        }
      int extra = 0;
      std::string extras;
      for (size_t i = 0; i < code.size (); i++)
        if (! used[i])
          {
            extra++;
            char tmp[64];
            snprintf (tmp, sizeof (tmp), " %g@%.0fpx", code[i].value, code[i].pos);
            extras += tmp;
          }
      std::cout << "  side " << sideName (s.a) << " : exact " << std::setw (3) << exact.size ()
                << ", drawn " << std::setw (3) << code.size ()
                << ", missing " << std::setw (2) << missing
                << ", extra " << std::setw (2) << extra
                << ", max position error " << std::fixed << std::setprecision (1) << maxerr << " px";
      if (missing > 0)
        std::cout << " ; missing :" << missed;
      if (extra > 0)
        std::cout << " ; extra :" << extras;
      std::cout << std::endl;
      total_missing += missing;
      total_extra += extra;
      total_err = std::max (total_err, maxerr);
    }
  return 0;
}

// Labels of the ticks, side by side, between brackets
int probeLabels (const glGrib::Options & opts)
{
  glGrib::View view;
  view.setup (opts.view);
  view.setViewport (opts.render.width, opts.render.height);

  glGrib::Ticks ticks;
  ticks.opts = opts.ticks;
  ticks.vopts = view.getOptions ();
  ticks.width = view.getWidth ();
  ticks.height = view.getHeight ();

  struct side_t { const glGrib::OptionsTicksSide * o; glGrib::StringTypes::align_t a; };
  std::vector<side_t> sides = {{&opts.ticks.N, glGrib::StringTypes::N}, {&opts.ticks.S, glGrib::StringTypes::S},
                               {&opts.ticks.W, glGrib::StringTypes::W}, {&opts.ticks.E, glGrib::StringTypes::E}};
  for (const auto & s : sides)
    {
      std::vector<std::string> S;
      std::vector<float> X, Y, A;
      std::vector<glGrib::StringTypes::align_t> align;
      ticks.createStr (*s.o, s.a, view, S, X, Y, A, align);
      std::cout << "  side " << sideName (s.a) << " :";
      for (const auto & l : S)
        std::cout << " [" << l << "]";
      std::cout << std::endl;
    }
  return 0;
}

int probeMapscale (const glGrib::Options & opts)
{
  glGrib::View view;
  view.setup (opts.view);
  view.setViewport (opts.render.width, opts.render.height);
  const double a = 6371.229;
  // What Mapscale::reSize uses
  float code = a * glGrib::Mapscale::distPerHeight (view);
  // Local scale at the centre : one pixel
  float local = a * view.pixelToDistAtNadir (1.0f) * view.getHeight ();
  // Local scale at the mapscale (bottom left of the window)
  const auto & p = opts.mapscale.position;
  float x0 = view.getHeight () * p.xmin, x1 = view.getHeight () * p.xmax, y = view.getHeight () * p.ymin;
  float la0, lo0, la1, lo1;
  float bar = -1.0f;
  if (view.getLatLonFromScreenCoords (x0, y, &la0, &lo0) && view.getLatLonFromScreenCoords (x1, y, &la1, &lo1))
    {
      glm::dvec3 u (std::cos (glm::radians (la0)) * std::cos (glm::radians (lo0)), std::cos (glm::radians (la0)) * std::sin (glm::radians (lo0)), std::sin (glm::radians (la0)));
      glm::dvec3 v (std::cos (glm::radians (la1)) * std::cos (glm::radians (lo1)), std::cos (glm::radians (la1)) * std::sin (glm::radians (lo1)), std::sin (glm::radians (la1)));
      bar = a * std::acos (glm::clamp (glm::dot (u, v), -1.0, 1.0)) / (p.xmax - p.xmin);
    }
  // Local horizontal scale at the centre of the view (the bar is horizontal) : 20 pixels
  float horiz = -1.0f;
  {
    float xc, yc;
    view.getScreenCoordsFromLatLon (&xc, &yc, opts.view.lat, opts.view.lon);
    float lac, loc, lad, lod;
    if (view.getLatLonFromScreenCoords (xc - 10.0f, yc, &lac, &loc) && view.getLatLonFromScreenCoords (xc + 10.0f, yc, &lad, &lod))
      {
        glm::dvec3 u (std::cos (glm::radians ((double)lac)) * std::cos (glm::radians ((double)loc)), std::cos (glm::radians ((double)lac)) * std::sin (glm::radians ((double)loc)), std::sin (glm::radians ((double)lac)));
        glm::dvec3 v (std::cos (glm::radians ((double)lad)) * std::cos (glm::radians ((double)lod)), std::cos (glm::radians ((double)lad)) * std::sin (glm::radians ((double)lod)), std::sin (glm::radians ((double)lad)));
        horiz = a * std::acos (glm::clamp (glm::dot (u, v), -1.0, 1.0)) * view.getHeight () / 20.0;
      }
  }
  std::cout << std::fixed << std::setprecision (0)
            << "  km per window height : mapscale " << code << ", horizontal at the centre " << horiz
            << ", vertical at the centre " << local
            << ", along the bar " << bar << " (ratio mapscale / horizontal at the centre " << std::setprecision (2) << code / horiz << ")" << std::endl;
  return 0;
}

int probeGrid (const glGrib::Options & opts)
{
  // Same formulas as GRID.vs and Grid::setup
  const int r = opts.grid.resolution;
  std::set<int> lines, labels;
  for (int ilat = 1; ilat <= r - 1; ilat++)
    lines.insert (static_cast<int> (std::lround (10.0 * (180.0 * ilat / r - 90.0))));
  for (int i = 1; i < r; i++)
    labels.insert (static_cast<int> (std::lround (10.0 * (90.0 - i * 180.0 / r))));
  std::cout << "  resolution " << r << " : parallels at";
  for (int l : lines) std::cout << " " << l / 10.0;
  std::cout << std::endl << "  latitude labels at";
  for (int l : labels) std::cout << " " << l / 10.0;
  std::cout << std::endl << "  parallels without label :";
  for (int l : lines) if (! labels.count (l)) std::cout << " " << l / 10.0;
  std::cout << std::endl;
  return 0;
}


// Offset of the tick labels of each side (Ticks::labelOffset)
int probeOffsets (const glGrib::Options & opts)
{
  glGrib::Ticks ticks;
  ticks.opts = opts.ticks;
  for (auto a : {glGrib::StringTypes::N, glGrib::StringTypes::S, glGrib::StringTypes::W, glGrib::StringTypes::E})
    {
      glm::vec2 d = ticks.labelOffset (a);
      std::cout << "  side " << sideName (a) << " : " << d.x << " " << d.y << std::endl;
    }
  return 0;
}

// Lines of the grid and their labels (Grid::parallels, Grid::meridians, Grid::label)
int probeGridLines (const glGrib::Options & opts)
{
  std::cout << "  parallels :";
  for (const auto & l : glGrib::Grid::parallels (opts.grid))
    std::cout << " " << l.value;
  std::cout << std::endl << "  meridians :";
  for (const auto & l : glGrib::Grid::meridians (opts.grid))
    std::cout << " " << l.value;
  std::cout << std::endl << "  latitude labels :";
  for (const auto & l : glGrib::Grid::parallels (opts.grid))
    std::cout << " [" << glGrib::Grid::label (opts.grid, l.value, true) << "]";
  std::cout << std::endl << "  longitude labels :";
  for (const auto & l : glGrib::Grid::meridians (opts.grid))
    std::cout << " [" << glGrib::Grid::label (opts.grid, l.value, false) << "]";
  std::cout << std::endl;
  return 0;
}

// Angles of the grid labels in a polar view : rule of FONT.vs (tangent to the
// parallel, then turned by 180 degrees if the angle is in (90, 270)), computed
// with the screen positions of the labels and of the pole
int probePolar (const glGrib::Options & opts)
{
  glGrib::View view;
  view.setup (opts.view);
  view.setViewport (opts.render.width, opts.render.height);
  const std::string proj = opts.view.projection;
  const float p = proj == "POLAR_NORTH" ? +1.0f : -1.0f;
  float xp, yp;
  view.getScreenCoordsFromLatLon (&xp, &yp, 90.0f * p, 0.0f);
  int n = 0, before = 0, after = 0;
  auto angle = [&] (float lat, float lon)
  {
    float x, y;
    view.getScreenCoordsFromLatLon (&x, &y, lat, lon);
    if ((x < 0) || (y < 0) || (x > view.getWidth ()) || (y > view.getHeight ()))
      return;
    if (std::abs (lat) == 90.0f)
      return;
    float A = glm::radians (opts.grid.labels.angle) + M_PI / 2.0f + (p - 1.0f) * M_PI / 2.0f
            + std::atan2 (y - yp, x - xp);
    n++;
    if (std::cos (A) < 0.0f)
      before++;
    if (std::cos (A) < 0.0f)
      A = A + M_PI;
    if (std::cos (A) < -1.0e-6f)
      after++;
  };
  for (const auto & l : glGrib::Grid::parallels (opts.grid))
    angle (l.value, opts.grid.labels.lon);
  for (const auto & l : glGrib::Grid::meridians (opts.grid))
    angle (opts.grid.labels.lat, l.value);
  std::cout << "  labels in the window " << n << ", upside down without the rule " << before
            << ", upside down " << after << std::endl;
  return 0;
}

}

int main (int argc, const char * argv[])
{
  if (argc < 2)
    {
      std::cerr << "Usage : probe ticks|mapscale|grid|labels|offsets|gridlines|polar OPTIONS..." << std::endl;
      return 1;
    }
  std::string what = argv[1];
  std::vector<const char *> args {argv[0]};
  for (int i = 2; i < argc; i++)
    args.push_back (argv[i]);
  glGrib::Options opts;
  if (! opts.parse (args.size (), args.data ()))
    return 1;
  if (what == "ticks")
    return probeTicks (opts);
  if (what == "mapscale")
    return probeMapscale (opts);
  if (what == "labels")
    return probeLabels (opts);
  if (what == "grid")
    return probeGrid (opts);
  if (what == "offsets")
    return probeOffsets (opts);
  if (what == "gridlines")
    return probeGridLines (opts);
  if (what == "polar")
    return probePolar (opts);
  std::cerr << "Unknown case " << what << std::endl;
  return 1;
}
