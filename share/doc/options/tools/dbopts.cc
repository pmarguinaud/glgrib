#include "glGrib/Options.h"
#include <iostream>
// Parse option strings (one per line) as field options
int main ()
{
  std::string line; int n = 0, bad = 0;
  while (std::getline (std::cin, line))
    {
      glGrib::OptionsField f;
      n++;
      if (! f.parse (line.c_str ()))
        { bad++; std::cerr << "  in : " << line << std::endl; }
    }
  std::cerr << n << " strings, " << bad << " failed" << std::endl;
}
