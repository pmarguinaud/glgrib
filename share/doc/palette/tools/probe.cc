// Probe of glGrib::Palette: builds palettes from options and prints the
// colours that the CPU (getColor, getColorIndex) and the shaders (rgba_
// table, lookup of enlight.h) give to some values.
// Usage : probe CASE ; see tools/run.sh

#include <sstream>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <set>
#include <list>
#include <memory>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <cmath>
#include <thread>
#include <mutex>
#include <atomic>
#include <type_traits>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
// The tables of the palette are private
#define private public
#include "glGrib/Palette.h"
#include "glGrib/Batch.h"
#undef private
#include "glGrib/Backend.h"

#include <iostream>
#include <iomanip>
#include <cmath>
#include <string>
#include <vector>

namespace
{

std::string hexa (const glGrib::OptionColor & c)
{
  char tmp[16];
  snprintf (tmp, sizeof (tmp), "#%2.2x%2.2x%2.2x%2.2x", c.r, c.g, c.b, c.a);
  return tmp;
}

std::string hexa (const glm::vec4 & v)
{
  return hexa (glGrib::OptionColor (std::lround (255 * v[0]), std::lround (255 * v[1]),
                                    std::lround (255 * v[2]), std::lround (255 * v[3])));
}

// Index of the colour taken by the shaders (paletteIndex of palette.h)
int shaderIndex (const glGrib::Palette & p, float val)
{
  int n = p.size ();
  if (p.getMax () <= p.getMin ())
    return n / 2;
  float x = (val - p.getMin ()) / (p.getMax () - p.getMin ());
  return std::max (1, std::min (1 + int (std::floor ((n - 1) * x)), n - 1));
}

glGrib::OptionsPalette parse (const std::vector<std::string> & args)
{
  glGrib::OptionsField opts;
  std::vector<const char *> argv {"probe"};
  for (const auto & a : args)
    argv.push_back (a.c_str ());
  glGrib::OptionsParser p;
  opts.traverse ("", &p);
  if (! p.parse (argv.size (), argv.data ()))
    throw std::runtime_error ("bad options");
  return opts.palette;
}

void show (const std::string & title, const std::vector<std::string> & args,
           float fmin, float fmax, const std::vector<float> & vals)
{
  std::cout << "== " << title << std::endl << "   options :";
  for (const auto & a : args)
    std::cout << " " << a;
  std::cout << std::endl << "   field range : " << fmin << " .. " << fmax << std::endl;
  try
    {
      glGrib::Palette p (parse (args), fmin, fmax);
      std::cout << "   palette range : " << p.getMin () << " .. " << p.getMax ()
                << ", " << p.size () << " entries" << std::endl;
      for (float v : vals)
        {
          int ks = p.fixed () ? p.getColorIndex (v) : shaderIndex (p, v);
          std::cout << "   " << std::setw (10) << v
                    << "   getColor " << hexa (p.getColor (v))
                    << " (index " << std::setw (3) << p.getColorIndex (v) << ")"
                    << "   shader " << hexa (p.rgba[ks]) << " (index " << std::setw (3) << ks << ")"
                    << std::endl;
        }
    }
  catch (const std::exception & e)
    {
      std::cout << "   exception : " << e.what () << std::endl;
    }
}

}

int main (int argc, const char * argv[])
{
  std::string which = argc > 1 ? argv[1] : "all";

  glGrib::Options opts;
  opts.render.width = 64;
  opts.render.height = 64;
  opts.render.backend = "egl";
  glGrib::glStart (opts.render);
  glGrib::Batch batch (opts);
  auto ctx = batch.getContext ();

  auto want = [&] (const char * name) { return (which == "all") || (which == name); };

  if (want ("cold_hot"))
    show ("cold_hot on a symmetric range: white should be at 0", {"--palette.name", "cold_hot"},
          -10.0f, 10.0f, {-10, -6.67, -3.33, 0, 3.33, 6.67, 10});

  // Decision P4 : cold_hot_temp and cloud are no longer palette names
  if (want ("cold_hot_temp"))
    show ("cold_hot_temp: removed, the name is rejected", {"--palette.name", "cold_hot_temp"},
          270.0f, 290.0f, {270, 280, 283.15, 290});

  if (want ("cloud"))
    show ("cloud: removed, the name is rejected", {"--palette.name", "cloud"},
          0.0f, 1.0f, {0, 0.25, 0.5, 1});

  // Decision P4 : whole tables of default, cold_hot and cloud_auto (glGrib.db
  // rows since P4, built in before), to compare before and after
  if (which == "tables")
    for (const char * name : {"default", "cold_hot", "cloud_auto"})
      for (const char * ncolors : {"256", "5"})
        for (bool rev : {false, true})
          {
            std::vector<std::string> args = {"--palette.name", name, "--palette.ncolors", ncolors};
            if (rev)
              args.push_back ("--palette.reverse.on");
            glGrib::Palette p (parse (args), 270.0f, 290.0f);
            std::cout << name << " ncolors " << ncolors << (rev ? " reverse" : "")
                      << " range " << p.getMin () << " " << p.getMax () << " size " << p.size ()
                      << " missing " << hexa (p.rgba_mis) << std::endl;
            for (size_t k = 0; k < p.rgba.size (); k++)
              std::cout << "  " << k << " " << hexa (p.rgba[k]) << std::endl;
            for (float v : {269.0f, 270.0f, 275.0f, 280.0f, 285.0f, 290.0f, 291.0f})
              std::cout << "  getColor " << v << " " << hexa (p.getColor (v)) << std::endl;
          }

  if (want ("gradient"))
    show ("gradient black -> white: the top colour should be reached at the max",
          {"--palette.colors", "black", "white", "--palette.values", "0", "100"},
          0.0f, 100.0f, {0, 50, 98, 99, 100});

  if (want ("discrete"))
    show ("discrete palette, user min below the first threshold",
          {"--palette.colors", "red", "green", "blue", "--palette.values", "10", "20", "30", "40", "--palette.min", "0"},
          0.0f, 40.0f, {0, 5, 15, 25, 35});

  if (want ("discrete_more_values"))
    show ("discrete palette, more thresholds than colours + 1",
          {"--palette.colors", "red", "green", "--palette.values", "10", "20", "30", "40", "50"},
          10.0f, 50.0f, {15, 25, 35, 45});

  if (want ("fixed_no_values"))
    show ("fixed palette without values",
          {"--palette.colors", "red", "green", "--palette.fixed.on"},
          0.0f, 1.0f, {0.5});

  if (want ("fixed_more_values"))
    show ("fixed palette, more thresholds than colours + 1",
          {"--palette.colors", "red", "green", "--palette.values", "10", "20", "30", "40", "--palette.fixed.on"},
          10.0f, 40.0f, {15, 25, 35});

  if (want ("ncolors"))
    for (const char * n : {"3", "2", "1"})
      show (std::string ("ncolors ") + n, {"--palette.name", "jet", "--palette.ncolors", n},
            0.0f, 1.0f, {0, 0.5, 1});

  if (want ("rainbow"))
    show ("rainbow red -> blue, 6 thresholds: 5 classes expected",
          {"--palette.colors", "red", "blue", "--palette.values", "0", "1", "2", "3", "4", "5", "--palette.rainbow.on"},
          0.0f, 5.0f, {0.5, 1.5, 2.5, 3.5, 4.5});

  if (want ("rainbow2"))
    show ("rainbow red -> blue, 2 thresholds",
          {"--palette.colors", "red", "blue", "--palette.values", "0", "1", "--palette.rainbow.on"},
          0.0f, 1.0f, {0, 0.5, 1});

  if (want ("short"))
    show ("blue_red_5 (5 colours in glGrib.db): 5 classes expected",
          {"--palette.name", "blue_red_5"},
          0.0f, 5.0f, {0.5, 1, 1.25, 1.5, 2.5, 3.5, 4.5});

  if (want ("generate"))
    show ("generate.levels 5 with 2 colours, without rainbow.on",
          {"--palette.colors", "red", "blue", "--palette.values", "0", "10", "--palette.generate.on", "--palette.generate.levels", "5"},
          0.0f, 10.0f, {5});

  if (want ("reverse"))
    {
      show ("jet", {"--palette.name", "jet"}, 0.0f, 1.0f, {0, 1});
      show ("jet reversed", {"--palette.name", "jet", "--palette.reverse.on"}, 0.0f, 1.0f, {0, 1});
    }

  if (want ("p9"))
    {
      show ("blue_red_5 : classes", {"--palette.name", "blue_red_5"}, 0.0f, 5.0f, {0.5, 1.5, 2.5, 3.5, 4.5});
      show ("blue_red_5 : gradient", {"--palette.name", "blue_red_5", "--palette.gradient.on"}, 0.0f, 5.0f, {1.5});
      show ("blue_red_5 : classes, user values", {"--palette.name", "blue_red_5", "--palette.values",
            "0", "1", "2", "4", "8", "16"}, 0.0f, 16.0f, {3, 10});
      show ("red to transparent : premultiplied", {"--palette.colors", "#ff0000ff", "#00000000",
            "--palette.values", "0", "1"}, 0.0f, 1.0f, {0.5});
    }

  if (want ("thin"))
    show ("classes narrower than an entry: 0.0015 is green",
          {"--palette.colors", "red", "green", "blue", "--palette.values", "0", "0.001", "0.002", "1"},
          0.0f, 1.0f, {0.0005, 0.0015, 0.5});

  if (want ("options"))
    {
      // The options given back (snapshots, preferences) are those given
      glGrib::OptionsPalette o = parse ({"--palette.colors", "red", "green", "blue", "--palette.reverse.on",
                                         "--palette.rainbow.on", "--palette.values", "0", "1", "2", "3", "4"});
      glGrib::Palette p (o, 0.0f, 4.0f);
      const auto & g = p.getOptions ();
      std::cout << "== options given back" << std::endl;
      std::cout << "   colours " << hexa (g.colors.front ()) << " " << g.colors.size ()
                << ", values " << g.values.size () << std::endl;
    }

  if (want ("roundtrunc"))
    show ("jet: index of getColor (CPU: contours, isofill) and of the shader (raster)",
          {"--palette.name", "jet", "--palette.ncolors", "6"},
          0.0f, 1.0f, {0.05, 0.15, 0.3, 0.45, 0.6, 0.7, 0.9});

  if (want ("equal"))
    {
      glGrib::Palette p1 (parse ({"--palette.name", "jet"}), 0.0f, 1.0f);
      glGrib::Palette p2 (parse ({"--palette.name", "jet", "--palette.scale", "100", "--palette.offset", "5"}), 0.0f, 1.0f);
      glGrib::Palette p3 (parse ({"--palette.colors", "red", "green", "blue", "--palette.values", "0", "1", "2", "10", "--palette.fixed.on"}), 0.0f, 10.0f);
      glGrib::Palette p4 (parse ({"--palette.colors", "red", "green", "blue", "--palette.values", "0", "5", "8", "10", "--palette.fixed.on"}), 0.0f, 10.0f);
      glGrib::Palette p5 (parse ({"--palette.colors", "red", "green", "blue", "--palette.values", "0", "5", "8", "10", "--palette.fixed.on", "--palette.linear.on"}), 0.0f, 10.0f);
      std::cout << "== Palette::operator== (the colour bar is rebuilt only when it is false)" << std::endl;
      std::cout << "   jet == jet with scale 100 and offset 5 : " << (p1 == p2) << std::endl;
      std::cout << "   fixed 0 1 2 10 == fixed 0 5 8 10       : " << (p3 == p4) << std::endl;
      std::cout << "   fixed 0 5 8 10 == same with linear.on  : " << (p4 == p5) << std::endl;
    }

  return 0;
}
