#pragma once

#include <string>
#include <vector>
#include <eccodes.h>
#include "glGrib/Handle.h"

namespace glGrib
{

// Size, modification time and inode of a file, to tell that it changed on disk
class FileStamp
{
public:
  FileStamp () {}
  explicit FileStamp (const std::string &);
  bool operator== (const FileStamp &) const;
  bool operator!= (const FileStamp & other) const { return ! (*this == other); }
private:
  bool ok = false;
  long long size = 0, sec = 0, nsec = 0, ino = 0, dev = 0;
};

class Container
{
public:
  // With keep, the container of the file is shared; if the file changed on disk since
  // it was read (FileStamp), its index is dropped (and built again if it was complete)
  static Container * create (const std::string &, bool = false);
  static void remove (Container *);
  static void clear ();
  explicit Container (const std::string & _file) : file (_file), stamp (_file) {}
  virtual ~Container () {}
  virtual HandlePtr getHandleByExt (const std::string &) = 0;
  virtual bool hasExt (const std::string &) const = 0;
  const std::string & getFile () const { return file; }
  virtual void buildIndex () = 0;
  // Messages of the file, by position (after buildIndex)
  virtual size_t size () const = 0;
  virtual const std::string & getExt (size_t) const = 0;
  // Extension of the message of this file to compare with the message ext of the file other
  // (diff) : ext itself if this file has it, else the first message equal to ext but for
  // the time keys (stepRange, dataDate, dataTime) and the rank, so that two forecasts can
  // be compared; "" if none (after buildIndex)
  virtual std::string diffExt (const Container & other, const std::string & ext) const;
  // Message for a file without any field (after buildIndex)
  virtual std::string noField () const { return "No field in " + file; }
  class _iterator 
  {
  public:
    virtual void incr () = 0;
    virtual const std::string & str () = 0;
    virtual bool isEqual (const _iterator *) const = 0;
    virtual ~_iterator () {}
    virtual bool last () const = 0;
  };
public:
  class iterator
  {
  public:
    iterator () {}
    explicit iterator (_iterator * _it) : it (_it) {}
    // It owns its _iterator : move-only
    iterator (const iterator &) = delete;
    iterator & operator= (const iterator &) = delete;
    iterator (iterator && other) : it (other.it)
    {
      other.it = nullptr;
    }
    iterator & operator= (iterator && other)
    {
      if (this != &other)
        {
          delete it;
          it = other.it;
          other.it = nullptr;
        }
      return *this;
    }
    iterator & operator++ ()
    {
      it->incr ();
      return *this;
    }
    virtual ~iterator ()
    {
      delete it;
    }
    const std::string & operator* ()
    {    
      return it->str ();
    }    
    bool operator!= (const iterator & rhs) const
    {    
      return ! operator== (rhs);
    }    
    bool operator== (const iterator & rhs) const
    {    
      // Both at end
      if ((it == nullptr) && (rhs.it == nullptr))
        return true;

      // At end or not
      if (rhs.it == nullptr)
        return it->last ();

      // At end ?
      if (it == nullptr)
        return rhs.it->last ();

      return it->isEqual (rhs.it);
    }    
  private:
    _iterator * it = nullptr;
  };
  virtual iterator begin () = 0;
  virtual iterator end () = 0;
private:
  // Forget the messages of the file
  virtual void reset () = 0;
  std::string file;
  FileStamp stamp;
};


}
