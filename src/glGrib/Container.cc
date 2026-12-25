#include "glGrib/Container.h"
#include "glGrib/Buffer.h"
#include <eccodes.h>
#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <map>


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
  codes_handle * getHandleByExt (const std::string &) override;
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
  codes_handle * searchHandleByExt (const std::string &);


  class index_elt_t
  {
  public:
    index_elt_t (const std::string & _ext, long _off) : ext (_ext), off (_off) {}
    std::string ext;
    long off = -1;
  };
  class index_t : public std::vector<index_elt_t>
  {
  public:
    void add (const std::string & ext, long offset)
    {
      push_back (index_elt_t (ext, offset));
    }
  };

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
  FILE * fp = nullptr;
  index_t index;
  long offset = 0;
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
  codes_handle * getHandleByExt (const std::string &) override;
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
}


void glGrib::Container::remove (glGrib::Container * cont)
{
  if (contCache.get (cont->getFile ()) == nullptr)
    delete cont;
}

glGrib::Container * glGrib::Container::create (const std::string & file, bool keep)
{
  glGrib::Container * cont = keep ? contCache.get (file) : nullptr;

  if (cont == nullptr)
    {
      lfi_grok_t type = lfi_grok (file.c_str (), file.length ());
      switch (type)
        {
          case LFI_NONE:
            throw std::runtime_error (std::string ("Could not open ") + 
                                      file + std::string (" for reading"));
            break;
          case LFI_UNKN:
            cont = new containerPlain (file);
            break;
          case LFI_NETW:
          case LFI_PURE:
          case LFI_ALTM:
            cont = new containerFA (file);
            break;
        }
      if (keep)
        contCache.add (file, cont);
    }

  return cont;
}

void glGrib::Container::clear ()
{
  for (auto & c : contCache)
    delete c.second;
  contCache.clear ();
}

void containerPlain::buildIndex ()
{
  if (index.size () > 0)
    return;

  int err = 0;
  
  this->open ();

  fseek (fp, offset, SEEK_SET);

  while (1)
    {
      long off = ftell (fp);
      codes_handle * h = codes_handle_new_from_file (0, fp, PRODUCT_GRIB, &err);
      if (h == nullptr)
        break;
      std::string ext;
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
      index.add (ext, off);
      codes_handle_delete (h);
      h = nullptr;
    }

  offset = ftell (fp);

  this->close ();

  // Messages with the same extension get their rank
  std::map<std::string,int> count;
  for (const auto & e : index)
    count[e.ext]++;
  for (size_t rank = 0; rank < index.size (); rank++)
    if (count[index[rank].ext] > 1)
      index[rank].ext += ",rank=" + std::to_string (rank + 1);
}

namespace
{

// Compare the value val0 of a selector with the value of key in h : 1 if equal, 0 if not,
// -1 if val0 is malformed. A value in double quotes, or a key of type string, is compared
// as a string; other values must be whole integers or numbers, by the type of the key
int matchKey (codes_handle * h, const std::string & key, std::string val0)
{
  const bool quoted = (val0.length () >= 2) && (val0.front () == '"') && (val0.back () == '"');

  if (quoted)
    val0 = val0.substr (1, val0.length () - 2);
  else if (val0 == "")
    return -1;

  int type = CODES_TYPE_UNDEFINED;
  if (codes_get_native_type (h, key.c_str (), &type) != 0)
    type = CODES_TYPE_UNDEFINED;

  if (quoted || (type == CODES_TYPE_STRING))
    {
      size_t len = 0;
      if (codes_get_length (h, key.c_str (), &len) != 0)
        return 0;
      std::vector<char> tmp (len + 1, '\0');
      if (codes_get_string (h, key.c_str (), tmp.data (), &len) != 0)
        return 0;
      return std::string (tmp.data ()) == val0 ? 1 : 0;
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
      if (codes_get_double (h, key.c_str (), &v1) != 0)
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
  if (codes_get_long (h, key.c_str (), &v1) != 0)
    return 0;
  return v0 == v1 ? 1 : 0;
}

}

codes_handle * containerPlain::searchHandleByExt (const std::string & ext)
{
  int err = 0;
  codes_handle * h = nullptr;

  this->open ();

  // Position of the message in the file, from 1 (pseudo-key rank)
  long rank = 0;

  while ((h = codes_handle_new_from_file (0, fp, PRODUCT_GRIB, &err)))
    {
      std::string e = ext;

      rank++;

      // Parse GRIB selector and see if current handle complies
      while (e.length ())
        {
          size_t p;
	  p = e.find_first_of (',');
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
            {
              codes_handle_delete (h);
              this->close ();
              throw std::runtime_error (std::string ("Malformed GRIB selector ") + ext);
            }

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
                {
                  codes_handle_delete (h);
                  this->close ();
                  throw std::runtime_error (std::string ("Malformed GRIB selector ") + ext);
                }
              if (r != rank)
                goto next;
              continue;
            }
          
          if (! codes_is_defined (h, key.c_str ()))
            goto next;

          // Compare with the value of the message, by the type of the key
          int match = matchKey (h, key, val0);
          if (match < 0)
            {
              codes_handle_delete (h);
              this->close ();
              throw std::runtime_error (std::string ("Malformed GRIB selector ") + ext);
            }
          if (match == 0)
            goto next;
        }

      // If we got here, then the GRIB message complies with the selector : keep GRIB handle and exit the loop
      
      break;
next:
      // Free GRIB handle
      codes_handle_delete (h);
      h = nullptr;
    }

  this->close ();

  return h;
}

codes_handle * containerPlain::getHandleByExt (const std::string & ext)
{
  codes_handle * h = nullptr;

  // Read the first message of the index with this extension at its offset
  for (const auto & e : index)
    if (e.ext == ext)
      {
        int err = 0;
        this->open ();
        fseek (fp, e.off, SEEK_SET);
        h = codes_handle_new_from_file (0, fp, PRODUCT_GRIB, &err);
        this->close ();
        break;
      }

  if (h == nullptr)
    h = searchHandleByExt (ext);

  if (h == nullptr)
    throw std::runtime_error (std::string ("No match for ") + ext + std::string (" in file ") + getFile ());
 
  return h;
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
      if ((ITAB[0] == 120) && (ITAB[1] == 0)) // Grid-point GRIB2
        names.push_back (n);
    }

  this->close ();
}

codes_handle * containerFA::getHandleByExt (const std::string & ext)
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
 
  return h;
}
