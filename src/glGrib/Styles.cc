#include "glGrib/Styles.h"
#include "glGrib/Json.h"
#include "glGrib/Resolve.h"
#include "glGrib/Units.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

#include <sys/stat.h>

namespace glGrib
{

namespace
{

// Name of a FA field without its level : S105TEMPERATURE, P85000TEMPERATURE, H00100TEMPERATURE
std::string withoutLevel (const std::string & name)
{
  const size_t n = name.find_first_not_of ("0123456789", 1);
  if ((name.size () > 1) && (std::string ("SPHVTF").find (name[0]) != std::string::npos)
   && (n != std::string::npos) && (n >= 4))
    return name.substr (n);
  return name;
}

template <typename T>
bool contains (const std::vector<T> & list, const T & x)
{
  return std::find (list.begin (), list.end (), x) != list.end ();
}

class reader
{
public:
  reader (const json_t & _j, const std::string & _what) : j (_j), what (_what) 
  {
    if (j.type != json_t::OBJECT)
      fail ("must be an object");
  }
  void fail (const std::string & s) const
  {
    throw std::runtime_error (what + " : " + s);
  }
  // A misspelt condition would make a rule too general
  void check (const std::set<std::string> & known) const
  {
    for (const auto & k : j.keys)
      if (known.count (k) == 0)
        fail ("unknown key " + k);
  }
  std::string string (const std::string & key) const
  {
    const json_t * v = j.get (key);
    if (v == nullptr)
      return "";
    if (v->type != json_t::STRING)
      fail (key + " must be a string");
    return v->text;
  }
  std::vector<std::string> list (const std::string & key, json_t::type_t type) const
  {
    std::vector<std::string> r;
    const json_t * v = j.get (key);
    if (v == nullptr)
      return r;
    if (v->type != json_t::ARRAY)
      fail (key + " must be a list");
    for (const auto & x : v->list)
      {
        if (x.type != type)
          fail (std::string (type == json_t::NUMBER ? "numbers" : "strings") + " are needed in " + key);
        r.push_back (x.text);
      }
    return r;
  }
  bool range (const std::string & key, double * r) const
  {
    const std::vector<std::string> v = list (key, json_t::NUMBER);
    if (v.empty ())
      return false;
    if (v.size () != 2)
      fail (key + " needs a minimum and a maximum");
    for (int i = 0; i < 2; i++)
      r[i] = strtod (v[i].c_str (), nullptr);
    return true;
  }
private:
  const json_t & j;
  const std::string what;
};

}

Styles::Styles ()
{
  struct stat st;
  for (const auto & file : ResolveAll ("styles.json"))
    if (stat (file.c_str (), &st) == 0)
      read (file);
}

void Styles::read (const std::string & file)
{
  std::ifstream in (file);
  std::stringstream text;
  text << in.rdbuf ();
  if (! in)
    throw std::runtime_error ("Cannot read " + file);

  const json_t j = parseJson (text.str (), file);

  reader (j, file).check ({"comment", "styles", "rules"});

  if (const json_t * l = j.get ("styles"))
    for (size_t i = 0; i < l->keys.size (); i++)
      {
        const reader r (l->list[i], file + ", style " + l->keys[i]);
        r.check ({"comment", "units", "file_units", "levels", "colors", "palette", "options"});
        style_t s;
        s.name = l->keys[i];
        s.units = r.string ("units");
        s.file_units = r.string ("file_units");
        for (const auto & v : r.list ("levels", json_t::NUMBER))
          s.levels.push_back (strtof (v.c_str (), nullptr));
        s.colors = r.list ("colors", json_t::STRING);
        s.palette = r.string ("palette");
        s.options = r.string ("options");
        if ((! s.colors.empty ()) && (s.levels.size () != s.colors.size () + 1))
          r.fail (std::to_string (s.colors.size ()) + " colors need " + std::to_string (s.colors.size () + 1) 
                + " levels, not " + std::to_string (s.levels.size ()));
        // The style of the user replaces the installed one
        if (find (s.name) == nullptr)
          styles.push_back (s);
      }

  if (const json_t * l = j.get ("rules"))
    for (size_t i = 0; i < l->list.size (); i++)
      {
        const reader r (l->list[i], file + ", rule " + std::to_string (i + 1));
        r.check ({"comment", "style", "fa", "shortName", "grib2", "paramId", "typeOfLevel", "level", "hours", "step", "vector"});
        rule_t u;
        u.style = r.string ("style");
        u.fa = r.list ("fa", json_t::STRING);
        u.shortName = r.list ("shortName", json_t::STRING);
        u.grib2 = r.list ("grib2", json_t::STRING);
        for (const auto & v : r.list ("paramId", json_t::NUMBER))
          u.paramId.push_back (strtol (v.c_str (), nullptr, 10));
        u.typeOfLevel = r.list ("typeOfLevel", json_t::STRING);
        u.haslevel = r.range ("level", u.level);
        u.hasperiod = r.range ("hours", u.period);
        u.hasstep = r.range ("step", u.step);
        const json_t * v = l->list[i].get ("vector");
        u.vector = (v != nullptr) && (v->text == "true");
        if (u.fa.empty () && u.shortName.empty () && u.grib2.empty () && u.paramId.empty ())
          r.fail ("fa, shortName, grib2 or paramId is needed");
        if (find (u.style) == nullptr)
          r.fail ("unknown style " + u.style);
        rules.push_back (u);
      }
}

bool Styles::rule_t::matchName (const std::string & CLNOMA) const
{
  if (CLNOMA == "")
    return false;
  const std::string name = withoutLevel (CLNOMA);
  // NAME* : the names of the FA fields are cut to 16 characters, level included
  return std::any_of (fa.begin (), fa.end (), [&] (const std::string & f)
  {
    if ((f != "") && (f.back () == '*'))
      return name.compare (0, f.size () - 1, f, 0, f.size () - 1) == 0;
    return (f == name) || (f == CLNOMA);
  });
}

bool Styles::rule_t::match (const FieldMetadata & meta, bool isvector) const
{
  if (vector != isvector)
    return false;

  const std::string g = std::to_string (meta.discipline) + "/" + std::to_string (meta.parameterCategory)
                + "/" + std::to_string (meta.parameterNumber);

  const bool param = matchName (meta.CLNOMA)
                  || ((meta.shortName != "") && contains (shortName, meta.shortName))
                  || contains (grib2, g) || ((meta.paramId != 0) && contains (paramId, meta.paramId));

  // Pressure levels : in hPa
  const bool pa = meta.typeOfLevel == "isobaricInPa";
  std::string type = pa ? "isobaricInhPa" : meta.typeOfLevel;
  double lev = pa ? meta.level / 100.0 : meta.level;

  // FA fields : the level of the name (P85000TEMPERATURE, in Pa ; P00000 : 1000 hPa), because the 
  // GRIB2 message of some files has 850 Pa
  if ((meta.CLNOMA[0] == 'P') && (meta.CLNOMA.find_first_not_of ("0123456789", 1) == 6))
    {
      type = "isobaricInhPa";
      lev = strtol (meta.CLNOMA.substr (1, 5).c_str (), nullptr, 10) / 100.0;
      if (lev == 0.0)
        lev = 1000.0;
    }

  return param && (typeOfLevel.empty () || contains (typeOfLevel, type))
      && ((! haslevel) || ((level[0] <= lev) && (lev <= level[1])))
      && ((! hasperiod) || ((period[0] <= meta.period) && (meta.period <= period[1])))
      && ((! hasstep) || ((step[0] <= meta.step) && (meta.step <= step[1])));
}

const Styles::style_t * Styles::find (const std::string & name) const
{
  for (const auto & s : styles)
    if (s.name == name)
      return &s;
  return nullptr;
}

const Styles::style_t * Styles::find (const FieldMetadata & meta, bool vector) const
{
  for (const auto & r : rules)
    {
      if (! r.match (meta, vector))
        continue;
      const style_t * s = find (r.style);
      try
        {
          OptionsUnits o;
          o.name = s->units;
          UnitConversion (o, withUnits (*s, meta), false);
        }
      catch (const std::runtime_error &)
        {
          // Other units : not the quantity of the style (accumulated, instead of instantaneous ...)
          continue;
        }
      return s;
    }
  return nullptr;
}

std::vector<std::string> Styles::getNames () const
{
  std::vector<std::string> list;
  for (const auto & s : styles)
    list.push_back (s.name);
  return list;
}

FieldMetadata Styles::withUnits (const style_t & s, const FieldMetadata & meta) const
{
  FieldMetadata m = meta;
  const bool byname = std::any_of (rules.begin (), rules.end (), [&] (const rule_t & r)
                                   { return (r.style == s.name) && r.matchName (meta.CLNOMA); });
  if ((m.units == "") || (m.units == "unknown") || (m.units == "~") || (byname && (s.file_units != "")))
    m.units = s.file_units;
  return m;
}

std::string Styles::getPalette (const style_t & s)
{
  std::ostringstream str;
  if (! s.colors.empty ())
    {
      str << "--palette.values";
      for (float v : s.levels)
        str << " " << v;
      str << " --palette.colors";
      for (const auto & c : s.colors)
        str << " " << c;
      str << " ";
    }
  str << s.palette;
  return str.str ();
}

std::string Styles::getOptions (const style_t & s)
{
  std::ostringstream str;
  str << s.options;
  if (! s.levels.empty ())
    {
      str << " --isofill.levels";
      for (float v : s.levels)
        str << " " << v;
    }
  return str.str ();
}

}
