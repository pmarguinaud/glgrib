// Check tool : read PATH.dbf with glGrib::DBase into an in-memory table, as ShapeLib::read does
// with a selector, and copy that table to OUT (a new file) for inspection with sqlite3
#include "glGrib/DBase.h"
#include "glGrib/SQLite.h"

#include <iostream>
#include <stdexcept>

int main (int argc, char * argv[])
{
  if (argc != 3)
    {
      std::cerr << "Usage: " << argv[0] << " PATH OUT" << std::endl;
      return 1;
    }

  try
    {
      glGrib::SQLite db (":memory:", true);
      glGrib::DBase d;
      d.toSQLite (argv[1], db);
      db.execute (std::string ("VACUUM INTO '") + argv[2] + "'");
    }
  catch (const std::exception & e)
    {
      std::cerr << argv[0] << ": " << e.what () << std::endl;
      return 1;
    }

  return 0;
}
