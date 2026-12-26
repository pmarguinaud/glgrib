#pragma once

#include <map>
#include <cstdint>
#include <fstream>
#include <vector>
#include <string>
#include <stdexcept>

namespace glGrib
{

class SQLite;

// Reader of the attribute table (.dbf) of a shapefile; integers of the
// header are little-endian whatever the host
class DBase
{
private:
  static void _read (void * ptr, int n, std::ifstream & fh)
  {
    if (! fh.read (reinterpret_cast<char*> (ptr), n))
      throw std::runtime_error (std::string ("Cannot read data from dbase file"));
  }
  static uint32_t le (const uint8_t * p, int n)
  {
    uint32_t v = 0;
    for (int i = n - 1; i >= 0; i--)
      v = (v << 8) | p[i];
    return v;
  }

public:
  
  class header_t
  { 
  public:
  
     uint8_t   version;        /* 03 for dbIII and 83 for dbIII w/memo file */
     uint8_t   l_update[3];    /* yymmdd for last update*/
     uint32_t  count;          
     uint16_t  length;         
     uint16_t  record_length;  
  
     void read (std::ifstream & fh)
     {
       uint8_t buf[32];
       _read (buf, 32, fh);
       version       = buf[0];
       l_update[0]   = buf[1]; l_update[1] = buf[2]; l_update[2] = buf[3];
       count         = le (&buf[4], 4);
       length        = le (&buf[8], 2);
       record_length = le (&buf[10], 2);
     }
  };
  
  class field_t
  {
  public:
     char      name[12];       /* NUL terminated */
     uint8_t   type;           /* C, N, F, L, D, ... */
     uint8_t   length;                                    
     uint8_t   dec_point;                                
    
     // buf : the 32 bytes of the descriptor
     void read (const uint8_t * buf)
     {
       for (int i = 0; i < 11; i++)
         name[i] = buf[i];
       name[11] = '\0';
       type      = buf[11];
       length    = buf[16];
       dec_point = buf[17];
     }
     bool isNumeric () const
     {
       return (type == 'N') || (type == 'F');
     }
  };

  class map_t : public std::map<std::string,int>
  {
  public:
    void add (const std::string & name, int i)
    {
      insert (std::pair<std::string,int>(name, i));
    }
  };

  class record_t : public std::vector<std::string>
  {
  public:
    const std::string & get (const std::string & key)
    {
      return (*this)[map->at (key)];
    }
    bool deleted = false;
  private:
    map_t * map = nullptr;
    friend class DBase;
  };

  // Read path.dbf into table dbase of db (an in-memory database, nothing is written to disk)
  void toSQLite (const std::string &, SQLite &);

  bool open (const std::string &);

  bool read (record_t *);

  ~DBase ()
  {
  }

  void close ()
  {
    if (fh)
      fh.close ();
    count = 0;
  }

  header_t header;
  std::vector<field_t> fields;

  bool opened () const 
  {
    return fh.is_open ();
  }

private:
  map_t map;
  std::ifstream fh;
  std::string path;
  int count = 0;
};
 

}
