#include "glGrib/Options.h"
#include <iostream>
#include <fstream>
#include <vector>
// Parse each command line of the tests; print the failures
int main (int argc, char * argv[])
{
  std::ifstream in (argv[1]);
  std::string line;
  int n = 0, nfail = 0;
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
      n++;
      std::cerr << w[0] << " : ";
      if (! opts.parse (av.size (), av.data ()))
        {
          nfail++;
        }
      else
        std::cerr << "OK" << std::endl;
    }
  std::cerr << n << " command lines, " << nfail << " failed" << std::endl;
}
