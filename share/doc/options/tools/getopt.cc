#include "glGrib/Options.h"
#include <iostream>
#include <cstring>
#include <chrono>
using namespace glGrib;
// usage: t name1,name2 -- options...
int main (int argc, const char * argv[])
{
  std::string names = argv[1];
  Options opts;
  const char * av[argc];
  av[0] = "t";
  for (int i = 2; i < argc; i++) av[i-1] = argv[i];
  bool ok = opts.parse (argc-1, av);
  std::cout << "parse=" << ok << std::endl;
  OptionsParser p; opts.traverse ("", &p);
  size_t pos = 0;
  while (names.size ())
    {
      pos = names.find (',');
      std::string n = names.substr (0, pos);
      std::vector<std::string> v;
      p.getValue (&v, n, true);
      for (auto & s : v) std::cout << "[" << s << "]";
      std::cout << std::endl;
      if (pos == std::string::npos) break;
      names = names.substr (pos + 1);
    }
  return 0;
}
