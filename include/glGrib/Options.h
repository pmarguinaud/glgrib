#pragma once

#include <map>
#include <set>
#include <vector>
#include <string>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <limits>
#include <algorithm>
#include <type_traits>
#include <cmath>
#include <time.h>


namespace glGrib
{

namespace OptionsUtil
{
  const std::string nextToken (std::string *);
  const std::string escape (const std::string &);
  // Remove a comment : a # at the start of a token, followed by a blank or the end of the line
  const std::string stripComment (const std::string &);
  // Shortest text that reads back to the same float
  const std::string floatToString (float);
  // Strict conversions : the whole text must be a number
  void stringToFloat (const std::string &, float *);
  void stringToInt (const std::string &, int *);
};


class OptionFloatLike
{
public:
  OptionFloatLike () {}
  OptionFloatLike (float s) : value (s) {}

  operator float () const
  {
    return value;
  }

  float operator + (float s)
  {
    return value + s;
  }

  float operator - (float s)
  {
    return value - s;
  }

  OptionFloatLike & operator += (float s)
  {
    value += s;
    return *this;
  }

  OptionFloatLike & operator -= (float s)
  {
    value -= s;
    return *this;
  }

  friend bool operator == (const OptionFloatLike & s1, const OptionFloatLike & s2)
  {
    return s1.value == s2.value;
  }

  friend bool operator != (const OptionFloatLike & s1, const OptionFloatLike & s2)
  {
    return ! (s1 == s2);
  }

  friend std::ostream & operator << (std::ostream & out, const OptionFloatLike & osl)
  {
    return out << osl.value;
  }

  friend std::istream & operator >> (std::istream & in, OptionFloatLike & osl)
  {
    in >> osl.value;
    return in;
  }

private:
  float value = 0.0f;
};

// Floats with a type name of their own (shown by the help)
#define DEF_OPTION_FLOAT(c,n) \
class c : public OptionFloatLike \
{ public: using OptionFloatLike::OptionFloatLike; \
  static const char * typeName () { return n; } }


DEF_OPTION_FLOAT (OptionScale,     "SCALE");
DEF_OPTION_FLOAT (OptionLongitude, "LONGITUDE");
DEF_OPTION_FLOAT (OptionLatitude,  "LATITUDE");
DEF_OPTION_FLOAT (OptionAngle,     "ANGLE");

class OptionStringLike
{
public:
  OptionStringLike () {}
  OptionStringLike (const std::string & p) : value (p) {}
  OptionStringLike (const char * p) : value (p) {}

  // Called before a value is accepted; throws if it is not valid
  static void check (const std::string &) {}

  operator const std::string & () const
  {
    return value;
  }
  operator std::string ()
  {
    return value;
  }
  const std::string * operator -> () const
  {
    return &value;
  }
  std::string * operator -> ()
  {
    return &value;
  }
  const std::string asString () const
  {
    return value;
  }
  const std::string asJSON () const;

  friend std::ostream & operator << (std::ostream & out, const OptionStringLike & osl)
  {
    return out << osl.value;
  }

  friend std::istream & operator >> (std::istream & in, OptionStringLike & osl)
  {
    in >> osl.value;
    return in;
  }

  friend bool operator== (OptionStringLike const & osl1, const char * osl2)
  {
    return osl1.value == std::string (osl2);
  }
  friend bool operator== (OptionStringLike const & osl1, OptionStringLike const & osl2)
  {
    return osl1.value == osl2.value;
  }
  friend bool operator!= (OptionStringLike const & osl1, const char * osl2)
  {
    return ! (osl1 == osl2);
  }
  friend bool operator!= (OptionStringLike const & osl1, OptionStringLike const & osl2)
  {
    return ! (osl1 == osl2);
  }
  std::string operator+ (const std::string & s) const
  {
    return value + s;
  }
  friend std::string operator + (const std::string & s, const OptionStringLike & osl)
  {
    return s + osl.value;
  }
private:
  std::string value;
};


// Strings with a type name of their own (shown by the help)
#define DEF_OPTION_STRING(c,n) \
class c : public OptionStringLike \
{ public: using OptionStringLike::OptionStringLike; \
  static const char * typeName () { return n; } }

DEF_OPTION_STRING (OptionFieldType,           "FIELD-TYPE");
DEF_OPTION_STRING (OptionPath,                "PATH");
DEF_OPTION_STRING (OptionProjection,          "PROJECTION");
DEF_OPTION_STRING (OptionTransformation,      "TRANSFORMATION");
DEF_OPTION_STRING (OptionLandscapeProjection, "LANDSCAPE-PROJECTION");
DEF_OPTION_STRING (OptionFieldRef,            "FIELD-REF");

// The name of a palette of table PALETTES of glGrib.db, or none (no palette)
class OptionPaletteName : public OptionStringLike
{
public:
  using OptionStringLike::OptionStringLike;
  static const char * typeName () { return "PALETTE-NAME"; }
  static void check (const std::string &);
};

// A printf format of one floating point number
class OptionNumberFormat : public OptionStringLike
{
public:
  using OptionStringLike::OptionStringLike;
  static const char * typeName () { return "FORMAT"; }
  static void check (const std::string &);
  // The number, without leading and trailing blanks, which would shift a centred label
  std::string print (float) const;
};

class OptionColor
{
public:
  static OptionColor colorByName (const std::string &);
  static OptionColor colorByHexa (const std::string &);
  static void parse (OptionColor *, const std::string &);

  OptionColor () {}
  explicit OptionColor (int _r, int _g, int _b, int _a = 255) : r (_r), g (_g), b (_b), a (_a) {}
  explicit OptionColor (const std::string &);

  int r = 255, g = 255, b = 255, a = 255;
  const std::string asString () const
  {
    char str[32];
    sprintf (str, "#%2.2x%2.2x%2.2x%2.2x", r, g, b, a);
    return std::string (str);
  }
  const std::string asJSON () const
  {
    return std::string ("\"") + asString () + std::string ("\"");
  }
  friend std::ostream & operator << (std::ostream &, const OptionColor &);
  friend std::istream & operator >> (std::istream &, OptionColor &);
  friend bool operator== (OptionColor const & col1, OptionColor const & col2)
  {
    return (col1.r == col2.r)
        && (col1.g == col2.g)
        && (col1.b == col2.b)
        && (col1.a == col2.a);
  }
  friend bool operator!= (OptionColor const & col1, OptionColor const & col2)
  {
    return ! (col1 == col2);
  }
};

class OptionDate
{
public:
  // YYYY/MM/DD_hh:mm:ss or YYYY/MM/DD; throws if the date is not valid
  static void parse (OptionDate *, const std::string &);
  OptionDate () {}
  explicit OptionDate (int _year, int _month, int _day, int _hour, int _minute, int _second) :
    year (_year), month (_month), day (_day), hour (_hour), minute (_minute), second (_second) {}
  long int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  static OptionDate interpolate (const OptionDate &, const OptionDate &, const float);
  static OptionDate date_from_t (time_t);
  static time_t tFromDate (const OptionDate &);
  const std::string asString () const;
  const std::string asJSON () const;
  friend std::ostream & operator << (std::ostream &, const OptionDate &);
  friend std::istream & operator >> (std::istream &, OptionDate &);
  friend bool operator== (OptionDate const & d1, OptionDate const & d2)
  {
    return (d1.year   == d2.year  )
        && (d1.month  == d2.month )
        && (d1.day    == d2.day   )
        && (d1.hour   == d2.hour  )
        && (d1.minute == d2.minute)
        && (d1.second == d2.second);
  }
};

// How the values of each type are read and written.
// read throws on any text that is not a whole valid value; write gives a text that read
// takes back to the same value; help is the value shown by the help; number gives the
// value of numeric types, for range checks.
template <typename T, typename Enable = void>
struct OptionValue;

template <>
struct OptionValue<int>
{
  static const char * type () { return "INTEGER"; }
  static void read (const std::string & s, int * v) { OptionsUtil::stringToInt (s, v); }
  static const std::string write (int v) { return std::to_string (v); }
  static const std::string help (int v) { return write (v); }
  static bool number (int v, double * x) { *x = v; return true; }
};

template <>
struct OptionValue<float>
{
  static const char * type () { return "FLOAT"; }
  static void read (const std::string & s, float * v) { OptionsUtil::stringToFloat (s, v); }
  static const std::string write (float v) { return OptionsUtil::floatToString (v); }
  // +/- the largest float : not set (min and max taken from the field, for instance)
  static const std::string help (float v)
  {
    return std::abs (v) == std::numeric_limits<float>::max () ? "unset" : write (v);
  }
  static bool number (float v, double * x) { *x = v; return true; }
};

template <>
struct OptionValue<bool>
{
  static const char * type () { return "BOOLEAN"; }
};

template <>
struct OptionValue<std::string>
{
  static const char * type () { return "STRING"; }
  static void read (const std::string & s, std::string * v) { *v = s; }
  static const std::string write (const std::string & v) { return v; }
  static const std::string help (const std::string & v) { return v; }
  static bool number (const std::string &, double *) { return false; }
};

template <>
struct OptionValue<OptionColor>
{
  static const char * type () { return "COLOR"; }
  static void read (const std::string & s, OptionColor * v) { OptionColor::parse (v, s); }
  static const std::string write (const OptionColor & v) { return v.asString (); }
  static const std::string help (const OptionColor & v) { return v.asString (); }
  static bool number (const OptionColor &, double *) { return false; }
};

template <>
struct OptionValue<OptionDate>
{
  static const char * type () { return "DATE"; }
  static void read (const std::string & s, OptionDate * v) { OptionDate::parse (v, s); }
  static const std::string write (const OptionDate & v) { return v.asString (); }
  static const std::string help (const OptionDate & v) { return v.asString (); }
  static bool number (const OptionDate &, double *) { return false; }
};

template <typename T>
struct OptionValue<T, typename std::enable_if<std::is_base_of<OptionFloatLike,T>::value>::type>
{
  static const char * type () { return T::typeName (); }
  static void read (const std::string & s, T * v)
  {
    float f;
    OptionsUtil::stringToFloat (s, &f);
    *v = T (f);
  }
  static const std::string write (const T & v) { return OptionValue<float>::write (v); }
  static const std::string help (const T & v) { return OptionValue<float>::help (v); }
  static bool number (const T & v, double * x) { *x = v; return true; }
};

template <typename T>
struct OptionValue<T, typename std::enable_if<std::is_base_of<OptionStringLike,T>::value>::type>
{
  static const char * type () { return T::typeName (); }
  static void read (const std::string & s, T * v) { T::check (s); *v = T (s); }
  static const std::string write (const T & v) { return v.asString (); }
  static const std::string help (const T & v) { return v.asString (); }
  static bool number (const T &, double *) { return false; }
};

namespace OptionsParserDetail
{

  class optionBase
  {
  public:
    optionBase (const std::string & n, const std::string & d) : name (n), desc (d) {}
    virtual ~optionBase () {}
    // false for booleans and blocks, which take no value
    virtual bool hasArg () const { return true; }
    virtual bool isList () const { return false; }
    virtual bool isBlock () const { return false; }
    // Set a boolean
    virtual void set ()
    { throw std::runtime_error ("Option " + name + " needs a value"); }
    // Read one value (lists : add one value); throws if it is not valid
    virtual void set (const std::string &) = 0;
    // Called when the option is given : a list is emptied, a boolean is cleared
    virtual void clear () = 0;
    virtual const std::string type () const = 0;
    // The value; the value in JSON; the option and its value, as they would be given
    virtual const std::string asString () const = 0;
    virtual const std::string asJSON   () const = 0;
    virtual const std::string asOption () const = 0;
    // The default shown by the help
    virtual const std::string asHelp   () const { return asString (); }
    virtual bool isEqual (const optionBase *) const = 0;
    bool hasHelp () const { return ! isBlock (); }

    // Accepted values, separated by blanks; strings are compared regardless of case
    optionBase * setChoices (const std::string &);
    // Accepted range of numbers
    optionBase * setRange (double, double);
    const std::string getChoices () const;
    const std::string getRange () const;
    // The accepted value equal to a text (the text if there is no list of values)
    const std::string choose (const std::string &) const;
    void checkRange (double, const std::string &) const;
    const std::string badValue (const std::string &, const std::string &) const;

    std::string name;
    std::string desc;
    bool hidden = false;
  private:
    std::vector<std::string> choices;
    bool range = false;
    double rmin = 0.0, rmax = 0.0;
  };

  template <class T>
  void readValue (const optionBase * opt, const std::string & str, T * v)
  {
    const std::string s = opt->choose (str);
    try
      {
        OptionValue<T>::read (s, v);
      }
    catch (const std::exception & e)
      {
        throw std::runtime_error (opt->badValue (str, e.what ()));
      }
    double x;
    if (OptionValue<T>::number (*v, &x))
      opt->checkRange (x, str);
  }

  template <class T>
  class optionTmpl : public optionBase
  {
  public:
    optionTmpl (const std::string & n, const std::string & d, T * v) : optionBase (n, d), value (v) {}
    T * value = nullptr;
    void set (const std::string & str) override
    {
      T v = *value;
      readValue (this, str, &v);
      *value = v;
    }
    void clear () override {}
    const std::string type () const override { return OptionValue<T>::type (); }
    const std::string asString () const override { return OptionValue<T>::write (*value); }
    const std::string asJSON   () const override { return OptionsUtil::escape (asString ()); }
    const std::string asOption () const override { return name + " " + OptionsUtil::escape (asString ()); }
    const std::string asHelp   () const override { return OptionValue<T>::help (*value); }
    bool isEqual (const optionBase * _o) const override
    {
      const optionTmpl<T> * o = dynamic_cast<const optionTmpl<T>*> (_o);
      return (o != nullptr) && (*(o->value) == *value);
    }
  };

  template <class T>
  class optionTmplList : public optionBase
  {
  public:
    optionTmplList (const std::string & n, const std::string & d, std::vector<T> * v) : optionBase (n, d), value (v) {}
    std::vector<T> * value = nullptr;
    bool isList () const override { return true; }
    void set (const std::string & str) override
    {
      T v = T ();
      readValue (this, str, &v);
      value->push_back (v);
    }
    void clear () override { value->clear (); }
    const std::string type () const override { return std::string (OptionValue<T>::type ()) + "-LIST"; }
    const std::string asString () const override
    {
      std::string str;
      for (const auto & v : *value)
        str += (str.size () ? " " : "") + OptionValue<T>::write (v);
      return str;
    }
    const std::string asJSON () const override
    {
      std::string json;
      for (const auto & v : *value)
        json += (json.size () ? "," : "") + OptionsUtil::escape (OptionValue<T>::write (v));
      return "[" + json + "]";
    }
    const std::string asOption () const override
    {
      std::string str = name;
      for (const auto & v : *value)
        str += " " + OptionsUtil::escape (OptionValue<T>::write (v));
      return str;
    }
    bool isEqual (const optionBase * _o) const override
    {
      const optionTmplList<T> * o = dynamic_cast<const optionTmplList<T>*> (_o);
      return (o != nullptr) && (*(o->value) == *value);
    }
  };

  // Booleans : --x.on sets, --x.off clears; no value
  class optionBool : public optionBase
  {
  public:
    optionBool (const std::string & n, const std::string & d, bool * v) : optionBase (n, d), value (v) {}
    bool * value = nullptr;
    bool hasArg () const override { return false; }
    void set () override { *value = true; }
    void set (const std::string & str) override
    {
      throw std::runtime_error ("Option " + name + " takes no value (`" + str + "'); use "
                              + name + " or " + name.substr (0, name.length () - 3) + ".off");
    }
    void clear () override { *value = false; }
    const std::string type () const override { return OptionValue<bool>::type (); }
    const std::string asString () const override { return *value ? "TRUE" : "FALSE"; }
    const std::string asJSON   () const override { return *value ? "true" : "false"; }
    const std::string asOption () const override
    {
      return name.substr (0, name.length () - 3) + (*value ? ".on" : ".off");
    }
    bool isEqual (const optionBase * _o) const override
    {
      const optionBool * o = dynamic_cast<const optionBool*> (_o);
      return (o != nullptr) && (*(o->value) == *value);
    }
  };

  // A group of options (BLOC and INCLUDE_N) : for the help and the JSON tree; no value.
  // The blocks of the top level have a group (INCLUDE_G, BLOC_G), which glgrib-tk uses to
  // arrange its panels; it is the fifth element of their entry in the JSON.
  class optionBlock : public optionBase
  {
  public:
    optionBlock (const std::string & n, const std::string & d, const std::string & g = "")
      : optionBase (n, d), group (g) {}
    const std::string group;
    bool hasArg () const override { return false; }
    bool isBlock () const override { return true; }
    void set () override
    { throw std::runtime_error (name + " is a group of options, not an option"); }
    void set (const std::string &) override { set (); }
    void clear () override {}
    const std::string type () const override { return "BLOCK"; }
    const std::string asString () const override { return ""; }
    const std::string asJSON   () const override { return "\"\""; }
    const std::string asOption () const override { return ""; }
    bool isEqual (const optionBase * _o) const override
    {
      return dynamic_cast<const optionBlock*> (_o) != nullptr;
    }
  };

  inline const std::string optionName (const std::string & path, const char * name)
  {
    return "--" + path + (path == "" ? "" : ".") + name;
  }

  template <typename T>
  optionBase * makeOption (const std::string & n, const char * d, T * v)
  {
    return new optionTmpl<T> (n, d, v);
  }

  template <typename T>
  optionBase * makeOption (const std::string & n, const char * d, std::vector<T> * v)
  {
    return new optionTmplList<T> (n, d, v);
  }

  inline optionBase * makeOption (const std::string & n, const char * d, bool * v)
  {
    return new optionBool (n, d, v);
  }

};

class OptionsBase;

// Receives the options of a traversal of an options tree
class OptionsCallback
{
public:
  class opt
  {
  public:
    bool hidden = false;
  };
  virtual ~OptionsCallback () {}
  // Takes ownership of the option
  virtual void add (OptionsParserDetail::optionBase *, const opt * = nullptr) = 0;
};


class OptionsParser : public OptionsCallback
{
public:
  OptionsParser () {}
  OptionsParser (const OptionsParser &) = delete;
  OptionsParser & operator= (const OptionsParser &) = delete;
  ~OptionsParser ()
  {
    for (auto & it : name2option)
      delete it.second;
  }

  void add (OptionsParserDetail::optionBase *, const OptionsCallback::opt * = nullptr) override;

  // false on error, or if help was printed (then helpShown () is true)
  bool parse (int, const char * [], const std::set<std::string> * = nullptr);
  bool helpShown () const { return help; }
  // The message of the error that made parse fail ("" when it did not fail, or showed help)
  const std::string & getError () const { return error; }

  void showHelpShort ();
  void showHelpLong (const std::string & = "--");
  void showJSON ();
  void showPOD ();
  const std::string getHelpShort () const;
  const std::string getPOD  (const std::string &, bool = false, bool = false);
  const std::string getHelp (const std::string &, bool = false, bool = false);
  const std::string getJSON (const std::string &, bool = false, bool = false,
                             glGrib::OptionsParser * = nullptr);
  // Names and values of the options under a prefix (different from those of another parser)
  void getValue (std::vector<std::string> *, const std::string &,
                 bool = false, bool = false, OptionsParser * = nullptr);
  // The options different from those of another parser, as they would be given
  const std::string asOption (OptionsParser &);
  // All options equal to those of another parser
  bool isEqual (OptionsParser &);

  bool seenOption (const std::string &) const;
  void getOptions (std::vector<std::string> * vs)
  {
    for (const auto & it : name2option)
      vs->push_back (it.first);
  }

  const std::set<std::string> getSeenOptions () const
  {
    return seen;
  }

  const OptionsParserDetail::optionBase * getOption (const std::string & name)
  {
    name2option_t::iterator it = name2option.find (name);
    if (it != name2option.end ())
      return it->second;
    return nullptr;
  }

private:

  std::vector<std::string> ctx;
  std::set<std::string> seen;
  bool help = false;
  std::string error;

  typedef std::map<std::string,OptionsParserDetail::optionBase*> name2option_t;

  name2option_t name2option;
  std::vector<std::string> listoptions;

  const std::vector<name2option_t::iterator> filterOptions
     (const std::string &, bool = false, bool = false,
      glGrib::OptionsParser * = nullptr);

};

class OptionsBase
{
public:
  virtual ~OptionsBase () {}
  virtual void traverse (const std::string &, OptionsCallback *,
                         const OptionsCallback::opt * = nullptr) {}
  virtual bool parse (int, const char * [], const std::set<std::string> * = nullptr);
  virtual bool parse (const char *, const std::set<std::string> * = nullptr);
  virtual const std::string asOption (OptionsBase &);
  friend bool operator== (const OptionsBase &, const OptionsBase &);
};


// Option name (member of the class), description
#define DESC(name, desc) \
  do { cb->add (OptionsParserDetail::makeOption (OptionsParserDetail::optionName (p, #name), \
                #desc, &name), o); } while (0)

// Hidden from the help
#define DESC_H(name, desc) \
  do { OptionsCallback::opt h; h.hidden = true; \
       cb->add (OptionsParserDetail::makeOption (OptionsParserDetail::optionName (p, #name), \
                #desc, &name), &h); } while (0)

// Accepted values, as a string of words separated by blanks
#define DESC_C(name, values, desc) \
  do { cb->add (OptionsParserDetail::makeOption (OptionsParserDetail::optionName (p, #name), \
                #desc, &name)->setChoices (values), o); } while (0)

// Accepted range
#define DESC_R(name, min, max, desc) \
  do { cb->add (OptionsParserDetail::makeOption (OptionsParserDetail::optionName (p, #name), \
                #desc, &name)->setRange (min, max), o); } while (0)

#define INCLUDE_N(name,desc) \
  do { \
    const std::string pp = p + ( p == "" ? "" : ".") + #name; \
    cb->add (new OptionsParserDetail::optionBlock ("--" + pp, #desc), o); \
    name.traverse (pp, cb, o); \
  } while (0)

#define BLOC(name,desc) \
  do { \
    const std::string pp = p + ( p == "" ? "" : ".") + #name; \
    cb->add (new OptionsParserDetail::optionBlock ("--" + pp, #desc), o); \
  } while (0)

// Blocks of the top level, with the group of panels of glgrib-tk they belong to
#define INCLUDE_G(name,group,desc) \
  do { \
    const std::string pp = p + ( p == "" ? "" : ".") + #name; \
    cb->add (new OptionsParserDetail::optionBlock ("--" + pp, #desc, #group), o); \
    name.traverse (pp, cb, o); \
  } while (0)

#define INCLUDE_GH(name,group,desc) \
  do { OptionsCallback::opt h; h.hidden = true; \
    const std::string pp = p + ( p == "" ? "" : ".") + #name; \
    cb->add (new OptionsParserDetail::optionBlock ("--" + pp, #desc, #group), &h); \
    name.traverse (pp, cb, &h); \
  } while (0)

#define BLOC_G(name,group,desc) \
  do { \
    const std::string pp = p + ( p == "" ? "" : ".") + #name; \
    cb->add (new OptionsParserDetail::optionBlock ("--" + pp, #desc, #group), o); \
  } while (0)

#define INCLUDE(name) do { name.traverse (p + ( p == "" ? "" : ".") + #name, cb, o); } while (0)

#define INCLUDE_H(name) \
  do { OptionsCallback::opt h; h.hidden = true; \
       name.traverse (p + ( p == "" ? "" : ".") + #name, cb, &h); } while (0)

#define DEFINE virtual void traverse (const std::string & p, OptionsCallback * cb, \
                                      const OptionsCallback::opt * o = nullptr)

class OptionsGeometry : public OptionsBase
{
public:
  DEFINE
  {
    DESC (subgrid.on,         Create subgrid);
    DESC (triangle_strip.on,  Enable use of triangle strip);
    DESC (check.on,           Check geometry);

    BLOC (height,             Height parameters);
    DESC (height.on,          Enable height);
    DESC (height.path,        Height field path);
    DESC (height.scale,       Exaggeration factor of heights in metres (radius = 1 + scale * h / a; other units : h = value - minimum));

    BLOC (frame,              Domain frame);
    DESC (frame.on,           Draw frame around domain);
    DESC (frame.color1,       First frame color);
    DESC (frame.color2,       Second frame color);
    DESC (frame.width,        Frame width);
    DESC (frame.dlon,         Longitude interval);
    DESC (frame.dlat,         Latitude interval);

    DESC (gencoords.on,       Generate coordinates on GPU when possible);

    BLOC (gaussian,           Gaussian geometry options);
    DESC (gaussian.fit.on,    Fit Gaussian latitude retrieval);
    DESC (gaussian.apply_norm_scale.on, Apply norm scaling);
  }
  struct
  {
    bool on = false;
  } subgrid;
  struct
  {
    bool on = false;
  } gencoords;
  struct
  {
    bool on = true;
  } triangle_strip;
  struct
  {
    bool on = false;
  } check;
  struct
  {
    bool on = false;
    OptionFieldRef path;
    float scale = 50.0f; // GP11 : exaggeration of heights in metres; 50 * 5990 m / a = 0.047 (t479 orography; was 0.05 of the range)
  } height;
  struct 
  {
    bool on = false;
    OptionColor color1 = OptionColor (255, 255, 255);
    OptionColor color2 = OptionColor ( 80,  80,  80);
    float width = 0.0f;
    float dlon = 10.0f;
    float dlat = 10.0f;
  } frame;
  struct
  {
    struct
    {
      bool on = false;
    } fit;
    struct
    {
      bool on = true;
    } apply_norm_scale;
  } gaussian;
};

class OptionsFont : public OptionsBase
{
public:
  OptionsFont (const std::string & b, float s) 
  {
    bitmap.path = b;
    bitmap.scale = s;
  }
  OptionsFont (float s) 
  {
    bitmap.scale  = s;
  }
  OptionsFont () {}
  DEFINE
  {
    DESC (bitmap.path,      Bitmap path);
    DESC (bitmap.scale,     Bitmap scale);
    DESC (color.foreground, Foreground color);
    DESC (color.background, Background color);
    DESC (halo.width,       Halo of the background color around letters instead of a box (SDF fonts; fraction of the font size));
  }
  struct
  {
    float width = 0.0f;
  } halo;
  struct 
  {
    OptionPath path = "fonts/dejavu-sans.sdf.txt";
    float scale = 0.05f;
  } bitmap;
  struct
  {
    OptionColor foreground = OptionColor (255, 255, 255, 255);
    OptionColor background = OptionColor (  0,   0,   0,   0);
  } color;
};

class OptionsContour : public OptionsBase
{
public:
  static float defaultMin () { return +std::numeric_limits<float>::max (); }
  static float defaultMax () { return -std::numeric_limits<float>::max (); }
  DEFINE
  {
    DESC (number,        Number of levels);
    DESC (levels,        List of levels);
    DESC (min,           Min level);
    DESC (max,           Max level);
    DESC_R (interval, 0, 1e30, Interval between two levels (0 : from number));
    DESC (reference,     Level from which the interval and the thick lines are counted);
    DESC (widths,        List of widths (one per level ; repeated from the reference level with interval));
    DESC (patterns,      List of dash patterns (one per level ; repeated from the reference level with interval));
    DESC (lengths,       List of dash lengths (one per level ; repeated from the reference level with interval));
    BLOC (highlight,     Thick lines);
    DESC (highlight.on,  Draw one line in frequency with another width);
    DESC_R (highlight.frequency, 1, 1000000, One line in frequency is thick ; counted from the reference level or from the lowest level if the reference is not a level);
    DESC (highlight.width, Width of the thick lines);
    BLOC (labels,        Contour labels);
    DESC (labels.on,     Enable labels);
    INCLUDE (labels.font);
    DESC (labels.collision.on, Hide labels which overlap a label drawn before);
    DESC (labels.distmin, Minimal length in degrees for labelled lines);
    DESC (labels.format,  Format to print labels);
  }
  int number = 10;
  std::vector<float> levels;
  float min = defaultMin ();
  float max = defaultMax ();
  float interval = 0.0f;
  float reference = 0.0f;
  std::vector<float> widths;
  std::vector<std::string> patterns;
  std::vector<float> lengths;
  struct
  {
    bool on = false;
    int frequency = 4;
    float width = 3.0f;
  } highlight;
  struct
  {
    bool on = false;
    OptionsFont font = OptionsFont (0.03125f);  // 3D labels : 25 pixels at 800 pixels
    struct
    {
      bool on = false;
    } collision;
    float distmin = 3.0f;
    std::string format = "%12.2f";
  } labels;
};

class OptionsIsofillPattern : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,         Fill the classes with patterns (hatches or dots) instead of plain colours);
    DESC_C (names, "none solid horizontal vertical grid diagonal_up diagonal_down cross dots", Pattern of each class from the lowest values ; repeated when there are more classes (default : the six hatches));
    DESC (spacing,    Distance between the lines or dots (pixels) ; one per class or repeated);
    DESC (width,      Width of the lines (pixels) ; one per class or repeated);
    DESC (size,       Diameter of the dots (pixels) ; one per class or repeated);
    DESC (background, Colour between the lines or dots);
  }
  bool on = false;
  std::vector<std::string> names;
  std::vector<float> spacing = {10.0f};
  std::vector<float> width = {1.0f};
  std::vector<float> size = {3.0f};
  OptionColor background = OptionColor (0, 0, 0, 0);
};

class OptionsIsofillSymbol : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,         Draw a symbol at grid points for each class instead of filling the classes (isofill.pattern.on : both));
    DESC (names,      Symbol of each class from the lowest values ; repeated when there are more classes : none or a shape (square circle triangle ...) or a weather symbol (ww_61 CL_1 CM_1 CH_1 N_4 a_2));
    DESC (size,       Font size of the symbols (fraction of the window height) ; one per class or repeated);
    DESC (colors,     Colours of the symbols ; one per class or repeated (default : the colours of the classes));
    DESC_R (density, 1, 1000, Number of symbols over the height of the window (whatever the zoom));
    DESC_R (step, 0, 1000000, One row in step and one point in step along the rows (0 : from density));
  }
  bool on = false;
  std::vector<std::string> names = {"circle"};
  std::vector<float> size = {0.03f};
  std::vector<OptionColor> colors;
  float density = 20.0f;
  int step = 0;
};

class OptionsIsofill : public OptionsBase
{
public:
  static float defaultMin () { return +std::numeric_limits<float>::max (); }
  static float defaultMax () { return -std::numeric_limits<float>::max (); }
  DEFINE
  {
    DESC (number,        Number of levels);
    DESC (levels,        List of levels);
    DESC (min,           Min level);
    DESC (max,           Max level);
    DESC_R (interval, 0, 1e30, Interval between two levels (0 : from number));
    DESC (reference,     Level from which the interval is counted);
    DESC (outside.on,    Draw the values below the first level and those from the last level);
    DESC (smooth.on,     Blend the edges of the bands over one pixel);
    INCLUDE_N (pattern,  Classes filled with patterns);
    INCLUDE_N (symbol,   Symbols of the classes);
  }
  int number = 10;
  std::vector<float> levels;
  float min = defaultMin ();
  float max = defaultMax ();
  float interval = 0.0f;
  float reference = 0.0f;
  struct
  {
    bool on = true;
  } outside;
  struct
  {
    bool on = true;
  } smooth;
  OptionsIsofillPattern pattern;
  OptionsIsofillSymbol symbol;
};

class OptionsStream : public OptionsBase
{
public:
  DEFINE
  {
    DESC (width,         Stream lines width);          
    DESC (density,       Stream lines density);          
    DESC (motion.on,     Enable stream lines motion);
    DESC (motion.timeaccel, Time acceleration);
    DESC (motion.nwaves,    Number of waves over 1000km);
    DESC_R (motion.fps, 1, 1e6, Offscreen rendering : frames per second of the motion (the time comes from the frame number));
    DESC (dsep,          Distance between stream lines in km (0 : from density and domain size));
    DESC (minspeed,      Lines stop where the wind speed is below minspeed (0 : no limit));
    DESC (maxlen,        Maximum length of a line in km (0 : no limit));
  }
  float width = 0.0f;
  float density = 1.0f;
  struct
  {
    bool on = false;
    float timeaccel = 10000.0f;
    float nwaves = 10.f;
    float fps = 25.0f;
  } motion;
  float dsep = 0.0f;
  float minspeed = 0.0f;
  float maxlen = 0.0f;
};

class OptionsParticle : public OptionsBase
{
public:
  DEFINE
  {
    DESC (number,        Number of particles when the domain fills the screen (the density on the screen does not depend on the zoom));
    DESC (trail,         Number of positions kept for the trail of each particle);
    DESC (dt,            Time step per frame in seconds (0 : from the view; the fastest particles move by speed pixels per frame));
    DESC (speed,         Displacement of the fastest particles in pixels per frame when dt is 0);
    DESC (lifetime,      Mean lifetime of a particle in frames);
    DESC (droprate,      Probability for a particle to be moved to a random place at each frame);
    DESC (dropbump,      Increase of droprate for the fastest particles);
    DESC (width,         Trail width (0 : 1 pixel));
    DESC (fade,          Opacity along the trail : (1 - s) ^ fade (s from 0 at the head to 1 at the tail; 0 : no fading));
    DESC (opacity,       Opacity of the trails);
    DESC (even.on,       Even density : particles are counted in cells of equal area each frame; respawn in the emptiest cells and drop from crowded cells);
    DESC (even.cell,     Mean number of particles per cell);
    DESC (even.crowd,    A cell is crowded above crowd times the mean number of particles per cell);
    DESC (resolution,    Resolution of the wind texture in degrees (0 : from the grid; Gaussian grids : on the computational sphere));
    DESC (seed,          Seed of the random generator);
  }
  int number = 30000;
  int trail = 16;
  float dt = 0.0f;
  float speed = 6.0f;
  float lifetime = 200.0f;
  float droprate = 0.003f;
  float dropbump = 0.01f;
  float width = 0.0f;
  float fade = 1.0f;
  float opacity = 1.0f;
  struct
  {
    bool on = true;
    float cell = 8.0f;
    float crowd = 2.0f;
  } even;
  float resolution = 0.0f;
  int seed = 0;
};

class OptionsPalette : public OptionsBase
{
public:
  static float defaultMin () { return +std::numeric_limits<float>::max (); }
  static float defaultMax () { return -std::numeric_limits<float>::max (); }
  OptionsPalette () {}
  OptionsPalette (const std::string & n) : name (n) {}
  DEFINE
  {
    DESC (name,        Palette name);                              
    DESC (min,         Palette min value);                              
    DESC (max,         Palette max value);                              
    DESC (values,      Palette values);
    DESC (colors,      Palette colors);
    DESC_R (ncolors, 3, 65536, Number of entries of the table : the missing colour and ncolors-1 classes);
    DESC (linear.on,   Linear colorbar display);
    DESC (scale,       Scale for colorbar figures);
    DESC (offset,      Offset for colorbar figures);
    DESC (rainbow.on,  Generate rainbow palette);
    DESC (rainbow.direct.on,  Direct/indirect rainbow);
    DESC (generate.on,        Generate values);
    DESC_R (generate.levels, 2, 65536, Number of values to generate);
    DESC (fixed.on,           Fixed palette);
    DESC (reverse.on,         Colours in reverse order);
    DESC (gradient.on,        Draw a palette of glGrib.db made of classes (blue_red_5 ...) as a gradient);
  }
  OptionPaletteName name = "default";
  float min = defaultMin ();
  float max = defaultMax ();
  std::vector<float> values;
  std::vector<OptionColor> colors;
  int ncolors = 256;
  struct
  {
    bool on = false;
  } linear;
  struct
  {
    bool on = false;
    struct
    {
      bool on = false;
    } direct;
  } rainbow;
  struct
  {
    bool on = false;
    int levels = 10;
  } generate;
  float scale = 1.0f;
  float offset = 0.0f;
  struct
  {
    bool on = false;
  } fixed;
  struct
  {
    bool on = false;
  } reverse;
  struct
  {
    bool on = false;
  } gradient;
};

class OptionsUnits : public OptionsBase
{
public:
  DEFINE
  {
    DESC (name,    Units of the values and of the options which give values (levels ; range of the palette) : degC hPa dam mm kt g/kg % ... ; auto : the usual units of the parameter ; file or empty : those of the file);
    DESC (scale,   Factor applied to the values of the file (for other conversions));
    DESC (offset,  Added to the values after units.scale);
  }
  std::string name;
  float scale = 1.0f;
  float offset = 0.0f;
};

class OptionsVector : public OptionsBase
{
public:
  DEFINE
  {
    DESC (norm.on,         Show norm field);            
    DESC (density,         Vector density);
    DESC (scale,           Vector scale);

    BLOC (arrow,           Arrow parameters);
    DESC (arrow.on,        Show arrows);                
    DESC (arrow.color,     Color for arrows);
    DESC (arrow.head_size, Vector head size (fraction of the arrow length));
    DESC (arrow.head_min,  Minimum head size in pixels);
    DESC (arrow.ref,       Speed drawn as long as the distance between arrows (0 : maximum of the field));
    DESC_C (arrow.kind, "0 1 2 3", Arrow kind);
    DESC (arrow.fill.on,   Fill arrow);
    DESC (arrow.fixed.on,  Fixed sized arrow);
    DESC (arrow.min,       Vector min value);
    DESC (arrow.width,     Width of the lines of the arrows in pixels (0 : thin lines));
    DESC_C (arrow.position, "tail center", Part of the arrow at the grid point);
    DESC (arrow.calm.on,   Draw a circle instead of the arrow when the wind is calm);
    DESC (arrow.calm.level, Speed under which the wind is calm);
    DESC (arrow.calm.size, Radius of the circle of calm (pixels));

    BLOC (barb,            Barb parameters);
    DESC (barb.on,         Enable barbs);
    DESC (barb.color,      Barbs color);
    DESC (barb.angle,      Barbs angle);
    DESC (barb.shaft,      Shaft length (fraction of the distance between barbs));
    DESC (barb.length,     Barbs length (fraction of the shaft));
    DESC (barb.dleng,      Distance between barbs along the shaft (fraction of the shaft));
    DESC (barb.step,       Speed of a full barb (half barbs for half this speed));
    DESC (barb.circle.level,   Value under which we draw a circle);
    DESC (barb.pennant.step,   Speed of a pennant);
    DESC (barb.pennant.fill.on, Fill the pennants);
    DESC (barb.width,          Width of the lines of the barbs in pixels (0 : thin lines));
    DESC_C (barb.dash, "none off_level off_time", Dashed shaft : none ; off_level : the whole shaft ; off_time : the shaft up to the barbs);

    BLOC (origin,              Marker at the origin of the arrows and barbs);
    DESC_C (origin.marker, "none circle dot", Marker at the origin of the arrows and barbs);
    DESC (origin.size,         Radius of the marker (pixels));

    BLOC (color,               Colours of the arrows and barbs from other values than the speed);
    DESC (color.path,          Field whose values give the colours (one per time step ; same grid as the wind));
    INCLUDE_N (color.units,    Units of these values);
    INCLUDE_N (color.palette,  Palette of these colours (and of observed winds with the colour #00000000));
  }
  struct
  {
    bool on = true;
    float head_size = 0.2f;
    float head_min = 4.0f;
    float ref = 0.0f;
    int kind = 0;
    struct
    {
      bool on = false;
    } fill;
    OptionColor color;
    struct
    {
      bool on = false;
    } fixed;
    float min = 0.0f;
    float width = 0.0f;
    std::string position = "tail";
    struct
    {
      bool on = false;
      float level = 0.5f;
      float size = 4.0f;
    } calm;
  } arrow;
  struct
  {
    bool on = false;
    OptionColor color;
    float angle  = 60.0;
    float shaft  = 0.75;
    float length = 0.35;
    float dleng  = 0.13;
    float step   = 5.0;
    struct
    {
      float level = 1.0f;
    } circle;
    struct
    {
      float step = 25.0;
      struct
      {
        bool on = false;
      } fill;
    } pennant;
    float width = 0.0f;
    std::string dash = "none";
  } barb;
  struct
  {
    std::string marker = "none";
    float size = 3.0f;
  } origin;
  struct
  {
    std::vector<OptionFieldRef> path;
    OptionsPalette palette;
    OptionsUnits units;
  } color;
  struct
  {
    bool on = true;
  } norm;
  float density = 50.0f;
  float scale = 1.0f;
};

class OptionsScalar : public OptionsBase
{
public:
  DEFINE
  {
    DESC (smooth.on,    Smooth scalar fields);
    DESC (wireframe.on, Display field as wireframe);

    BLOC (points,       Points parameters);
    DESC (points.on,    Display field as points);
    DESC (points.size.value,  Field point size);
    DESC (points.size.variable.on,  Variable field point size);
    DESC (points.size.factor.on,  Apply scale factor to point size);

    DESC_C (pack.bits, "8 16 32", Number of bits used to pack field);

    DESC (nearest.on,   Each point takes the value of the nearest grid point (categorical fields));

    DESC (discrete.on,  Plot as a discrete field);
    DESC (discrete.integer.on,    Values are integers);
    DESC (discrete.missing_color, Color for missing values);

    DESC (light.reverse.on,       Reverse light);
    DESC (light.reverse.b,        Reverse light coefficient);
    DESC (light.reverse.c,        Reverse light coefficient);

    DESC (widen.on, Enable region widening);
    DESC (widen.values, Values for regions);
    DESC (widen.radius, Radius for regions);
    DESC (widen.merge.on, Merge other regions);
    DESC (widen.merge.value, Merge value);

    DESC (mask.on, Enable mask);
    DESC (mask.rand.on, Random mask);
    DESC (mask.frames, Apply mask on this number of frames);
    DESC (mask.x, Mask distribution);
    DESC (mask.y, Mask distribution);
    DESC (mask.path, Path);
  }

  struct 
  {
    bool on = false;
  } smooth;
  struct 
  {
    bool on = false;
  } wireframe;
  struct 
  {
    bool on = false;
    struct
    {
      float value = 1.0f;
      struct
      {
        bool on = false;
      } variable;
      struct
      {
        bool on = true;
      } factor;
    } size;
  } points;
  struct
  {
    int bits = 16;
  } pack;
  struct
  {
    bool on = false;
  } nearest;
  struct
  {
    bool on = false;
    struct
    {
      bool on = false;
    } integer;
    OptionColor missing_color = OptionColor (0, 0, 0, 0);
  } discrete;

  struct
  {
    struct
    {
      bool on = false;
      float b = 0.2;
      float c = 15.;
    } reverse;
  } light;

  struct
  {
    bool on = false;
    std::vector<float> values = {0.0f};
    std::vector<int>   radius = {0};
    struct
    {
      bool on = false;
      static float defaultValue () { return +std::numeric_limits<float>::max (); }
      float value = defaultValue ();
    } merge;
  } widen;


  struct
  {
    bool on = false;
    struct
    {
      bool on = false;
    } rand;
    int frames = 100;
    std::vector<float> x = {0.0f, 1.0f};
    std::vector<float> y = {0.0f, 1.0f};
    std::string path;
  } mask;
};

class OptionsMpiview : public OptionsBase
{
public:
  DEFINE
  { 
    DESC (on,    Enable MPI view);
    DESC (path,  Path to MPI distribution field);
    DESC (scale, Displacement scale);
  }

  OptionFieldRef path;
  bool on = false;
  float scale = 0.1f;
};

class OptionsMissing : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,      Enable);
    DESC (value,   Value to be considered as missing);
    DESC (epsilon, Tolerance for missing values);
  }

  bool on = false;
  float value = 0;
  float epsilon = 0;
};

class OptionsVertical : public OptionsBase
{
public:
  DEFINE
  {
    DESC (lat, List of latitudes);
    DESC (lon, List of longitudes);
    DESC (wireframe.on, Enable wireframe mode);
    DESC_H (debug.on, Debug);
    DESC (height.constant.on, Enable constant height);
    DESC (height.constant.levels, Levels for constant height);
    DESC (height.uniform.on, Enable uniform height);
    DESC (height.uniform.dz, Uniform height increment (Earth radii; 0 : top of the wall at height.top));
    DESC (height.level.on, Height of each level from its GRIB level (pressure : standard atmosphere));
    DESC (height.path, Geopotential or height files : one per level);
    DESC (height.factor, Multiply the height fields by this factor to get metres (0 : from the field name));
    DESC (height.exaggeration, Vertical exaggeration of heights in metres (0 : automatic));
    DESC (height.top, Height of the top of the wall with automatic exaggeration (Earth radii));
    DESC (height.ground.path, Ground height or geopotential : points below the ground are hidden);
    DESC (height.surface.path, Surface pressure (Pa) or its logarithm : heights of model and surface levels at each point);
    DESC (rough.on, Follow grid);
  }

  std::vector<float> lat;
  std::vector<float> lon;
  struct
  {
    bool on = false;
  } wireframe;
  struct 
  {
    bool on = false;
  } debug;
  struct
  {
    struct
    {
      std::vector<float> levels;
      bool on = false;
    } constant;
    struct
    {
      float dz = 0.0f;
      bool on = true;
    } uniform;
    struct
    {
      bool on = false;
    } level;
    std::vector<OptionFieldRef> path;
    float factor = 0.0f;
    float exaggeration = 0.0f;
    float top = 0.1f;
    struct
    {
      OptionFieldRef path;
    } ground;
    struct
    {
      OptionFieldRef path;
    } surface;
  } height;
  struct
  {
    bool on = false;
  } rough;
};

class OptionsHiLoSide : public OptionsBase
{
public:
  static float defaultMin () { return -std::numeric_limits<float>::max (); }
  static float defaultMax () { return +std::numeric_limits<float>::max (); }
  OptionsHiLoSide (const std::string & t) : text (t) {}
  DEFINE
  {
    DESC (on,    Display them);
    DESC (text,  Letter);
    DESC (color, Color of the letter and of the value (#00000000 : that of the font));
    DESC (min,   Not displayed when the value is below this one);
    DESC (max,   Not displayed when the value is above this one);
  }
  bool on = true;
  std::string text;
  OptionColor color = OptionColor (0, 0, 0, 0);
  float min = defaultMin ();
  float max = defaultMax ();
};

class OptionsFieldHiLo : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,             Display low & high);
    DESC (radius,         High/low radius in degrees);
    DESC_C (type, "letter value both", What is written : letter ; value ; both (the value under the letter));
    DESC (format,         Format to print values);
    DESC_R (value.size, 0.1, 10, Size of the value under a letter (fraction of the size of the letter));
    INCLUDE_N (hi,        Highs);
    INCLUDE_N (lo,        Lows);
    INCLUDE (font);
    DESC (collision.on,   Hide labels which overlap a label drawn before);
  }
  bool on = false;
  std::string type = "letter";
  OptionNumberFormat format = std::string ("%.1f");
  struct
  {
    float size = 0.7f;
  } value;
  OptionsHiLoSide hi = OptionsHiLoSide ("H"), lo = OptionsHiLoSide ("L");
  OptionsFont font = OptionsFont (0.03125f);  // 3D labels : 25 pixels at 800 pixels
  float radius = 10.0f;
  struct
  {
    bool on = false;
  } collision;
};

class OptionsFieldStyle : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,    Apply the whole style of the parameter : type ; units ; levels ; palette (off : the palette only ; see user_pref.on));
    DESC (name,  Name of a style of styles.json (empty : chosen from the parameter and the level));
  }
  bool on = false;
  std::string name;
};

class OptionsFieldValues : public OptionsBase
{
public:
  static float defaultMin () { return -std::numeric_limits<float>::max (); }
  static float defaultMax () { return +std::numeric_limits<float>::max (); }
  DEFINE
  {
    DESC (on,              Write the values of the field at grid points);
    DESC_R (density, 1, 1000, Number of values over the height of the window (whatever the zoom));
    DESC_R (step, 0, 1000000, Write one row in step and one point in step along the rows (0 : from density));
    DESC (format,          Format to print values);
    DESC (scale,           Scale for the values written);
    DESC (offset,          Offset for the values written (added after the scale));
    DESC (min,             Values below this one are not written (after scale and offset));
    DESC (max,             Values above this one are not written (after scale and offset));
    INCLUDE (font);
    DESC (collision.on,    Hide values which overlap a value written before);
    DESC (text.on,         Write the values (off : markers only));
    BLOC (marker,          Marker at each point);
    DESC (marker.on,       Draw a marker at each point; the value is written above);
    DESC (marker.symbol,   Marker : a character of the font);
    DESC (marker.size,     Font size of the marker (fraction of the window height));
    DESC (marker.color,    Marker color);
  }
  bool on = false;
  float density = 15.0f;
  int step = 0;
  OptionNumberFormat format = std::string ("%.1f");
  float scale = 1.0f;
  float offset = 0.0f;
  float min = defaultMin ();
  float max = defaultMax ();
  OptionsFont font = OptionsFont (0.025f);  // 20 pixels at 800 pixels
  struct
  {
    bool on = true;
  } collision;
  struct
  {
    bool on = true;
  } text;
  struct
  {
    bool on = false;
    std::string symbol = "•";
    float size = 0.03f;
    OptionColor color;
  } marker;
};

class OptionsField : public OptionsBase
{
public:
  DEFINE
  {
    DESC_C (type, "SCALAR VECTOR STREAM PARTICLE CONTOUR ISOFILL VERTICAL", Field type);
    DESC (visible.on,          Field is visible);
    DESC (user_pref.on,        Take the palette of the parameter : saved by the user or from styles.json or from glGrib.db);
    INCLUDE_N (style,          Ready-made style);
    DESC (path,                List of GRIB files);                    
    DESC (scale,               Scales to be applied to fields);        
    DESC (no_value_pointer.on, Do not keep field values in memory);    
    DESC (diff.on,             Show the difference path[slot] - path[slot+1] : first path minus second (u and v pairs for vector types));
    DESC (light.on,            Field darkened by the scene light);

    INCLUDE_N (hilo,           High & low values);

    INCLUDE_N (values, Values written at grid points);

    INCLUDE_N (palette, Field palette);

    INCLUDE (scalar);
    INCLUDE (vector);
    INCLUDE (contour);
    INCLUDE (isofill);
    INCLUDE (stream);
    INCLUDE (particle);
    INCLUDE (vertical);

    INCLUDE_N (geometry,   Geometry options);
    INCLUDE_N (mpiview,    MPI distribution parameters);
    DESC (fatal.on,        Fatal error if field fails to be created);

    INCLUDE_N (missing,    Handle some values as missing);
    INCLUDE_N (units,      Units of the values);

    DESC (slot,            Field slot);
  }
  std::set<std::string> seen;

  struct
  {
    bool on = true;
  } visible;

  OptionsFieldHiLo hilo;

  OptionsFieldValues values;

  OptionFieldType type = "SCALAR";
  struct
  {
    bool on = true;
  } user_pref;
  OptionsFieldStyle style;
  struct
  {
    bool on = true;
  } light;
  std::vector<OptionFieldRef> path;
  OptionScale scale = 1.001f;  // Above the landscape (1.0)
  struct
  {
    bool on = false;
  } no_value_pointer;
  struct
  {
    bool on = false;
  } diff;
  OptionsPalette palette;
  OptionsScalar scalar;
  OptionsVector vector;
  OptionsContour contour;
  OptionsIsofill isofill;
  OptionsStream stream;
  OptionsParticle particle;
  OptionsVertical vertical;
  bool parseUnseen (const char *);
  OptionsGeometry geometry;
  OptionsMpiview mpiview;
  OptionsMissing missing;
  OptionsUnits units;

  struct
  {
    bool on = false;
  } fatal;

  float slot = 0.0f;
};


class OptionsTicksSide : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Enable side);
    DESC_R (dlon, 1e-3, 360, Longitude interval);
    DESC_R (dlat, 1e-3, 180, Latitude interval);
    DESC (nswe.on, North/South/West/East labels instead of +/-);
  }
  bool on = true;
  float dlon = 10.0f;
  float dlat = 10.0f;
  struct
  {
    bool on = false;
  } nswe;
};

class OptionsTicks : public OptionsBase
{
public:
  DEFINE
  {
    DESC (visible.on,              Ticks are visible);

    BLOC (lines,                   Line options);
    DESC (lines.on,                Display ticks);
    DESC (lines.color,             Tick color);
    DESC (lines.length,            Tick length);
    DESC (lines.width,             Tick width);
    DESC_C (lines.kind, "0 1",     Tick kind);

    BLOC (labels,                  Tick labels options);
    DESC (labels.on,               Display tick labels);
    DESC (labels.format,           Format (printf) of tick labels : one conversion e f g E F G a A);
    INCLUDE (labels.font);

    BLOC (frame,                   Window frame);
    DESC (frame.on,                Enable frame);
    DESC (frame.width,             Frame width);
    DESC (frame.color,             Frame color);

    INCLUDE (N);
    INCLUDE (S);
    INCLUDE (W);
    INCLUDE (E);
  }
  struct
  {
    bool on = true;
  } visible;

  struct 
  {
    bool on = false;
    OptionsFont font = OptionsFont (0.02f);
    OptionNumberFormat format = "%.0f";
  } labels;
  struct
  {
    bool on = false;
    float width = 0.01f;
    OptionColor color = OptionColor (255,   0,   0);
  } frame;
  struct
  {
    bool on = false;
    OptionColor color = OptionColor (255, 255, 255);
    float length = 0.025f;
    float width  = 0.010f;
    int kind     = 0;
  } lines;
  OptionsTicksSide N, S, W, E;
};

class OptionsGrid : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,                Display grid);
    DESC (visible.on,        Grid is visible);
    DESC_R (resolution, 2, 1800, Grid resolution : number of latitude bands (if dlat or dlon is 0));
    DESC_R (dlat, 0, 90,     Latitude interval in degrees : parallels at multiples of dlat (0 : use resolution));
    DESC_R (dlon, 0, 180,    Longitude interval in degrees : meridians at multiples of dlon (0 : use resolution));
    DESC_R (interval, 1, 1800,   Interval between non dashed lines);
    DESC_R (dash_length, 1e-3, 360, Dash length in degrees);
    DESC_R (points, 2, 100000,   Number of points along a parallel);
    DESC (color,             Grid color);
    DESC (scale,             Grid scale);

    BLOC (labels,            Grid labels);
    DESC (labels.on,         Enable labels);
    DESC (labels.lon,        Longitude of latitude labels);
    DESC (labels.lat,        Latitude of longitude labels);
    DESC (labels.angle,      Angle of labels);
    DESC (labels.format,     Format (printf) of labels : one conversion e f g E F G a A);
    DESC (labels.nswe.on,    North/South/West/East labels instead of +/-);
    INCLUDE (labels.font);
    DESC (labels.collision.on, Hide labels which overlap a label drawn before);
  }

  struct
  {
    bool on = true;
  } visible;
  int resolution = 9;
  float dlat = 0.0f;
  float dlon = 0.0f;
  int points = 200;
  int interval = 2;
  float dash_length = 4.0f;
  OptionColor color = OptionColor (0, 255, 0);
  bool on = false;
  OptionScale scale = 1.005;
  struct 
  {
    bool on = false;
    OptionLongitude lon = 0.0f;
    OptionLatitude lat = 0.0f;
    float angle = 0.0f;
    OptionNumberFormat format = "%+4.0f";
    struct
    {
      bool on = false;
    } nswe;
    OptionsFont font = OptionsFont (0.03125f);  // 3D labels : 25 pixels at 800 pixels
    struct
    {
      bool on = false;
    } collision;
  } labels;
};

class OptionsLandLayer : public OptionsBase
{
public:
  OptionsLandLayer (const std::string & _path, float _scale, const OptionColor & _color)
                           :  path (_path), scale (_scale), color (_color) {}
  DEFINE
  {
    DESC (on,                 Enable);
    DESC (selector,           Shape selection);
    DESC (path,               Path to coastlines);
    DESC (subdivision.angle,  Angle max for subdivision);
    DESC (subdivision.on,     Enable subdivision);
    DESC (scale,              Scale);
    DESC (color,              Land color);
    DESC_H (debug.on,         Debug);
  }
  std::string selector = "";
  OptionPath path      = "coastlines/shp/GSHHS_c_L1.shp";
  OptionScale scale    = 1.0f;
  struct
  {
    float angle        = 1.0f;
    bool on            = true;
  } subdivision;
  OptionColor color = OptionColor ("#ffe2ab");
  struct
  {
    bool on            = false;
  } debug;
  bool on              = true;
};

class OptionsLand : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Enable land);
    DESC (visible.on,  Land is visible);
    INCLUDE   (layers[0]);
    INCLUDE_H (layers[1]);
    INCLUDE_H (layers[2]);
    INCLUDE_H (layers[3]);
  }
  
  bool on = false;

  struct
  {
    bool on = true;
  } visible;

  std::vector<OptionsLandLayer> layers = 
  {
    OptionsLandLayer ("coastlines/shp/GSHHS_c_L1.shp", 1.000f, OptionColor ("#ffe2ab")),
    OptionsLandLayer ("coastlines/shp/GSHHS_c_L2.shp", 1.001f, OptionColor ("#0000ff")),
    OptionsLandLayer ("coastlines/shp/GSHHS_c_L3.shp", 1.002f, OptionColor ("#ffe2ab")),
    OptionsLandLayer ("coastlines/shp/GSHHS_c_L5.shp", 1.000f, OptionColor ("#ffe2ab")) 
  };

};

class OptionsLandscapePosition : public OptionsBase
{
public:
  DEFINE
  {
    DESC (lon1,       First longitude of display);
    DESC (lon2,       Last longitude of display);
    DESC (lat1,       First latitude of display);
    DESC (lat2,       Last latitude of display);
  }
  float lon1 = -180.0f, lon2 = +180.0f, lat1 = -90.0f, lat2 = +90.0f;
};

class OptionsLandscape : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,                  Enable landscape);
    DESC (visible.on,          Landscape is visible);
    DESC_C (projection, "LONLAT WEBMERCATOR", Projection of the landscape image);
    DESC (flat.on,             Make Earth flat (no relief));
    DESC (path,                Path to landscape image (JPEG, PNG or BMP));
 
    BLOC (grid,                Landscape geometry);
    DESC (grid.path,           Take geometry from this file);
    DESC (grid.number_of_latitudes, Number of latitudes);
    DESC (wireframe.on,        Draw landscape in wireframe mode);
    DESC (scale,               Scale);
    DESC (color,               Color of the landscape when uniform.on is set);
    DESC (uniform.on,          Draw the landscape in landscape.color instead of the image (implied by landscape.color));
    INCLUDE (lonlat.position);
    INCLUDE (geometry);
    DESC_C (format, "AUTO RGB RGBA", Channels of the landscape image : AUTO (from the file) or RGB (no alpha) or RGBA);
  }

  struct
  {
    bool on = true;
  } visible;
  OptionLandscapeProjection projection = "LONLAT";
  std::string path  = "landscape/Whole_world_-_land_and_oceans_08000.jpg";
  struct
  {
    std::string path = "";
    int number_of_latitudes  = 500;
  } grid;
  struct
  {
    bool on = false;
  } wireframe;
  bool on = false;
  struct
  {
    bool on = false;
  } flat;
  struct
  {
    OptionsLandscapePosition position;
  } lonlat;
  OptionsGeometry geometry;
  OptionScale scale = 1.0f;
  OptionColor color = OptionColor ("#00000000");
  struct
  {
    bool on = false;
  } uniform;
  std::string format = "AUTO";
};

class OptionsLines : public OptionsBase
{
public:
  OptionsLines () {}
  OptionsLines (const std::string & p, const std::string & f) : path (p), format (f) {}
  DEFINE
  {
    DESC (visible.on,         Lines are visible);
    DESC (path,               Path to lines file);
    DESC_C (resolution, "path c l i h f auto", Resolution of GSHHG/WDBII lines : path = the file of path; c l i h f = that letter in the file name of path; auto = chosen from the size of a pixel);
    DESC (color,              Line color);
    DESC (scale,              Radius of the lines on the globe (1 = surface));
    DESC_C (format, "gshhg shapeline geojson text auto", Input format : GSHHG binary file ; shapefile ; GeoJSON ; text (a longitude and a latitude per line) ; auto = from the extension of the file (.shp .geojson .json .b ; text otherwise));
    DESC (selector,           SQL condition on the attributes of a shapefile (.dbf) or on the properties of a GeoJSON file);
    DESC (latmin,             Keep the points north of this latitude);
    DESC (latmax,             Keep the points south of this latitude);
    DESC (lonmin,             Keep the points east of this longitude (lonmin = lonmax : all longitudes));
    DESC (lonmax,             Keep the points west of this longitude (lonmin > lonmax : box across 180));
    DESC (fit.on,             Restrict the lines to the lat/lon domain of the fields displayed);
    DESC_R (fit.margin, 0, 90, Margin around the domain of the fields in degrees);
    DESC (width,              Line width in pixels (0 : thin lines));
    DESC (dash.patterns,      Dash pattern : a character equal to the first one is drawn (as --field[i].contour.patterns));
    DESC (dash.length,        Length of the dash pattern in pixels);
  }
  struct
  {
    bool on = true;
  } visible;
  struct
  {
    bool on = false;
    float margin = 2.0f;
  } fit;
  std::string selector;
  std::string path;
  std::string resolution = "path";
  std::string format = "gshhg";
  OptionColor color;
  OptionScale scale = 1.005;
  float latmin = -90.0f, latmax = 90.0f, lonmin = 0.0f, lonmax = 0.0f;
  float width = 0.0f;
  struct
  {
    std::string patterns;
    float length = 10.0f;
  } dash;
};

class OptionsOffscreen : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,       Run in offline mode);
    DESC_R (frames, 0, 1e9, Number of frames to issue in offline mode (0 : the whole timeline of the travelling and the interpolation));
    DESC (format,   PNG format output);
    DESC (metadata.on, Write the author and the time in the PNG files);
  }
  bool on  = false;
  int  frames  = 1;
  std::string format = "snapshot_%N.png";
  struct
  {
    bool on = true;
  } metadata;
};

class OptionsRender : public OptionsBase
{
public:
  DEFINE
  {
    DESC_R (width,  1, 32768,    Window width);
    DESC_R (height, 1, 32768,    Window height);
    DESC (statistics.on,         Issue statistics when window is closed);
    DESC (antialiasing.on,       Enable antialiasing);
    DESC (antialiasing.samples,  Samples for antialiasing);
    DESC (title,                 Window title);
    DESC (debug.on,              Enable OpenGL debugging);
    DESC (opengl.version,        OpenGL version);
    INCLUDE (offscreen);
    DESC (info.on,               Show hardware info);

    BLOC (position,              Window position);
    DESC (position.x,            Window x position);
    DESC (position.y,            Window y position);

    BLOC (fullscreen,            Fullscreen window);
    DESC (fullscreen.on,         Window in fullscreen mode);
    DESC (fullscreen.x.on,       Window in fullscreen mode in X direction);
    DESC (fullscreen.y.on,       Window in fullscreen mode in Y direction);
    DESC_C (backend, "auto glfw egl", Backend : glfw for windows or egl for offscreen rendering or auto);
    DESC (egl.gbm.on,            Enable gbm);
    DESC (egl.gbm.path,          Path to gbm device);
    DESC (egl.device,            Device rank);
  }
  int     width   = 800;
  int     height  = 800;
  struct
  {
    int x = -1, y = -1;
  } position;
  struct
  {
    bool on = true;
    int samples = 4;
  } antialiasing;
  struct
  {
    bool on = false;
  } statistics;
  std::string  title  = "";
  struct
  {
    bool on = false;
  } debug;
  struct
  {
    float version = 4.5;
  } opengl;
  OptionsOffscreen offscreen;
  struct
  {
    bool on = false;
  } info;
  struct
  {
    bool on = false;
    struct
    {
      bool on = false;
    } x;
    struct
    {
      bool on = false;
    } y;
  } fullscreen;

  // auto : glfw for windows, egl for offscreen rendering or without display,
  // among the backends compiled in
  std::string backend = "auto";
  struct
  {
    struct
    {
      bool on = false;
      OptionPath path = "/dev/dri/renderD128";
    } gbm;
    int device = -1;
  } egl;
};

class OptionsLight : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,                Enable light);
    DESC (date_from_grib.on, Calculate light position from GRIB date);
    DESC (lon,               Light longitude);
    DESC (lat,               Light latitude);
    DESC (date,              Date for sunlight position);
    DESC_R (night, 0, 1,     Fraction of light during the night);
    DESC_R (twilight, 0, 180, Width of the day/night boundary in degrees (0 : Lambert shading));
   
    BLOC (rotate,            Control light rotation (a date of the light overrides it));
    DESC (rotate.on,         Make sunlight move westward (overridden by date and date_from_grib));
    DESC (rotate.rate,       Rate of rotation : angle/frame);
  }
  OptionDate date;
  bool   on  = false;
  struct
  {
    bool on = false;
  } date_from_grib;
  struct
  {
    bool on = false;
    float rate = 1.0f;
  } rotate;
  OptionLongitude lon  = 0.0f;
  OptionLatitude  lat  = 0.0f;
  float  night = 0.1f;
  float  twilight = 0.0f;
};

class OptionsPosition : public OptionsBase
{
public:
  DEFINE
  {
    DESC (lon,            Longitude);
    DESC (lat,            Latitude);
    DESC_R (fov, 0, 180,   Field of view (0 : keep the field of view of the view));
  }
  OptionLongitude  lon  = 0.0f;
  OptionLatitude   lat  = 0.0f;
  float  fov  = 0.0f;
};

class OptionsTravelling : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,             Enable travelling on the great circle from pos1 to pos2 (overrides lon_at_hour and rotate_earth)); 
    DESC_R (frames, 1, 1e9, Number of frames);
    DESC (ease.on,        Start and stop slowly (smoothstep));
    INCLUDE (pos1);
    INCLUDE (pos2);
  }
  bool   on     = false;
  int    frames = 100;
  struct
  {
    bool on = false;
  } ease;
  OptionsPosition pos1;
  OptionsPosition pos2;
};

class OptionsInterpolation : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,             Enable interpolation);
    DESC_R (frames, 1, 1e9, Number of frames);
  }
  bool on = false;
  int frames = 10;
};

class OptionsImage : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,            Enable image display);
    DESC (path,          Path to image);
    DESC (x0,            Left abscissa);
    DESC (y0,            Lower ordinate);
    DESC (x1,            Right abscissa);
    DESC (y1,            Upper ordinate);
    DESC_C (align, "C N S W E NE SE NW SW", Alignment of the picture inside the box x0..y1 (aspect ratio kept); empty : stretched);
  }  
  bool on = false;
  OptionPath path;
  float x0 = 0.0, x1 = 1.0, y0 = 0.0, y1 = 1.0;
  std::string align;
};

class OptionsText : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,             Enable text);
    DESC (s,              Strings to be displayed);
    DESC (x,              Coordinates of strings : x in window heights from the side given by side);
    DESC (y,              Coordinates of strings : y from 0 at the bottom to 1 at the top);
    DESC_C (a, "C N S W E NE SE NW SW", Text alignment);
    DESC_C (side, "LEFT RIGHT", Side of the window x refers to : RIGHT for x from 1 - width / height to 1 or LEFT for x from 0 to width / height);
    INCLUDE (font);
  }
  bool on = false;
  std::vector<std::string> s;
  std::vector<float> x;
  std::vector<float> y;
  std::vector<std::string> a;
  std::string side = "RIGHT";
  OptionsFont font;
};

class OptionsDate : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display date);
    DESC (x,  Coordinates);
    DESC (y,  Coordinates);
    DESC_C (a, "C N S W E NE SE NW SW", Alignment);
    DESC_C (side, "LEFT RIGHT", Side of the window x refers to : RIGHT for x from 1 - width / height to 1 or LEFT for x from 0 to width / height);
    DESC (format, Format of the date (strftime));
    INCLUDE (font);
  }
  bool on = false;
  float x = 1.0f;
  float y = 0.0f;
  std::string a = "SE";
  std::string side = "RIGHT";
  std::string format = "%Y/%m/%d_%H:%M:%S";
  OptionsFont font;
};

class OptionsTitle : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Enable title);
    DESC (x,  Coordinates);
    DESC (y,  Coordinates);
    DESC_C (a, "C N S W E NE SE NW SW", Alignment);
    DESC_C (side, "LEFT RIGHT", Side of the window x refers to : RIGHT for x from 1 - width / height to 1 or LEFT for x from 0 to width / height);
    INCLUDE (font);
    DESC (text, Title);
  }
  bool on = false;
  float x = 0.;
  float y = 0.99;  // Margin above the capitals
  std::string a = "NW";
  std::string side = "LEFT";
  std::string text = "";
  OptionsFont font = OptionsFont (0.035f);  // Clear of the colour bar labels
};

class OptionsScene : public OptionsBase
{
public:
  DEFINE
  {
    DESC_R (lon_at_hour, -1, 24, Set longitude at solar time (-1 : off; overridden by travelling; overrides rotate_earth));

    BLOC (rotate_earth,        Earth rotation control);
    DESC (rotate_earth.on,     Make earth rotate eastward (overridden by travelling and lon_at_hour));
    DESC (rotate_earth.rate,   Rate of rotation : angle/frame);

    DESC_R (fps, 0, 1000,      In a window : frames of the animations per second (0 : one per frame displayed));

    INCLUDE_N (light,          Light options);
    INCLUDE_N (travelling,     Travelling options);
    INCLUDE_N (interpolation,  Interpolation options);
    INCLUDE_N (text,           Text options);
    INCLUDE_N (image,          Image options);
    INCLUDE_N (date,           Date options);
    INCLUDE_N (title,          Title options);

    DESC (select.field_rank, Rank of field to select);

    DESC (center.on, Center on first field);
    DESC (center.gridpoint, Rank of grid point to set focus on);

    DESC (background, Colour of the window outside of the map and where nothing is drawn (the opacity is not used));

    DESC (test.on,   Draw a test triangle with the TEST shaders (debugging aid));
  }
  struct
  {
    bool on  = false;
    float rate = 1.0f;
  } rotate_earth;
  float   lon_at_hour = -1.0f;
  float   fps = 0.0f;
  OptionsLight light;  
  OptionsTravelling travelling;
  OptionsInterpolation interpolation;
  OptionsDate date;
  OptionsText text;
  OptionsImage image;
  OptionsTitle title;
  struct
  {
    int field_rank = 0;
  } select;
  struct
  {
    bool on = false;
    int gridpoint = -1;
  } center;
  OptionColor background = OptionColor (0, 0, 0);
  struct
  {
    bool on = false;
  } test;
};

class OptionsClip : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,            Clip the view to the viewport rectangle);
    DESC_H (dlon,        Obsolete and ignored);
    DESC (dlat,          Lat/lon and Mercator : distance in latitude from the poles where the map stops);
    DESC (polar,         Polar projections and LAMBERT : latitude in the other hemisphere where the map stops; LAMBERT_AZIMUTHAL : the same distance from the centre);
    DESC (xmin,          Min viewport x coordinate (fraction of the window width));
    DESC (xmax,          Max viewport x coordinate (fraction of the window width));
    DESC (ymin,          Min viewport y coordinate (fraction of the window height));
    DESC (ymax,          Max viewport y coordinate (fraction of the window height));
  }
  float dlon = 10.0f;
  float dlat =  5.0f;
  float polar = 60.0f;
  float xmin = 0.0f, xmax = 1.0f, ymin = 0.0f, ymax = 1.0f;
  bool on = true;
};

class OptionsView : public OptionsBase
{
public:
  DEFINE
  {
    DESC_C (projection, "XYZ LATLON MERCATOR POLAR_NORTH POLAR_SOUTH MOLLWEIDE ROBINSON COLLIGNON BONNE LAMBERT LAMBERT_AZIMUTHAL", Projection);
    DESC_C (transformation, "PERSPECTIVE ORTHOGRAPHIC", Perspective or orthographic);
    DESC (lon,                Longitude of the centre of the view);
    DESC (lat,                Latitude of the centre of the view);
    DESC (roll,               Camera roll);
    DESC (pitch,              Camera pitch);
    DESC (yaw,                Camera yaw);
    DESC (fov,                Camera field of view; also sets the scale of plane projections);
    DESC (distance,           Camera distance; also sets the scale of plane projections);
    DESC (center.on,          Center view);
    DESC (meridian.on,        Plane projections : use a fixed central meridian);
    DESC (meridian.lon,       Plane projections : central meridian; it points downwards from the pole in polar projections);

    DESC (parallels.on,       LAMBERT BONNE LAMBERT_AZIMUTHAL : use fixed standard parallels (otherwise the latitude of the view when the projection is chosen));
    DESC (parallels.lat1,     First standard parallel; latitude of the centre for LAMBERT_AZIMUTHAL);
    DESC (parallels.lat2,     LAMBERT : second standard parallel (the same as the first one : tangent cone));

    INCLUDE_N (clip,          Clipping options);

    BLOC (zoom,               Zoom options);
    DESC (zoom.on,            Enable zoom with Schmidt transform);
    DESC (zoom.lon,           Longitude of zoom);
    DESC (zoom.lat,           Latitude of zoom);
    DESC (zoom.stretch,       Stretching factor);

    DESC (trans.on,           Enable transformation matrix);
    DESC (trans.matrix,       Transformation matrix values);
  }
  OptionProjection projection = "XYZ";
  OptionTransformation transformation = "PERSPECTIVE";
  float  distance  = 6.0; 
  OptionLatitude  lat       = 0.0; 
  OptionLongitude lon       = 0.0; 
  OptionAngle     roll      = 0.0;
  OptionAngle     pitch     = 0.0;
  OptionAngle     yaw       = 0.0;
  OptionAngle     fov       = 20.;
  struct
  {
    bool on = true;
  } center;
  struct
  {
    bool on = false;
    OptionLongitude lon = 0.0f;
  } meridian;
  struct
  {
    bool on = false;
    OptionLatitude lat1 = 45.0f;
    OptionLatitude lat2 = 45.0f;
  } parallels;
  struct
  {
    bool on = false;
    OptionLongitude lon = 2.0f;
    OptionLatitude  lat = 46.7f;
    float stretch = 0.5f;
  } zoom;
  struct
  {
    bool on = false;
    std::vector<float> matrix;
  } trans;
  OptionsClip clip;
};


class OptionsColorbar : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Activate colorbar);
    INCLUDE_N (font,     Font options);
 
    BLOC (levels,        Colorbar levels);
    DESC (levels.number, Colorbar number of levels);
    DESC (levels.values, Colorbar level values);
    DESC (format, Format (printf) of the numbers : one conversion e f g E F G a A);
    DESC (frame.on,      Draw a frame around the colorbar);
    DESC (frame.color,   Colorbar frame color);
    DESC (frame.width,   Colorbar frame width (fraction of the window height));
    DESC (background,    Colour under the patterns and symbols of an ISOFILL field (isofill.pattern.on or isofill.symbol.on));

    DESC (field_rank,     Rank of the field shown (-1 : the selected field or observations));
    DESC (geopoints_rank, Rank of the observations shown (-1 : field_rank is used));
    DESC_C (type,        "bar boxes", bar = a bar with numbers ; boxes = a box and a text for each class);
    DESC_C (direction,   "vertical horizontal", Direction of the bar or of the row of boxes);
    DESC_C (side,        "left right", Edge of the window from which xmin and xmax are counted);

    BLOC (labels,        Texts of the classes);
    DESC (labels.list,   Texts of the classes from the lowest one (empty : numbers));

    BLOC (boxes,         Boxes (type boxes));
    DESC (boxes.columns, Number of columns (0 : one if vertical ; one for each class if horizontal));

    BLOC (title,         Title of the colorbar);
    DESC (title.on,      Write a title);
    DESC (title.text,    Text of the title (empty : name and units));
    DESC (title.scale,   Size of the title relative to the numbers);

    BLOC (histogram,     Number of values in each class);
    DESC (histogram.on,  Draw a histogram along the bar : number of grid points or of observations in each class);
    DESC (histogram.size, Size of the highest column (fraction of the window height));

    BLOC (panel,         Panel under the colorbar and its texts);
    DESC (panel.on,      Draw the panel);
    DESC (panel.color,   Colour of the panel);
   
    BLOC (position,      Colorbar position (fractions of the window height) ; if not given it depends on type and direction);
    DESC (position.xmin, Colorbar xmin);
    DESC (position.xmax, Colorbar xmax); 
    DESC (position.ymin, Colorbar ymin); 
    DESC (position.ymax, Colorbar ymax);
  }
  OptionsColorbar () = default;
  OptionsColorbar (int _field_rank, const std::string & _side) : field_rank (_field_rank), side (_side) {}
  bool on = false;
  int field_rank = -1;
  int geopoints_rank = -1;
  std::string type = "bar";
  std::string direction = "vertical";
  std::string side = "left";
  struct
  {
    std::vector<std::string> list;
  } labels;
  struct
  {
    int columns = 0;
  } boxes;
  struct
  {
    bool on = false;
    std::string text = "";
    float scale = 1.0f;
  } title;
  struct
  {
    bool on = false;
    float size = 0.08f;
  } histogram;
  struct
  {
    bool on = false;
    OptionColor color = OptionColor (0, 0, 0, 160);
  } panel;
  OptionsFont font = OptionsFont ("fonts/dejavu-sans.sdf.txt", 0.02f);
  OptionNumberFormat format = "%6.4g";
  struct
  {
    bool on = false;
    OptionColor color = OptionColor (255, 255, 255);
    float width = 0.002f;
  } frame;
  OptionColor background = OptionColor (255, 255, 255);
  struct
  {
    int number = 11;
    std::vector<float> values;
  } levels;
  struct position
  {
    float xmin = 0.08;
    float xmax = 0.18; 
    float ymin = 0.05; 
    float ymax = 0.95;
  } position;
};

class OptionsMapscale : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Activate mapscale);

    INCLUDE_N (font, Font options);

    BLOC (position,      Mapscale position);
    DESC (position.xmin, Mapscale xmin);
    DESC (position.xmax, Mapscale xmax);
    DESC (position.ymin, Mapscale ymin);
    DESC (position.ymax, Mapscale ymax);

    DESC (color1, First color);
    DESC (color2, Second color);
  }
  bool on = false;
  OptionsFont font = OptionsFont ("fonts/dejavu-sans.sdf.txt", 0.02f);
  OptionColor color1 = OptionColor (255, 255, 255);
  OptionColor color2 = OptionColor ( 80,  80,  80);
  struct position
  {
    float xmin = 0.05;
    float xmax = 0.25;
    float ymin = 0.05;
    float ymax = 0.07;
  } position;
};

class OptionsSection : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Draw a vertical section in a panel over the map : distance along the section and pressure or height);
    DESC (field_rank, Rank of the field of type VERTICAL (-1 : the selected field or the first one of this type));

    INCLUDE_N (font, Font options);

    BLOC (position,      Position of the panel in heights of the window);
    DESC (position.xmin, Panel xmin);
    DESC (position.xmax, Panel xmax (0 : right edge of the window));
    DESC (position.ymin, Panel ymin);
    DESC (position.ymax, Panel ymax);

    BLOC (x,             Horizontal axis);
    DESC_C (x.axis, "distance lonlat", Labels : distance from the beginning (km) ; or longitude and latitude);
    DESC_R (x.interval, 0, 1e5, Distance between two labels in km (0 : automatic));

    BLOC (y,             Vertical axis);
    DESC_C (y.axis, "auto pressure height", Pressure on a logarithmic scale ; or height ; auto : pressure for pressure and model levels);
    DESC (y.bottom,      Bottom of the axis (hPa or km ; bottom = top : automatic));
    DESC (y.top,         Top of the axis (hPa or km));
    DESC (y.levels,      Values written on the axis (hPa or km));

    BLOC (grid,          Lines at the labels);
    DESC (grid.on,       Draw the lines);
    DESC (grid.color,    Color of the lines);

    BLOC (title,         Title of the panel);
    DESC (title.on,      Write a title);
    DESC (title.text,    Text of the title (empty : name and units of the field));

    BLOC (path,          Path of the section on the map);
    DESC (path.on,       Draw the path);
    DESC (path.color,    Color of the path);
    DESC_R (path.width, 0.5, 100, Width of the path in pixels);

    DESC (background,    Color of the panel);
    DESC (frame.color,   Color of the frame and of the marks);
    DESC (ground.color,  Color of the ground (field.vertical.height : ground.path ; surface.path ; or the relief));
  }
  bool on = false;
  int field_rank = -1;
  OptionsFont font = blackFont ();
  struct
  {
    float xmin = 0.20f, xmax = 0.0f, ymin = 0.02f, ymax = 0.40f;
  } position;
  struct
  {
    std::string axis = "distance";
    float interval = 0.0f;
  } x;
  struct
  {
    std::string axis = "auto";
    float bottom = 0.0f, top = 0.0f;
    std::vector<float> levels;
  } y;
  struct
  {
    bool on = true;
    OptionColor color = OptionColor (0, 0, 0, 60);
  } grid;
  struct
  {
    bool on = true;
    std::string text;
  } title;
  struct
  {
    bool on = true;
    OptionColor color = OptionColor (255, 0, 0);
    float width = 3.0f;
  } path;
  OptionColor background = OptionColor (255, 255, 255);
  struct
  {
    OptionColor color = OptionColor (0, 0, 0);
  } frame;
  struct
  {
    OptionColor color = OptionColor (140, 120, 100);
  } ground;
private:
  static OptionsFont blackFont ()
  {
    OptionsFont f (0.02f);
    f.color.foreground = OptionColor (0, 0, 0);
    return f;
  }
};

class OptionsOutline : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Draw the outline of the map : edge of the projection ; on the globe the horizon);
    DESC (visible.on, Outline is visible);
    DESC (color, Color of the outline);
    DESC_R (width, 0.5, 100, Width of the outline in pixels);
    DESC (scale, Radius of the sphere whose horizon is drawn on the globe (1 = surface));
  }
  struct
  {
    bool on = true;
  } visible;
  bool on = false;
  OptionColor color = OptionColor (0, 0, 0);
  float width = 2.0f;
  OptionScale scale = 1.0;
};

class OptionsArrowKey : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Show the reference arrow of the first vector field drawn with arrows);
    DESC (units, Units written after the reference speed);
    DESC (color, Color of the reference arrow);
    DESC (background, Color of the box behind the reference arrow);

    INCLUDE_N (font, Font options);

    BLOC (position,   Position of the right end of the arrow);
    DESC (position.x, Position of the right end of the arrow (x));
    DESC (position.y, Position of the right end of the arrow (y));
  }
  OptionsArrowKey ()
  {
    font.color.foreground = OptionColor (0, 0, 0, 255);
  }
  bool on = false;
  std::string units = "";
  OptionColor color = OptionColor (0, 0, 0);
  OptionColor background = OptionColor (255, 255, 255, 255);
  OptionsFont font = OptionsFont ("fonts/16.bmp", 0.02f);
  struct position
  {
    float x = 0.95;
    float y = 0.05;
  } position;
};

class OptionsRivers : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display rivers);
    DESC (levels, WDBII classes of the rivers to draw (empty : all));
    INCLUDE (lines);
  }
  bool on = false;
  std::vector<int> levels;
  OptionsLines lines = OptionsLines ("coastlines/gshhg/WDBII_bin/wdb_rivers_h.b", "gshhg");
};

class OptionsBorder : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display borders);
    DESC (countries.on, Display countries);
    DESC (regions.on, Display regions);
    DESC (sea.on, Display sea borders);
    INCLUDE (lines);
  }
  bool on = false;
  struct
  {
    bool on = true;
  } countries;
  struct
  {
    bool on = false;
  } regions;
  struct
  {
    bool on = false;
  } sea;
  OptionsLines lines = OptionsLines ("coastlines/gshhg/WDBII_bin/wdb_borders_h.b", "gshhg");
};

class OptionsPoints : public OptionsBase
{
public:
  DEFINE 
  {
    DESC (visible.on,  Points are visible);
    DESC (scale, Scale);

    BLOC (size,             Size options);
    DESC (size.variable.on, Enable variable point size);
    DESC (size.value, Point size);
    DESC (size.km, Point diameter in km (0 : size.value is used));
 
    INCLUDE_N (palette,     Points palette);
    DESC (color, Point color);

    BLOC (shape,            Shape of the points);
    DESC_C (shape.name, "square circle triangle triangle_down diamond star hexagram plus cross asterisk", Shape of the points);
    DESC (shape.fill.on,          Fill the points ; otherwise only their outline is drawn);
    DESC (shape.outline.on,       Draw the outline of the points with shape.outline.color);
    DESC (shape.outline.width,    Width of the outline (pixels ; inside the shape));
    DESC (shape.outline.color,    Colour of the outline);
  }
  struct
  {
    bool on = true;
  } visible;
  OptionsPalette palette = OptionsPalette ("none");
  OptionColor color;
  OptionScale scale = 1.0f;
  struct
  {
    float value = 1.0f;
    float km = 0.0f;
    struct
    {
       bool on = false;
    } variable;
  } size;
  struct
  {
    std::string name = "square";
    struct
    {
      bool on = true;
    } fill;
    struct
    {
      bool on = false;
      float width = 1.5f;
      OptionColor color = OptionColor (0, 0, 0);
    } outline;
  } shape;
};

class OptionsGeoPoints : public OptionsBase
{
public:
  DEFINE 
  {
    DESC (on, Display geopoints);
    DESC (light.on, Points darkened by the scene light);
    DESC (time.on, Make points appear with time);
    DESC (time.rate, Number of points to add at each new frame);
    INCLUDE (points);
    DESC (path, Path);
    DESC (lon, Longitude field name (default : the variable whose standard_name is longitude));
    DESC (lat, Latitude field name (default : the variable whose standard_name is latitude));
    DESC (val, Value field name);
    DESC (channel, Channel of a variable with a second dimension (a value of its coordinate variable));

    BLOC (select,                Selection of the observations);
    DESC (select.time.on,        Keep the observations close to a date);
    DESC (select.time.date,      Date (YYYY/MM/DD_hh:mm:ss));
    DESC (select.time.window,    Largest time difference with the date (seconds));
    DESC (select.time.closest.on, For each station keep only the observations closest to the date);
    DESC (select.level.on,       Keep the observations of one level (vertical coordinate z));
    DESC (select.level.value,    Level (units of the vertical coordinate));
    DESC (select.level.tolerance, Largest relative difference with the level);

    BLOC (qc,                    Quality control);
    DESC (qc.on,                 Keep only the observations of accepted quality);
    DESC (qc.var,                Quality variable (default : the first ancillary variable of val));
    DESC (qc.values,             Accepted values of the quality variable);
    DESC (qc.rejected.on,        Draw the rejected observations with one colour);
    DESC (qc.rejected.color,     Colour of the rejected observations);

    BLOC (wind,                  Wind at the observations (arrows or barbs));
    DESC (wind.on,               Draw the wind at the observations);
    DESC (wind.direction,        Wind direction variable (degrees from north where the wind comes from));
    DESC (wind.speed,            Wind speed variable);
    DESC (wind.knots.on,         Speeds in knots (the speed variable in m/s times 1.943844));
    DESC (wind.length,           Length of the arrows of the reference speed and of the barbs (pixels));
    DESC (wind.thin,             Smallest distance between two winds drawn (pixels ; 0 : every wind));
    DESC (wind.color.var,        Variable whose values give the colours of the winds with the palette wind.vector.color.palette (the speed : colour #00000000));
    INCLUDE_N (wind.vector,      Arrows and barbs (arrow.* and barb.* ; barb.on for barbs));

    BLOC (height,                Observations at their height (globe only));
    DESC (height.on,             Draw the observations at their height);
    DESC (height.var,            Height variable (default : the vertical coordinate ; a pressure becomes a height of the standard atmosphere));
    DESC (height.scale,          Vertical exaggeration);

    BLOC (track,                 Tracks : lines joining the observations of each station);
    DESC (track.on,              Draw the tracks);
    DESC (track.by,              Variable naming the tracks);
    DESC (track.order,           Variable ordering the observations of a track (the file order when equal or missing));
    DESC (track.gap,             Largest difference of track.order between two observations joined (0 : no limit));
    DESC (track.width,           Line width (pixels));
    DESC (track.color,           Colour of the tracks without val);
    DESC (track.points.on,       Draw the observations as points too);

    BLOC (pick,                  Report of an observation (also with the cursor and the shell command pick));
    DESC (pick.on,               Show the report of the observation nearest to pick.lat and pick.lon);
    DESC (pick.lat,              Latitude of the observation to pick);
    DESC (pick.lon,              Longitude of the observation to pick);
    DESC (pick.distance,         Largest distance on the screen between the position given and the observation (pixels));
    DESC (pick.color,            Colour of the mark of the observation picked);
    INCLUDE_N (pick.font,        Font of the report);

    BLOC (station,               Station plots : values around the stations and the cloud cover in a circle);
    DESC (station.on,            Draw station plots (the winds of wind.on as barbs or arrows from the stations));
    DESC (station.thin,          Smallest distance between two stations drawn (pixels ; half of it vertically));
    DESC (station.radius,        Radius of the circle of the cloud cover (pixels));
    DESC (station.width,         Width of the lines of the circle (pixels));
    DESC (station.color,         Colour of the circle);
    DESC (station.cloud.var,     Total cloud cover (percent ; octas when its units say so) : variable ; empty : no circle);
    DESC (station.pressure.coded.on, Pressure written as in SYNOP plots (last three digits of tenths of hPa));
    DESC (station.temperature.var,    Temperature (upper left ; in Celsius) : variable ; empty : not drawn);
    DESC (station.temperature.color,  Colour of the temperature);
    DESC (station.dewpoint.var,       Dew point (lower left ; in Celsius) : variable ; empty : not drawn);
    DESC (station.dewpoint.color,     Colour of the dewpoint);
    DESC (station.weather.var,        Present weather (left ; WMO code 0 20 003 ; written as in METAR reports) : variable ; empty : not drawn);
    DESC (station.weather.color,      Colour of the weather);
    DESC (station.weather.symbols.on, Present weather drawn as WMO symbols (font station.weather.font) ; otherwise written as in METAR reports);
    DESC (station.pressure.var,       Pressure (upper right ; tenths of hPa ; last three digits) : variable ; empty : not drawn);
    DESC (station.pressure.color,     Colour of the pressure);
    DESC (station.tendency.var,       Pressure tendency (right ; tenths of hPa) : variable ; empty : not drawn);
    DESC (station.tendency.color,     Colour of the tendency);
    DESC (station.tendency.characteristic.var, Characteristic of the tendency (0 10 063 ; symbol right of it ; with weather.symbols.on) : variable ; empty : none);
    DESC (station.visibility.var,     Visibility (lower right ; km) : variable ; empty : not drawn);
    DESC (station.visibility.color,   Colour of the visibility);
    INCLUDE_N (station.font,     Font of the values);
    INCLUDE_N (station.weather.font, Font of the weather symbols);

    BLOC (symbol,                Meteorological symbols instead of points);
    DESC (symbol.on,             Draw a symbol at each observation (instead of a point));
    DESC (symbol.name,           Symbol : ww_0 to ww_199 (weather) CL_1 to CL_9 CM_1 to CM_9 CH_1 to CH_9 (clouds) N_0 to N_9 (cover) a_0 to a_8 (tendency) ; with symbol.var only the table (ww CL CM CH N a));
    DESC (symbol.var,            Variable holding the code of the symbol of each observation in the table symbol.name);
    INCLUDE_N (symbol.font,      Font of the symbols : size and colours);

    BLOC (text,                  Text at the observations);
    DESC (text.on,               Write a text at each observation);
    DESC (text.var,              Variable written (strings or numbers) ; empty : text.list or val);
    DESC (text.list,             Texts : one for each observation of the file or a single one for all);
    DESC (text.format,           Format of the numbers (printf));
    DESC (text.scale,            Factor applied to the numbers);
    DESC (text.offset,           Added to the numbers after text.scale);
    DESC_C (text.position,       "right left top bottom centre", Place of the text relative to the point);
    DESC (text.collision.on,     Hide the texts which overlap a text written before);
    INCLUDE_N (text.font,        Font of the texts);

    BLOC (omb,                   Observation minus model : a field interpolated at the observations);
    DESC (omb.on,                Draw the observation minus the field (val minus the field));
    DESC (omb.field,             Rank of the field (--field[N]));
    DESC (omb.model.on,          Draw the field at the observations instead of the difference);
    DESC (omb.scale,             Factor applied to the field (units of the observation));
    DESC (omb.offset,            Added to the field after omb.scale (units of the observation));
    DESC (omb.window,            Largest time difference between an observation and the validity of the field (seconds ; 0 : no limit));
    DESC (omb.symmetric.on,      Palette range symmetric around zero (unless palette.min and palette.max are given));
  }
  bool on = false;
  struct
  {
    bool on = true;
  } light;
  struct
  {
    bool on = false;
    int rate = 1;
  } time;
  OptionsPoints points;
  OptionPath path;
  std::string lon, lat, val;
  int channel = -1;
  struct
  {
    struct
    {
      bool on = false;
      OptionDate date;
      float window = 1800.0f;
      struct
      {
        bool on = false;
      } closest;
    } time;
    struct
    {
      bool on = false;
      float value = 0.0f;
      float tolerance = 0.05f;
    } level;
  } select;
  struct
  {
    bool on = false;
    std::string var;
    std::vector<float> values;
    struct
    {
      bool on = true;
      OptionColor color = OptionColor (128, 128, 128);
    } rejected;
  } qc;
  struct
  {
    bool on = false;
    std::string direction = "windDirection";
    std::string speed = "windSpeed";
    struct
    {
      std::string var;
    } color;
    struct
    {
      bool on = false;
    } knots;
    float length = 30.0f;
    float thin = 30.0f;
    OptionsVector vector;
  } wind;
  struct
  {
    bool on = false;
    std::string var;
    float scale = 50.0f;
  } height;
  struct
  {
    bool on = false;
    std::string by = "station";
    std::string order = "time";
    float gap = 0.0f;
    float width = 2.0f;
    OptionColor color = OptionColor (255, 255, 255);
    struct
    {
      bool on = false;
    } points;
  } track;
  struct
  {
    bool on = false;
    float lat = 0.0f;
    float lon = 0.0f;
    float distance = 30.0f;
    OptionColor color = OptionColor (255, 255, 0);
    OptionsFont font = pickFont ();
  } pick;
  struct
  {
    bool on = false;
    std::string name = "ww";
    std::string var;
    OptionsFont font = weatherFont ();
  } symbol;
  struct
  {
    bool on = false;
    std::string var;
    std::vector<std::string> list;
    OptionNumberFormat format = std::string ("%g");
    float scale = 1.0f;
    float offset = 0.0f;
    std::string position = "right";
    struct
    {
      bool on = true;
    } collision;
    OptionsFont font = stationFont ();
  } text;
  struct
  {
    bool on = false;
    int field = 0;
    struct
    {
      bool on = false;
    } model;
    float scale = 1.0f;
    float offset = 0.0f;
    float window = 10800.0f;
    struct
    {
      bool on = true;
    } symmetric;
  } omb;
  struct
  {
    bool on = false;
    float thin = 90.0f;
    float radius = 6.0f;
    float width = 1.5f;
    OptionColor color = OptionColor (255, 255, 255);
    struct
    {
      std::string var = "cloudCoverTotal";
    } cloud;
    struct
    {
      std::string var = "airTemperature";
      OptionColor color = OptionColor (255, 110, 110);
    } temperature;
    struct
    {
      std::string var = "dewpointTemperature";
      OptionColor color = OptionColor (110, 230, 110);
    } dewpoint;
    struct
    {
      std::string var = "presentWeather";
      OptionColor color = OptionColor (255, 255, 255);
      struct { bool on = true; } symbols;
      OptionsFont font = weatherFont ();
    } weather;
    struct
    {
      std::string var = "pressureReducedToMeanSeaLevel";
      OptionColor color = OptionColor (255, 255, 255);
      struct { bool on = true; } coded;
    } pressure;
    struct
    {
      std::string var = "3HourPressureChange";
      OptionColor color = OptionColor (255, 255, 255);
      struct { std::string var = "characteristicOfPressureTendency"; } characteristic;
    } tendency;
    struct
    {
      std::string var = "horizontalVisibility";
      OptionColor color = OptionColor (255, 255, 255);
    } visibility;
    OptionsFont font = stationFont ();
  } station;
private:
  static OptionsFont stationFont ()
  {
    OptionsFont f ("fonts/dejavu-sans.sdf.txt", 0.018f);
    f.color.background = OptionColor (0, 0, 0, 255);
    f.halo.width = 0.12f;
    return f;
  }
  static OptionsFont weatherFont ()
  {
    OptionsFont f ("fonts/wx-symbols.sdf.txt", 0.03f);
    f.color.background = OptionColor (0, 0, 0, 255);
    f.halo.width = 0.12f;
    return f;
  }
  static OptionsFont pickFont ()
  {
    OptionsFont f ("fonts/dejavu-sans-mono.sdf.txt", 0.022f);
    f.color.background = OptionColor (0, 0, 0, 170);
    return f;
  }
public:
};

class OptionsCities : public OptionsBase
{
public:
  DEFINE 
  {
    DESC (on, Display cities);
    INCLUDE (points);

    BLOC (labels,    City labels);
    DESC (labels.on, Enable city names display);
    DESC (labels.population_min, Minimum population of a city to display its name);
    INCLUDE (labels.font);
    DESC (labels.collision.on, Hide names which overlap the name of a larger city);
  }
  bool on = false;
  OptionsPoints points;
  struct
  {
    OptionsFont font = OptionsFont (0.03125f);  // 3D labels : 25 pixels at 800 pixels
    bool on = false;
    int population_min = 1000000;
    struct
    {
      bool on = false;
    } collision;
  } labels;
};

class OptionsCoast : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display coastlines);
    INCLUDE (lines);
    DESC (lakes.on, Display lakes coastlines);
    DESC_C (antarctica, "ice_front grounding_line none", 
            Coast of Antarctica : edge of the ice shelves (GSHHG level 5) or grounding line (level 6) or none);
  }
  bool on = false;
  struct
  {
    bool on = false;
  } lakes;
  std::string antarctica = "ice_front";
  OptionsLines lines = OptionsLines ("coastlines/gshhg/GSHHS_bin/gshhs_h.b", "gshhg");
};

class OptionsDepartements : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display departements);
    INCLUDE (lines);
  }
  bool on = false;
  OptionsLines lines = OptionsLines ("coastlines/departements/departements-20180101.shp", "shapeline");
};

class OptionsUserLines : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Display the lines);
    lines.traverse (p, cb, o);
  }
  bool on = false;
  OptionsLines lines = OptionsLines ("", "auto");
};

class OptionsShell : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on, Run command line);
    DESC (script, Script of shell commands to execute (implies --shell.on));
    DESC (prompt.on, Start interactive session after batch script completion);
    DESC (errexit.on, Stop a script or the commands read from a pipe at the first failed command (exit status 1));
  }
  bool on = false; 
  std::string script;
  struct
  {
    bool on = false;
  } prompt;
  struct
  {
    bool on = false;
  } errexit;
};

class Options : public OptionsBase
{
public:
  DEFINE
  {
    // The groups of panels of glgrib-tk, in this order; the order of the blocks within a group
    // is the order of their buttons. A block without a group goes to the group Other.
    INCLUDE_G  (field[0], Data, Field);
    INCLUDE_GH (field[1], Data, Field); INCLUDE_GH (field[2], Data, Field);
    INCLUDE_GH (field[3], Data, Field); INCLUDE_GH (field[4], Data, Field);
    INCLUDE_GH (field[5], Data, Field); INCLUDE_GH (field[6], Data, Field);
    INCLUDE_GH (field[7], Data, Field); INCLUDE_GH (field[8], Data, Field);
    INCLUDE_GH (field[9], Data, Field);

    INCLUDE_G  (geopoints[0], Data, Points from a file);
    INCLUDE_GH (geopoints[1], Data, Points from a file); INCLUDE_GH (geopoints[2], Data, Points from a file);
    INCLUDE_GH (geopoints[3], Data, Points from a file); INCLUDE_GH (geopoints[4], Data, Points from a file);
    INCLUDE_GH (geopoints[5], Data, Points from a file); INCLUDE_GH (geopoints[6], Data, Points from a file);
    INCLUDE_GH (geopoints[7], Data, Points from a file); INCLUDE_GH (geopoints[8], Data, Points from a file);
    INCLUDE_GH (geopoints[9], Data, Points from a file);

    INCLUDE_G (view,         View,        Projection and point of view);
    INCLUDE_G (scene,        View,        Scene: light; title; date; image; text);
    INCLUDE_G (landscape,    View,        Background image of the Earth);
    INCLUDE_G (land,         View,        Land surface);

    INCLUDE_G (coast,        Map layers,  Coastlines);
    INCLUDE_G (border,       Map layers,  Borders);
    INCLUDE_G (rivers,       Map layers,  Rivers);
    INCLUDE_G (departements, Map layers,  French departements);
    INCLUDE_G  (lines[0],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[1],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[2],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[3],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[4],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[5],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[6],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[7],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[8],    Map layers,  Lines from a file);
    INCLUDE_GH (lines[9],    Map layers,  Lines from a file);
    INCLUDE_G (cities,       Map layers,  Cities);
    INCLUDE_G (grid,         Map layers,  Grid of meridians and parallels);
    INCLUDE_G (outline,      Map layers,  Outline of the map);
    INCLUDE_G (ticks,        Map layers,  Ticks and labels of longitude and latitude);

    INCLUDE_G (colorbar,     Decorations, Colour bar);
    INCLUDE_G  (legend[0],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[1],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[2],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[3],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[4],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[5],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[6],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[7],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[8],   Decorations, Colour bars of other fields);
    INCLUDE_GH (legend[9],   Decorations, Colour bars of other fields);
    INCLUDE_G (mapscale,     Decorations, Map scale);
    INCLUDE_G (arrowkey,     Decorations, Arrow key of vector fields);
    INCLUDE_G (section,      Decorations, Panel of a vertical section);

    INCLUDE_G (render,       Advanced,    Window and rendering: read when glgrib starts);
    INCLUDE_G (shell,        Advanced,    Shell);
    BLOC_G    (review,       Advanced,    Review mode: the fields of a file one after the other);
    DESC (review.on, Enable review mode);
    DESC (review.path, File to review);
    BLOC_G    (diff,         Advanced,    Difference mode: two files compared);
    DESC (diff.on, Enable difference mode : first file of diff.path minus second);
    DESC (diff.path, Files to show in diff mode);
  }
  // By default legend[N] shows field[N+1] on the right
  static std::vector<OptionsColorbar> otherLegends ()
  {
    std::vector<OptionsColorbar> v;
    for (int i = 0; i < 10; i++)
      v.push_back (OptionsColorbar (i + 1, "right"));
    return v;
  }
  struct
  {
    bool on = false;
    OptionPath path;
  } review;
  struct
  {
    std::vector<std::string> path;
    bool on = false;
  } diff;
  std::vector<OptionsField> field = {OptionsField (), OptionsField (), OptionsField (), OptionsField (), OptionsField (),
                                     OptionsField (), OptionsField (), OptionsField (), OptionsField (), OptionsField ()};
  OptionsCoast coast;
  OptionsCities cities;
  std::vector<OptionsGeoPoints> geopoints = 
    {OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints (),
     OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints (), OptionsGeoPoints ()};
  OptionsBorder border;
  OptionsRivers rivers;
  OptionsColorbar colorbar;
  std::vector<OptionsColorbar> legend = otherLegends ();
  OptionsMapscale mapscale;
  OptionsArrowKey arrowkey;
  OptionsSection section;
  OptionsDepartements departements;
  std::vector<OptionsUserLines> lines = std::vector<OptionsUserLines> (10);
  OptionsRender render;
  OptionsLandscape landscape;
  OptionsGrid grid;
  OptionsOutline outline;
  OptionsTicks ticks;
  OptionsScene scene;
  OptionsView view;
  OptionsShell shell;
  OptionsLand land;
  // Not an option : true when parse has printed the help (or the JSON or the POD)
  bool helpShown = false;
  virtual bool parse (int, const char * [], const std::set<std::string> * = nullptr);
};

#undef DESC
#undef DESC_H
#undef DESC_C
#undef DESC_R
#undef INCLUDE
#undef INCLUDE_H
#undef INCLUDE_G
#undef INCLUDE_GH
#undef BLOC_G

}
