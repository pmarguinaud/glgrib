// Build the palettes of the tests of runtest.pl and of the preferences of
// glGrib.db, without OpenGL; print those that are rejected.
// Usage : palettes TESTS < PREFERENCES
// TESTS : output of share/doc/options/tools/dumptests.pl
// PREFERENCES : options of glGrib.db, one line each

#include "glGrib/Options.h"
#include "glGrib/Palette.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <string>

namespace
{

int n = 0, nfail = 0;

void build (const std::string & where, const glGrib::OptionsPalette & opts)
{
  n++;
  try
    {
      glGrib::Palette p (opts, 0.0f, 1.0f);
    }
  catch (const std::exception & e)
    {
      nfail++;
      std::cout << where << " : " << e.what () << std::endl;
    }
}

}

int main (int argc, char * argv[])
{
  std::ifstream in (argv[1]);
  std::string line;

  while (std::getline (in, line))
    {
      std::vector<std::string> w;
      size_t pos;
      while ((pos = line.find ('\x01')) != std::string::npos)
        {
          w.push_back (line.substr (0, pos));
          line = line.substr (pos + 1);
        }
      w.push_back (line);
      if ((w.size () < 2) || (w[1].substr (0, 2) != "--"))
        continue;
      std::vector<const char *> av = {"glgrib"};
      for (size_t i = 1; i < w.size (); i++)
        av.push_back (w[i].c_str ());
      glGrib::Options opts;
      if (! opts.parse (av.size (), av.data ()))
        continue;
      for (size_t i = 0; i < opts.field.size (); i++)
        if (opts.field[i].path.size () > 0)
          build (w[0] + " field[" + std::to_string (i) + "]", opts.field[i].palette);
    }

  while (std::getline (std::cin, line))
    {
      glGrib::OptionsField opts;
      glGrib::OptionsParser p;
      opts.traverse ("", &p);
      std::vector<std::string> w;
      std::string l = line;
      while (true)
        {
          std::string t = glGrib::OptionsUtil::nextToken (&l);
          if (t == "")
            break;
          w.push_back (t);
        }
      std::vector<const char *> av = {"glgrib"};
      for (const auto & s : w)
        av.push_back (s.c_str ());
      if (! p.parse (av.size (), av.data ()))
        continue;
      build ("glGrib.db " + line.substr (0, 60), opts.palette);
    }

  std::cout << n << " palettes, " << nfail << " rejected" << std::endl;
  return nfail;
}
