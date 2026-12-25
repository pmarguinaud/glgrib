#include "glGrib/DBase.h"
#include "glGrib/SQLite.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <fstream>

namespace glGrib
{

namespace
{
// Remove leading and trailing spaces and NUL bytes
std::string trim (const std::string & str)
{
  auto blank = [] (char c) { return (c == ' ') || (c == '\0'); };
  int i = 0, j = static_cast<int> (str.length ()) - 1;
  while ((i <= j) && blank (str[i]))
    i++;
  while ((j >= i) && blank (str[j]))
    j--;
  return str.substr (i, j - i + 1);
}
}

bool DBase::open (const std::string & p)
{
  path = p;
  fh.open (path + ".dbf", std::ios::in | std::ifstream::binary);
  if (! fh)
    return false;
  header.read (fh);

  // Field descriptors, 32 bytes each, up to the terminator 0x0D
  fields.clear ();
  map.clear ();
  while (1)
    {
      uint8_t buf[32];
      _read (buf, 1, fh);
      if (buf[0] == 0x0D)
        break;
      if (32 * (fields.size () + 2) >= header.length)
        throw std::runtime_error ("No field descriptor terminator in " + path + ".dbf");
      _read (&buf[1], 31, fh);
      field_t f;
      f.read (buf);
      map.add (trim (f.name), fields.size ());
      fields.push_back (f);
    }

  size_t len = 1;
  for (const auto & f : fields)
    len += f.length;
  if (len != header.record_length)
    throw std::runtime_error ("Record length does not match the fields in " + path + ".dbf");

  fh.seekg (header.length);

  count = 0;
  if (header.count == 0)
    fh.close ();

  return true;
}

bool DBase::read (record_t * record)
{
  record->clear ();

  if (! fh.is_open ())
    return false;

  count++;

  record->map = &map;

  std::vector<char> tmp (header.record_length);
  _read (tmp.data (), header.record_length, fh);

  // Deletion flag, then the fields
  record->deleted = tmp[0] == '*';
  const char * ptr = &tmp[1];
  for (size_t i = 0; i < fields.size (); i++)
    {
      std::string str (ptr, fields[i].length);
      record->push_back (trim (str));
      ptr += fields[i].length;
    }
  
  if (static_cast<uint32_t> (count) == header.count)
    {
      fh.close ();
      count = 0;
    }

  return true;
}

void DBase::convert2sqlite (const std::string & path, bool overwrite)
{
  std::string db_path = path + ".db";

  struct stat sta;
  if (stat (db_path.c_str (), &sta) == 0)
    {
      if (! overwrite)
        return;
      if (unlink (db_path.c_str ()) != 0)
        throw std::runtime_error ("Cannot remove " + db_path);
    }

  if (! open (path))
    throw std::runtime_error ("Cannot open " + path + ".dbf");

  if (fields.size () == 0)
    throw std::runtime_error ("No field in " + path + ".dbf");

  try
    {
      SQLite db (db_path, true);
      std::string sql;
      record_t record;

      // Numbers are REAL (an empty number is NULL), anything else TEXT; rowid is the record number + 1,
      // that is the shape number + 1; deleted records are not stored
      sql = "CREATE TABLE dbase (";
      for (size_t i = 0; i < fields.size (); i++)
        {
          sql += std::string ("\"") + trim (fields[i].name) + "\" " + (fields[i].isNumeric () ? "REAL" : "TEXT");
          if (i != fields.size () - 1)
            sql += ", ";
        }
      sql += ")";

      db.execute (sql);

      db.execute ("BEGIN");

      sql = "INSERT INTO dbase (rowid";
      for (size_t i = 0; i < fields.size (); i++)
        sql += std::string (", \"") + trim (fields[i].name) + "\"";
      sql += ") VALUES (?";
      for (size_t i = 0; i < fields.size (); i++)
        sql += fields[i].isNumeric () ? ", NULLIF (?, '')" : ", ?";
      sql += ")";

      SQLite::stmt st = db.prepare (sql);

      int rowid = 0;
      while (read (&record))
        {
          rowid++;
          if (record.deleted)
            continue;
          st.bind (0, &rowid);
          for (size_t i = 0; i < fields.size (); i++)
            st.bind (i + 1, &record[i]);
          st.execute ();
          st.reset ();
        }

      db.execute ("COMMIT");
    }
  catch (...)
    {
      close ();
      unlink (db_path.c_str ());
      throw;
    }

  close ();

}

}
