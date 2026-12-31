#include "glGrib/Container.h"
#include "glGrib/Buffer.h"
#include "glGrib/ContainerNetCDF.h"
#include "glGrib/Grok.h"
#include <eccodes.h>
#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <map>
#include <sys/stat.h>


extern "C"
{
#include "LFI/grok.h"
#include "LFI/type.h"
#include "LFI/args.h"
#include "LFI/fort.h"
extern void lfiouv_mt64_ (LFIOUV_ARGS_DECL);
extern void lfinfo_mt64_ (LFINFO_ARGS_DECL);
extern void lfilec_mt64_ (LFILEC_ARGS_DECL);
extern void lfifer_mt64_ (LFIFER_ARGS_DECL);
extern void lfipos_mt64_ (LFIPOS_ARGS_DECL);
extern void lficas_mt64_ (LFICAS_ARGS_DECL);
extern void lfierf_mt64_ (LFIERF_ARGS_DECL);
}

namespace 
{

class containerPlain : public glGrib::Container
{
public:
  containerPlain (const std::string & file) : glGrib::Container (file) {}
  virtual ~containerPlain () 
  {
    close ();
  }
  glGrib::HandlePtr getHandleByExt (const std::string &) override;
  size_t size () const override
  {
    return index.size ();
  }
  const std::string & getExt (size_t rank) const override
  {
    return index.at (rank).ext;
  }
  bool hasExt (const std::string & ext) const override
  {
    return std::any_of (index.cbegin (), index.cend (), 
                        [&ext](const index_elt_t & e) { return e.ext == ext; });
  }
  iterator begin () override
  {
    _iteratorPlain * it = new _iteratorPlain ();
    it->cont = this;
    this->buildIndex ();
    it->rank = 0;
    return iterator (it);
  }
  iterator end () override
  {
    return iterator ();
  }
  void open ()
  {
    fp = fopen (getFile ().c_str (), "r");
    if (fp == nullptr)
      throw std::runtime_error (std::string ("Could not open ") + 
                                getFile () + std::string (" for reading"));
  }
  void close ()
  {
    if (fp != nullptr)
      fclose (fp);
    fp = nullptr;
  }
  void buildIndex () override;
private:
  void reset () override
  {
    const bool rebuild = complete;
    index.clear ();
    offset = 0;
    complete = false;
    if (rebuild)
      buildIndex ();
  }
  codes_handle * searchHandleByExt (const std::string &);
  codes_handle * indexNext ();
  codes_handle * readAt (long);
  void finishIndex ();


  // Value of a key of the index in a message, read as the selectors compare it
  class keyval_t
  {
  public:
    int type = CODES_TYPE_UNDEFINED;
    bool str_ok = false, dbl_ok = false, lng_ok = false;
    std::string str;
    double dbl = 0.0;
    long lng = 0;
  };
  class index_elt_t
  {
  public:
    index_elt_t (const std::string & _ext, long _off) : ext (_ext), off (_off) {}
    std::string ext;
    long off = -1;
    // Values of the keys of the index defined in the message
    std::map<std::string,keyval_t> val;
  };
  typedef std::vector<index_elt_t> index_t;

  class _iteratorPlain : public _iterator
  {
  public:
    _iteratorPlain () 
    {
    }
    virtual ~_iteratorPlain ()
    {
    }
    void incr () override
    {
      rank++;
    }
    const std::string & str () override
    {
      return cont->index[rank].ext;
    }
    bool last () const override
    {
      return static_cast<size_t> (rank) == cont->index.size ();
    }
    bool isEqual (const _iterator * _other) const override
    {
      const _iteratorPlain * other = dynamic_cast<const _iteratorPlain *>(_other);

      // Do we operate on same container
      if (cont != other->cont)
        return false;

      return rank == other->rank;
    }
    containerPlain * cont = nullptr;
    int rank = 0;
  };

  friend class _iteratorPlain;
  // Keys of the extensions of the index, when they are defined; the pseudo-key rank=N
  // (position of the message in the file, from 1) is appended when two messages still collide
  std::vector<std::string> keys = {"discipline", "parameterCategory", "parameterNumber", 
                                   "level", "indicatorOfParameter", "indicatorOfTypeOfLevel",
                                   "table2Version", "typeOfLevel", "stepRange", "number",
                                   "dataDate", "dataTime"};
  // Other keys whose values are kept in the index for the selectors
  std::vector<std::string> selkeys = {"shortName", "paramId", "step"};
  bool indexed (const std::string & key) const
  {
    return (std::find (keys.begin (), keys.end (), key) != keys.end ())
        || (std::find (selkeys.begin (), selkeys.end (), key) != selkeys.end ());
  }
  FILE * fp = nullptr;
  // Messages of the file from its start, up to offset; complete when the end of the file
  // was reached. Selectors read the messages of the index at their offset, then index the
  // rest of the file while they search it
  index_t index;
  long offset = 0;
  bool complete = false;
};

}


namespace 
{

class containerFA : public glGrib::Container
{
public:
  containerFA (const std::string & file) : glGrib::Container (file) {}
  virtual ~containerFA () 
  {
    close ();
  }
  glGrib::HandlePtr getHandleByExt (const std::string &) override;
  size_t size () const override
  {
    return names.size ();
  }
  const std::string & getExt (size_t rank) const override
  {
    return names.at (rank);
  }
  bool hasExt (const std::string & ext) const override
  {
    return std::any_of (names.cbegin (), names.cend (), 
                        [&ext](const std::string & e) { return e == ext; });
  }
  iterator begin () override
  {
    _iteratorFA * it = new _iteratorFA ();
    it->cont = this;
    this->buildIndex ();
    return iterator (it);
  }
  iterator end () override
  {
    return iterator ();
  }
  void buildIndex () override;
private:
  void reset () override
  {
    const bool rebuild = names.size () != 0;
    names.clear ();
    if (rebuild)
      buildIndex ();
  }
  class _iteratorFA : public _iterator
  {
  public:
    void incr () override
    {
      rank++;
    }
    const std::string & str () override
    {
      return cont->names[rank];
    }
    bool last () const override
    {
      return static_cast<size_t> (rank) == cont->names.size (); 
    }
    bool isEqual (const _iterator * _other) const override
    {
      const _iteratorFA * other = dynamic_cast<const _iteratorFA *>(_other);

      // Do we operate on same container
      if (cont != other->cont)
        return false;

      return rank == other->rank;
    }
    containerFA * cont = nullptr;
    int rank = 0;
  };
  friend class _iteratorFA;
  std::vector<std::string> names;
  integer64 INUMER = 0;
  void * LFI= nullptr;
  lficom_t lficomm;
  void open ();
  void close ();
};

}


class container_cache_t : public std::map<std::string,glGrib::Container *>
{
public:
   void add (const std::string & file, glGrib::Container * cont)
   {
     insert (std::pair<std::string,glGrib::Container *>(file, cont));
   }
   glGrib::Container * get (const std::string & file)
   {
     auto it = find (file);
     if (it == end ())
       return nullptr;
     return it->second;
   }
};

namespace
{
container_cache_t contCache;
// Containers replaced in the cache because their file changed type : the windows of
// review and diff may still use them
std::vector<glGrib::Container *> contRetired;
}

namespace
{

enum class kind_t
{
  MISSING, PLAIN, FA, NETCDF
};

kind_t findKind (const std::string & file)
{
  switch (lfi_grok (file.c_str (), file.length ()))
    {
      case LFI_NONE:
        return kind_t::MISSING;
      case LFI_NETW:
      case LFI_PURE:
      case LFI_ALTM:
        return kind_t::FA;
      default:
        break;
    }
  return glGrib::isNetCDF (file) ? kind_t::NETCDF : kind_t::PLAIN;
}

kind_t getKind (const glGrib::Container * cont)
{
  if (dynamic_cast<const containerFA *> (cont) != nullptr)
    return kind_t::FA;
  return dynamic_cast<const containerPlain *> (cont) != nullptr ? kind_t::PLAIN : kind_t::NETCDF;
}

}

glGrib::FileStamp::FileStamp (const std::string & file)
{
  struct stat st;
  if (stat (file.c_str (), &st) != 0)
    return;
  ok = true;
  size = st.st_size;
  sec = st.st_mtim.tv_sec;
  nsec = st.st_mtim.tv_nsec;
  ino = st.st_ino;
  dev = st.st_dev;
}

bool glGrib::FileStamp::operator== (const FileStamp & other) const
{
  if (ok != other.ok)
    return false;
  if (! ok)
    return true;
  return (size == other.size) && (sec == other.sec) && (nsec == other.nsec) 
      && (ino == other.ino) && (dev == other.dev);
}


void glGrib::Container::remove (glGrib::Container * cont)
{
  // Containers of the cache, current or retired, are kept
  if ((contCache.get (cont->getFile ()) != cont) 
   && (std::find (contRetired.begin (), contRetired.end (), cont) == contRetired.end ()))
    delete cont;
}

glGrib::Container * glGrib::Container::create (const std::string & file, bool keep)
{
  glGrib::Container * cont = keep ? contCache.get (file) : nullptr;

  // The file changed on disk : one stat at each lookup, nothing read if it did not
  if (cont != nullptr)
    {
      const FileStamp stamp (file);
      if (stamp != cont->stamp)
        {
          // A GRIB file removed keeps its container, which reports the error
          const kind_t kind = findKind (file);
          if ((kind == kind_t::MISSING ? kind_t::PLAIN : kind) == getKind (cont))
            {
              cont->stamp = stamp;
              cont->reset ();
            }
          else
            {
              contRetired.push_back (cont);
              contCache.erase (file);
              cont = nullptr;
            }
        }
    }

  if (cont == nullptr)
    {
      switch (findKind (file))
        {
          case kind_t::MISSING:
            throw std::runtime_error (std::string ("Could not open ") + 
                                      file + std::string (" for reading"));
            break;
          case kind_t::PLAIN:
            cont = new containerPlain (file);
            break;
          case kind_t::FA:
            cont = new containerFA (file);
            break;
          case kind_t::NETCDF:
            cont = createContainerNetCDF (file);
            break;
        }
      if (keep)
        contCache.add (file, cont);
    }

  return cont;
}

namespace
{

// The terms of a GRIB extension (key="value",...) but the time keys and the rank
std::string withoutTime (const std::string & ext)
{
  std::string e;
  size_t i = 0;
  while (i <= ext.length ())
    {
      // The next comma outside quotes
      size_t j = i;
      bool quote = false;
      while ((j < ext.length ()) && (quote || (ext[j] != ',')))
        {
          if (ext[j] == '"')
            quote = ! quote;
          j++;
        }
      const std::string t = ext.substr (i, j - i);
      const std::string k = t.substr (0, t.find ('='));
      if ((k != "stepRange") && (k != "dataDate") && (k != "dataTime") && (k != "rank"))
        e += (e == "" ? "" : ",") + t;
      i = j + 1;
    }
  return e;
}

}

std::string glGrib::Container::diffExt (const glGrib::Container &, const std::string & ext) const
{
  if (hasExt (ext))
    return ext;
  const std::string e = withoutTime (ext);
  for (size_t rank = 0; rank < size (); rank++)
    if (withoutTime (getExt (rank)) == e)
      return getExt (rank);
  return "";
}

void glGrib::Container::clear ()
{
  for (auto & c : contCache)
    delete c.second;
  contCache.clear ();
  for (auto c : contRetired)
    delete c;
  contRetired.clear ();
}

// Read the message at the current position of fp and add it to the index; the caller
// deletes the handle
codes_handle * containerPlain::indexNext ()
{
  int err = 0;
  long off = ftell (fp);
  codes_handle * h = codes_handle_new_from_file (0, fp, PRODUCT_GRIB, &err);
  if (h == nullptr)
    return nullptr;
  index_elt_t elt ("", off);
  std::string & ext = elt.ext;
  for (const auto & k : keys)
    {
      size_t len = 256;
      char tmp[len];
      if (codes_is_defined (h, k.c_str ()))
        {
          if (ext != "")
            ext += ",";
          codes_get_string (h, k.c_str (), tmp, &len);
          ext += k + "=\"" + std::string (tmp) + "\"";
        }
    }
  // The values compared by matchKey
  auto addValue = [h, &elt] (const std::string & k)
  {
    if (! codes_is_defined (h, k.c_str ()))
      return;
    keyval_t & kv = elt.val[k];
    if (codes_get_native_type (h, k.c_str (), &kv.type) != 0)
      kv.type = CODES_TYPE_UNDEFINED;
    size_t slen = 0;
    if (codes_get_length (h, k.c_str (), &slen) == 0)
      {
        std::vector<char> str (slen + 1, '\0');
        kv.str_ok = codes_get_string (h, k.c_str (), str.data (), &slen) == 0;
        if (kv.str_ok)
          kv.str = std::string (str.data ());
      }
    if (kv.type == CODES_TYPE_DOUBLE)
      kv.dbl_ok = codes_get_double (h, k.c_str (), &kv.dbl) == 0;
    else if (kv.type != CODES_TYPE_STRING)
      kv.lng_ok = codes_get_long (h, k.c_str (), &kv.lng) == 0;
  };
  for (const auto & k : keys)
    addValue (k);
  for (const auto & k : selkeys)
    addValue (k);
  index.push_back (elt);
  offset = ftell (fp);
  return h;
}

// The end of the file was reached : messages with the same extension get their rank
void containerPlain::finishIndex ()
{
  complete = true;
  std::map<std::string,int> count;
  for (const auto & e : index)
    count[e.ext]++;
  for (size_t rank = 0; rank < index.size (); rank++)
    if (count[index[rank].ext] > 1)
      index[rank].ext += ",rank=" + std::to_string (rank + 1);
}

void containerPlain::buildIndex ()
{
  if (complete)
    return;

  this->open ();

  fseek (fp, offset, SEEK_SET);

  while (codes_handle * h = indexNext ())
    codes_handle_delete (h);

  this->close ();

  finishIndex ();
}

codes_handle * containerPlain::readAt (long off)
{
  int err = 0;
  this->open ();
  fseek (fp, off, SEEK_SET);
  codes_handle * h = codes_handle_new_from_file (0, fp, PRODUCT_GRIB, &err);
  this->close ();
  return h;
}

namespace
{

// Compare the value val0 of a selector with the value of a key of type type : 1 if equal,
// 0 if not, -1 if val0 is malformed. A value in double quotes, or a key of type string, is
// compared as a string; other values must be whole integers or numbers, by the type of the
// key. getStr, getDbl, getLng read the value of the key and return false on failure
template <typename S, typename D, typename L>
int matchValue (int type, std::string val0, S getStr, D getDbl, L getLng)
{
  const bool quoted = (val0.length () >= 2) && (val0.front () == '"') && (val0.back () == '"');

  if (quoted)
    val0 = val0.substr (1, val0.length () - 2);
  else if (val0 == "")
    return -1;

  if (quoted || (type == CODES_TYPE_STRING))
    {
      std::string str;
      if (! getStr (&str))
        return 0;
      return str == val0 ? 1 : 0;
    }

  size_t pos = 0;

  if (type == CODES_TYPE_DOUBLE)
    {
      double v0 = 0.0, v1 = 0.0;
      try
        {
          v0 = std::stod (val0, &pos);
        }
      catch (...)
        {
          return -1;
        }
      if (pos != val0.length ())
        return -1;
      if (! getDbl (&v1))
        return 0;
      return v0 == v1 ? 1 : 0;
    }

  long v0 = 0, v1 = 0;
  try
    {
      v0 = std::stol (val0, &pos);
    }
  catch (...)
    {
      return -1;
    }
  if (pos != val0.length ())
    return -1;
  if (! getLng (&v1))
    return 0;
  return v0 == v1 ? 1 : 0;
}

// Compare the value val0 of a selector with the value of key in h
int matchKey (codes_handle * h, const std::string & key, const std::string & val0)
{
  int type = CODES_TYPE_UNDEFINED;
  if (codes_get_native_type (h, key.c_str (), &type) != 0)
    type = CODES_TYPE_UNDEFINED;

  auto getStr = [h, &key] (std::string * str)
  {
    size_t len = 0;
    if (codes_get_length (h, key.c_str (), &len) != 0)
      return false;
    std::vector<char> tmp (len + 1, '\0');
    if (codes_get_string (h, key.c_str (), tmp.data (), &len) != 0)
      return false;
    *str = std::string (tmp.data ());
    return true;
  };
  auto getDbl = [h, &key] (double * v) { return codes_get_double (h, key.c_str (), v) == 0; };
  auto getLng = [h, &key] (long * v) { return codes_get_long (h, key.c_str (), v) == 0; };

  return matchValue (type, val0, getStr, getDbl, getLng);
}

const int UNDECIDED = 2;

// A value that matchKey compares without error, whatever the type of the key
bool safeValue (const std::string & val0)
{
  if ((val0.length () >= 2) && (val0.front () == '"') && (val0.back () == '"'))
    return true;
  if (val0 == "")
    return false;
  try
    {
      size_t pos1 = 0, pos2 = 0;
      std::stol (val0, &pos1);
      std::stod (val0, &pos2);
      return (pos1 == val0.length ()) && (pos2 == val0.length ());
    }
  catch (...)
    {
      return false;
    }
}

// Match a selector key1=val1,key2=val2,... with the message of position rank (from 1) :
// 1 if it complies, 0 if not, UNDECIDED if matchTerm cannot tell; throws on a malformed
// selector. The terms are taken in order and the first mismatch stops. matchTerm (key, val0)
// returns 1, 0, -1 (malformed value) or UNDECIDED. After an undecided term, the next terms
// may still reject the message, if the undecided term cannot throw (safeValue); an error
// is then undecided too, since the message may not reach it
template <typename T>
int matchSelector (const std::string & ext, long rank, T matchTerm)
{
  std::string e = ext;
  bool undecided = false;

  auto malformed = [&ext, &undecided] ()
  {
    if (! undecided)
      throw std::runtime_error (std::string ("Malformed GRIB selector ") + ext);
    return UNDECIDED;
  };

  while (e.length ())
    {
      size_t p = e.find_first_of (',');
      std::string m;

      if (p == std::string::npos)
        {
          m = e;
          e = "";
        }
      else
        {
          m = e.substr (0, p);
          e = e.substr (p+1);
        }

      p = m.find_first_of ('=');

      if (p == std::string::npos)
        return malformed ();

      // Key, value
      std::string key = m.substr (0, p), val0 = m.substr (p+1);

      if (key == "rank")
        {
          long r = 0;
          size_t pos = 0;
          try
            {
              r = std::stol (val0, &pos);
            }
          catch (...)
            {
              pos = std::string::npos;
            }
          if (pos != val0.length ())
            return malformed ();
          if (r != rank)
            return 0;
          continue;
        }

      int match = matchTerm (key, val0);
      if (match < 0)
        return malformed ();
      if (match == 0)
        return 0;
      if (match == UNDECIDED)
        {
          if (! safeValue (val0))
            return UNDECIDED;
          undecided = true;
        }
    }

  return undecided ? UNDECIDED : 1;
}

// Match a selector with the message h of position rank
int matchHandle (const std::string & ext, long rank, codes_handle * h)
{
  return matchSelector (ext, rank, [h] (const std::string & key, const std::string & val0) 
  {
    if (! codes_is_defined (h, key.c_str ()))
      return 0;
    return matchKey (h, key, val0);
  });
}

}

codes_handle * containerPlain::searchHandleByExt (const std::string & ext)
{
  // Messages of the index : read the message at its offset when the keys of the index
  // do not reject it
  for (size_t i = 0; i < index.size (); i++)
    {
      const index_elt_t & elt = index[i];
      const long rank = i + 1;

      int match = matchSelector (ext, rank, [&] (const std::string & key, const std::string & val0) 
      {
        // A key outside the index : the message must be read
        if (! indexed (key))
          return UNDECIDED;
        auto it = elt.val.find (key);
        if (it == elt.val.end ())
          return 0;
        const keyval_t & kv = it->second;
        auto getStr = [&kv] (std::string * v) { *v = kv.str; return kv.str_ok; };
        auto getDbl = [&kv] (double * v) { *v = kv.dbl; return kv.dbl_ok; };
        auto getLng = [&kv] (long * v) { *v = kv.lng; return kv.lng_ok; };
        return matchValue (kv.type, val0, getStr, getDbl, getLng);
      });

      if (match == 0)
        continue;

      codes_handle * h = readAt (elt.off);

      if (h == nullptr)
        continue;

      if (match == UNDECIDED)
        {
          try
            {
              match = matchHandle (ext, rank, h);
            }
          catch (...)
            {
              codes_handle_delete (h);
              throw;
            }
        }

      if (match == 1)
        return h;

      codes_handle_delete (h);
    }

  if (complete)
    return nullptr;

  // The rest of the file, indexed while it is searched
  codes_handle * h = nullptr;

  this->open ();

  fseek (fp, offset, SEEK_SET);

  while ((h = indexNext ()))
    {
      int match = 0;
      try
        {
          match = matchHandle (ext, index.size (), h);
        }
      catch (...)
        {
          codes_handle_delete (h);
          this->close ();
          throw;
        }
      if (match == 1)
        break;
      codes_handle_delete (h);
      h = nullptr;
    }

  this->close ();

  if (h == nullptr)
    finishIndex ();

  return h;
}

glGrib::HandlePtr containerPlain::getHandleByExt (const std::string & ext)
{
  codes_handle * h = nullptr;

  // Read the first message of the complete index with this extension at its offset
  if (complete)
    for (const auto & e : index)
      if (e.ext == ext)
        {
          h = readAt (e.off);
          break;
        }

  if (h == nullptr)
    h = searchHandleByExt (ext);

  if (h == nullptr)
    throw std::runtime_error (std::string ("No match for ") + ext + std::string (" in file ") + getFile ());
 
  return std::make_shared<glGrib::Handle> (h);
}

void containerFA::open () 
{
  LFI = &lficomm;
  memcpy (lficomm.cmagic, "LFI_FORT", 8);
  lficomm.lfihl = nullptr;

  integer64 IREP, INIMES = 0, INBARP = 0, INBARI = 0;
  // Errors are returned in IREP, they do not abort the process
  logical LLNOMM = fort_TRUE, LLERFA = fort_FALSE, LLIMST = fort_FALSE;
  character * CLNOMF = (character*)getFile ().c_str (), * CLSTTO = (character*)"OLD";
  character_len CLNOMF_len = getFile ().length (), CLSTTO_len = 3;
  INUMER = 77;
  lfiouv_mt64_ (LFI, &IREP, &INUMER, &LLNOMM, CLNOMF, CLSTTO, &LLERFA, &LLIMST, 
      	  &INIMES, &INBARP, &INBARI, CLNOMF_len, CLSTTO_len);
  if (IREP != 0)
    {
      // The unit is not open : do not close it
      LFI = nullptr;
      INUMER = 0;
      throw std::runtime_error (std::string ("Error opening file ") + getFile ());
    }

}
void containerFA::close ()
{
  if (INUMER == 0)
    return;
  integer64 IREP;
  character * CLSTTC = (character*)"KEEP"; 
  character_len CLSTTC_len = 4;
  lfifer_mt64_ (LFI, &IREP, &INUMER, CLSTTC, CLSTTC_len);
  LFI = nullptr;
  INUMER = 0;
}

void containerFA::buildIndex ()
{
  if (names.size () != 0)
    return;

  logical LLAVAN = fort_TRUE;
  integer64 IREP, ILONG, IPOSEX;

  this->open ();

  lfipos_mt64_ (LFI, &IREP, &INUMER);
  std::vector<std::string> nn;
  
  while (1)
    {
      std::string clnoma (17, '\0');
      lficas_mt64_ (LFI, &IREP, &INUMER, (character*)clnoma.c_str (), 
    		    &ILONG, &IPOSEX, &LLAVAN, clnoma.length ());
      if (ILONG == 0)
        break;
      nn.push_back (clnoma);
    } 

  logical LLERFA = fort_FALSE;
  lfierf_mt64_ (LFI, &IREP, &INUMER, &LLERFA);

  for (const auto & n : nn)
    {
      character * CLNOMA = (character*)n.c_str ();
      character_len CLNOMA_len = n.length ();
      integer64 ILONGD = 3;
      integer64 ITAB[3] = {0, 0, 0};
      lfilec_mt64_ (LFI, &IREP, &INUMER, CLNOMA, ITAB, &ILONGD, CLNOMA_len);
      // Grid-point GRIB2 : 100 and above, 120 (second order ...), 140 (CCSDS) in the files of FALFILFA
      if ((ITAB[0] >= 100) && (ITAB[0] < 200) && (ITAB[1] == 0))
        names.push_back (n);
    }

  this->close ();
}

glGrib::HandlePtr containerFA::getHandleByExt (const std::string & ext)
{
  codes_handle * h = nullptr;

  if (ext == "")
    throw std::runtime_error (std::string ("An article is needed to read the FA file ") 
                            + getFile () + " : " + getFile () + "%ARTICLE");

  character * CLNOMA = (character*)ext.c_str ();
  character_len CLNOMA_len = ext.length ();

  integer64 IREP = 0, ILONG = 0, IPOSEX = 0;


  this->open ();

  lfinfo_mt64_ (LFI, &IREP, &INUMER, CLNOMA, &ILONG, &IPOSEX, CLNOMA_len);

  // lfinfo gives ILONG = 0 for an article that does not exist
  if ((IREP != 0) || (ILONG <= 3))
    {
      this->close ();
      throw std::runtime_error (std::string ("File ") + getFile () + 
		                std::string (" does not contain ") + ext);
    }

  glGrib::Buffer<integer64> ITAB (ILONG);

  lfilec_mt64_ (LFI, &IREP, &INUMER, CLNOMA, &ITAB[0], &ILONG, CLNOMA_len);

  this->close ();

  if (IREP != 0)
    throw std::runtime_error (std::string ("Reading ") + ext + 
		    std::string (" in ") + getFile () + std::string (" failed"));

  h = codes_handle_new_from_message_copy (0, &ITAB[3], 8 * (ILONG - 3));

  if (h == nullptr)
    throw std::runtime_error (std::string ("Article ") + ext + std::string (" of file ") + getFile () +
                              std::string (" does not contain a GRIB message"));
 
  return std::make_shared<glGrib::Handle> (h);
}
