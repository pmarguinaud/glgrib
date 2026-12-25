#include "glGrib/DBase.h"

#include <iostream>
#include <stdexcept>

// Write (or overwrite) PATH.db from PATH.dbf
int main (int argc, char * argv[])
{
  if (argc != 2)
    {
      std::cerr << "Usage: " << argv[0] << " PATH (PATH.dbf is converted to PATH.db, overwritten if it exists)" << std::endl;
      return 1;
    }

  glGrib::DBase d;

  try
    {
      d.convert2sqlite (argv[1], true);
    }
  catch (const std::exception & e)
    {
      std::cerr << argv[0] << ": " << e.what () << std::endl;
      return 1;
    }

  return 0;
}
