#include "glGrib/TextData.h"
#include "glGrib/LonLatSelection.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Utf8.h"

#include <netcdf>
#include <netcdf.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>

namespace glGrib
{

namespace TextData
{

namespace
{

std::string readFile (const std::string & path)
{
  std::ifstream in (path, std::ios::binary);
  if (! in)
    throw std::runtime_error ("Cannot open " + path);
  std::ostringstream ss;
  ss << in.rdbuf ();
  std::string text = ss.str ();
  if (text.find ('\0') != std::string::npos)
    throw std::runtime_error (path + " is not a text file");
  if (text.compare (0, 3, "\xEF\xBB\xBF") == 0)
    text.erase (0, 3);
  return text;
}

std::string trim (const std::string & s)
{
  const char * blank = " \t\r\n";
  const size_t i = s.find_first_not_of (blank);
  return i == std::string::npos ? "" : s.substr (i, s.find_last_not_of (blank) - i + 1);
}

std::string lower (std::string s)
{
  std::transform (s.begin (), s.end (), s.begin (), [] (unsigned char c) { return std::tolower (c); });
  return s;
}

bool isNumber (const std::string & s, double * x)
{
  if (s.empty ())
    return false;
  char * end = nullptr;
  *x = strtod (s.c_str (), &end);
  return *end == '\0';
}

bool isMissing (const std::string & s)
{
  static const std::vector<std::string> list = {"", "na", "n/a", "nan", "null", "none", "-"};
  return std::find (list.begin (), list.end (), lower (s)) != list.end ();
}

// Digits with a zero first, at least n : 07149 is the name of a station, not a number ; but 090 may be 
// the direction of a wind, and 0600 a time
bool isCode (const std::string & s, size_t n)
{
  return (s.size () >= n) && (s[0] == '0') && (s.find_first_not_of ("0123456789") == std::string::npos);
}

double seconds (int year, int month, int day, int hour, int minute, double second)
{
  struct tm tm;
  memset (&tm, 0, sizeof (tm));
  tm.tm_year = year - 1900; tm.tm_mon = month - 1; tm.tm_mday = day;
  tm.tm_hour = hour; tm.tm_min = minute;
  return timegm (&tm) + second;
}

// 2016-04-18, 2016-04-18T06:00, 2016-04-18 06:00:00Z, 2016-04-18T06:00:00+02:00
bool isTime (const std::string & s, double * t)
{
  int year, month, day, hour = 0, minute = 0, n = 0;
  if ((sscanf (s.c_str (), "%4d-%2d-%2d%n", &year, &month, &day, &n) != 3) || (n != 10))
    return false;
  if ((month < 1) || (month > 12) || (day < 1) || (day > 31))
    return false;
  double second = 0.0;
  const char * p = s.c_str () + n;
  if ((*p == 'T') || (*p == ' '))
    {
      if ((sscanf (p + 1, "%2d:%2d%n", &hour, &minute, &n) != 2) || (n != 5))
        return false;
      p += 1 + n;
      if (*p == ':')
        {
          char * end;
          second = strtod (p + 1, &end);
          p = end;
        }
    }
  int zone = 0;
  if (*p == 'Z')
    p++;
  else if ((*p == '+') || (*p == '-'))
    {
      int h, m = 0;
      const int sign = *p == '-' ? -1 : 1;
      if ((sscanf (p + 1, "%2d:%2d%n", &h, &m, &n) != 2) && (sscanf (p + 1, "%2d%2d%n", &h, &m, &n) != 2))
        return false;
      zone = sign * (3600 * h + 60 * m);
      p += 1 + n;
    }
  if (*p != '\0')
    return false;
  *t = seconds (year, month, day, hour, minute, second) - zone;
  return true;
}

// JSON

class json_t
{
public:
  typedef enum { NUL, BOOLEAN, NUMBER, STRING, ARRAY, OBJECT } type_t;
  type_t type = NUL;
  std::string text;           // Numbers and booleans as written, strings decoded
  std::vector<json_t> list;   // Array, or values of the object
  std::vector<std::string> keys;
  const json_t * get (const std::string & key) const
  {
    for (size_t i = 0; i < keys.size (); i++)
      if (keys[i] == key)
        return &list[i];
    return nullptr;
  }
  std::string getString (const std::string & key) const
  {
    const json_t * j = get (key);
    return (j != nullptr) && (j->type == STRING) ? j->text : "";
  }
};

class json_parser
{
public:
  json_parser (const std::string & t, const std::string & p) : text (t), path (p) {}
  json_t parse ()
  {
    json_t j = value (0);
    blank ();
    if (i != text.size ())
      fail ("characters after the end");
    return j;
  }
private:
  const std::string & text;
  const std::string path;
  size_t i = 0;

  void fail (const std::string & what) const
  {
    const size_t e = std::min (i, text.size ());
    throw std::runtime_error (path + ", line " + std::to_string (1 + std::count (text.begin (), text.begin () + e, '\n'))
                            + ": not valid JSON (" + what + ")");
  }
  char peek () const { return i < text.size () ? text[i] : '\0'; }
  void blank ()
  {
    while ((i < text.size ()) && strchr (" \t\r\n", text[i]))
      i++;
  }
  void expect (char c)
  {
    blank ();
    if (peek () != c)
      fail (std::string ("expected ") + c);
    i++;
  }
  unsigned int hexa ()
  {
    unsigned int u = 0;
    for (int k = 0; k < 4; k++, i++)
      {
        const char c = peek ();
        if (! isxdigit (static_cast<unsigned char> (c)))
          fail ("\\u needs four digits");
        u = 16 * u + (isdigit (static_cast<unsigned char> (c)) ? c - '0' : (c | 0x20) - 'a' + 10);
      }
    return u;
  }
  std::string string ()
  {
    std::string s;
    expect ('"');
    while (peek () != '"')
      {
        if (i >= text.size ())
          fail ("string without end");
        char c = text[i++];
        if (c != '\\')
          {
            s += c;
            continue;
          }
        c = peek ();
        i++;
        switch (c)
          {
            case 'n': s += '\n'; break;
            case 't': s += '\t'; break;
            case 'r': s += '\r'; break;
            case 'b': s += '\b'; break;
            case 'f': s += '\f'; break;
            case '"': case '\\': case '/': s += c; break;
            case 'u':
              {
                unsigned int u = hexa ();
                if ((u >= 0xD800) && (u < 0xDC00) && (text.compare (i, 2, "\\u") == 0))
                  {
                    i += 2;
                    u = 0x10000 + ((u - 0xD800) << 10) + (hexa () - 0xDC00);
                  }
                s += utf8::encode (std::u32string (1, u));
              }
              break;
            default: fail ("unknown escape");
          }
      }
    i++;
    return s;
  }
  json_t value (int depth)
  {
    if (depth > 100)
      fail ("too many levels");
    json_t j;
    blank ();
    const char c = peek ();
    if ((c == '{') || (c == '['))
      {
        const char end = c == '{' ? '}' : ']';
        j.type = c == '{' ? json_t::OBJECT : json_t::ARRAY;
        i++;
        blank ();
        if (peek () == end)
          {
            i++;
            return j;
          }
        while (true)
          {
            if (j.type == json_t::OBJECT)
              {
                j.keys.push_back (string ());
                expect (':');
              }
            j.list.push_back (value (depth + 1));
            blank ();
            if (peek () != ',')
              break;
            i++;
          }
        expect (end);
      }
    else if (c == '"')
      {
        j.type = json_t::STRING;
        j.text = string ();
      }
    else
      {
        const size_t i0 = i;
        while ((i < text.size ()) && (! strchr (" \t\r\n,:]}", text[i])))
          i++;
        j.text = text.substr (i0, i - i0);
        double x;
        if ((j.text == "true") || (j.text == "false"))
          j.type = json_t::BOOLEAN;
        else if ((j.text == "null") || (j.text == "NaN"))
          j.text = "";
        else if (isNumber (j.text, &x))
          j.type = json_t::NUMBER;
        else
          fail ("unexpected " + (j.text == "" ? std::string ("end") : j.text));
      }
    return j;
  }
};

// GeoJSON

const std::vector<std::string> geometries = {"Point", "MultiPoint", "LineString", "MultiLineString", 
                                             "Polygon", "MultiPolygon"};

std::string geoType (const json_t & j)
{
  const std::string type = j.type == json_t::OBJECT ? j.getString ("type") : "";
  if ((type == "FeatureCollection") || (type == "Feature") || (type == "GeometryCollection")
   || (std::find (geometries.begin (), geometries.end (), type) != geometries.end ()))
    return type;
  // Coordinates without a type are lines (Magics accepts them)
  if ((j.type == json_t::OBJECT) && (type == "") && (j.get ("coordinates") != nullptr))
    return "coordinates";
  return "";
}

class geojson_reader
{
public:
  geojson_reader (const std::string & p) : path (p) {}
  std::vector<feature_t> features;

  // Fields of an object ; those of a nested object are named a.b
  static void flatten (const json_t & j, const std::string & prefix, 
                       std::vector<std::pair<std::string,std::string>> * p)
  {
    for (size_t i = 0; i < j.keys.size (); i++)
      {
        const json_t & v = j.list[i];
        if (v.type == json_t::OBJECT)
          flatten (v, prefix + j.keys[i] + ".", p);
        else if (v.type != json_t::ARRAY)
          p->push_back ({prefix + j.keys[i], v.text});
      }
  }

  void read (const json_t & j, int track)
  {
    const std::string type = geoType (j);
    if (type == "FeatureCollection")
      {
        const json_t * list = j.get ("features");
        if (list == nullptr)
          throw std::runtime_error (path + ": FeatureCollection without features");
        for (size_t i = 0; i < list->list.size (); i++)
          read (list->list[i], track < 0 ? static_cast<int> (i) : track);
      }
    else if (type == "Feature")
      {
        const json_t * g = j.get ("geometry"), * p = j.get ("properties");
        if ((g == nullptr) || (g->type != json_t::OBJECT))
          return;
        const size_t n = features.size ();
        read (*g, track);
        std::vector<std::pair<std::string,std::string>> properties;
        if (p != nullptr)
          flatten (*p, "", &properties);
        for (size_t i = n; i < features.size (); i++)
          features[i].properties = properties;
      }
    else if (type == "GeometryCollection")
      {
        if (const json_t * list = j.get ("geometries"))
          for (const auto & g : list->list)
            read (g, track);
      }
    else if (type != "")
      {
        geometry (j, type, std::max (track, 0));
      }
    else
      {
        throw std::runtime_error (path + ": unknown GeoJSON object " + j.getString ("type"));
      }
  }
private:
  const std::string path;

  static int depth (const json_t & j)
  {
    return (j.type == json_t::ARRAY) && (! j.list.empty ()) ? 1 + depth (j.list[0]) : 0;
  }
  std::pair<double,double> position (const json_t & j) const
  {
    double x, y;
    if ((j.type != json_t::ARRAY) || (j.list.size () < 2) || (! isNumber (j.list[0].text, &x)) 
     || (! isNumber (j.list[1].text, &y)))
      throw std::runtime_error (path + ": wrong GeoJSON coordinates");
    return {x, y};
  }
  void collect (const json_t & j, int levels, std::vector<feature_t::part_t> * parts) const
  {
    if (levels > 1)
      {
        for (const auto & l : j.list)
          collect (l, levels - 1, parts);
        return;
      }
    feature_t::part_t part;
    for (const auto & l : j.list)
      part.push_back (position (l));
    parts->push_back (part);
  }
  void geometry (const json_t & j, const std::string & type, int track)
  {
    const json_t * c = j.get ("coordinates");
    if (c == nullptr)
      throw std::runtime_error (path + ": " + type + " without coordinates");
    if (c->list.empty ())
      return;
    feature_t f;
    f.track = track;
    if (type == "Point")
      {
        f.parts.push_back ({position (*c)});
      }
    else if (type == "MultiPoint")
      {
        collect (*c, 1, &f.parts);
      }
    else
      {
        f.kind = type.find ("Polygon") != std::string::npos ? feature_t::POLYGONS : feature_t::LINES;
        const int levels = type == "LineString" ? 1 : type == "MultiPolygon" ? 3 
                         : type == "coordinates" ? depth (*c) - 1 : 2;
        if (levels < 1)
          throw std::runtime_error (path + ": wrong GeoJSON coordinates");
        collect (*c, levels, &f.parts);
      }
    features.push_back (f);
  }
};

// Tables

class column_t
{
public:
  std::string name, units, standard, axis;
  std::vector<std::string> v;
};

class table_t
{
public:
  std::vector<column_t> columns;
  size_t n = 0;                     // Rows
  std::vector<size_t> breaks;       // Rows which start a new line
  column_t * get (const std::string & name)
  {
    for (auto & c : columns)
      if (c.name == name)
        return &c;
    return nullptr;
  }
  column_t & add (const std::string & name)
  {
    if (column_t * c = get (name))
      return *c;
    column_t c;
    c.name = name;
    c.v.resize (n);
    columns.push_back (c);
    return columns.back ();
  }
  void addRow ()
  {
    n++;
    for (auto & c : columns)
      c.v.resize (n);
  }
  // Longitude and latitude found from the usual names
  void findCoordinates ()
  {
    find ({"longitude", "lon", "long", "lng", "x"}, "longitude", "degrees_east");
    find ({"latitude", "lat", "y"}, "latitude", "degrees_north");
  }
private:
  void find (const std::vector<std::string> & names, const std::string & standard, const std::string & units)
  {
    for (const auto & name : names)
      for (auto & c : columns)
        if (lower (c.name) == name)
          {
            c.standard = standard;
            c.units = units;
            return;
          }
  }
};

std::vector<std::string> splitBlank (const std::string & line)
{
  std::vector<std::string> w;
  std::istringstream ss (line);
  for (std::string s; ss >> s; )
    w.push_back (s);
  return w;
}

std::vector<std::string> split (const std::string & line, char sep)
{
  if (sep == ' ')
    return splitBlank (line);
  std::vector<std::string> w (1);
  bool quoted = false;
  for (size_t i = 0; i < line.size (); i++)
    {
      const char c = line[i];
      if (c == '"')
        {
          if (quoted && (i + 1 < line.size ()) && (line[i+1] == '"'))
            w.back () += line[i++];
          else
            quoted = ! quoted;
        }
      else if ((c == sep) && (! quoted))
        {
          w.push_back ("");
        }
      else
        {
          w.back () += c;
        }
    }
  for (auto & s : w)
    s = trim (s);
  return w;
}

// Columns separated by commas, semicolons, tabs or blanks ; the names of the columns are on the
// first line, otherwise they are c1, c2, ...
table_t readTable (const std::string & text, const std::string & path)
{
  table_t t;
  std::istringstream in (text);
  char sep = '\0';
  bool cut = false;
  int k = 0;
  for (std::string line; std::getline (in, line); )
    {
      k++;
      line = trim (line);
      if ((line == "") || (line[0] == '>'))
        {
          cut = true;
          continue;
        }
      if (line[0] == '#')
        continue;
      if (sep == '\0')
        {
          sep = ' ';
          for (char c : {',', ';', '\t'})
            if (line.find (c) != std::string::npos)
              {
                sep = c;
                break;
              }
          const auto w = split (line, sep);
          double x;
          const bool names = std::none_of (w.begin (), w.end (), [&x] (const std::string & s) { return isNumber (s, &x); });
          for (size_t i = 0; i < w.size (); i++)
            {
              const std::string name = names && (w[i] != "") ? w[i] : "c" + std::to_string (i + 1);
              if (t.get (name) != nullptr)
                throw std::runtime_error (path + ": two columns " + name);
              t.add (name);
            }
          if (names)
            continue;
        }
      const auto w = split (line, sep);
      if (w.size () != t.columns.size ())
        throw std::runtime_error (path + ", line " + std::to_string (k) + ": " + std::to_string (w.size ()) 
                                + " columns instead of " + std::to_string (t.columns.size ()));
      if (cut)
        t.breaks.push_back (t.n);
      cut = false;
      t.addRow ();
      for (size_t i = 0; i < w.size (); i++)
        t.columns[i].v.back () = w[i];
    }
  t.findCoordinates ();
  return t;
}

std::string print (double x)
{
  char tmp[64];
  snprintf (tmp, sizeof (tmp), "%.10g", x);
  return tmp;
}

// Geopoints of Metview and Magics
table_t readGeopoints (const std::string & text, const std::string & path)
{
  std::istringstream in (text);
  std::string format;
  std::vector<std::string> names;
  bool data = false;
  int k = 0;
  std::string line;

  while (std::getline (in, line))
    {
      k++;
      line = trim (line);
      if (line.compare (0, 5, "#DATA") == 0)
        {
          data = true;
          break;
        }
      if (line.compare (0, 7, "#FORMAT") == 0)
        format = trim (line.substr (7));
      if (line.compare (0, 11, "#PROJECTION") == 0)
        throw std::runtime_error (path + ": geopoints with a projection are not supported (longitudes and latitudes only)");
      if (line.compare (0, 8, "#COLUMNS") == 0)
        {
          if (! std::getline (in, line))
            break;
          k++;
          names = splitBlank (line);
          if ((! names.empty ()) && (names[0][0] == '#'))
            names[0].erase (0, 1);
        }
    }

  if (! data)
    throw std::runtime_error (path + ": no #DATA in the geopoints");

  if ((format == "XYV") || (format == "LLV"))
    names = {"longitude", "latitude", "value"};
  else if (format == "XY_VECTOR")
    names = {"latitude", "longitude", "level", "date", "time", "u", "v"};
  else if (format == "POLAR_VECTOR")
    names = {"latitude", "longitude", "level", "date", "time", "windSpeed", "windDirection"};
  else if (format == "NCOLS")
    {
      if (names.empty ())
        throw std::runtime_error (path + ": no #COLUMNS in the geopoints");
    }
  else if ((format == "") || (format == "LLDTV"))
    names = {"latitude", "longitude", "level", "date", "time", "value"};
  else
    throw std::runtime_error (path + ": unknown format of geopoints " + format);

  table_t t;
  for (const auto & name : names)
    t.add (name == "stnid" ? "station" : name);

  while (std::getline (in, line))
    {
      k++;
      line = trim (line);
      if ((line == "") || (line[0] == '#'))
        continue;
      const auto w = splitBlank (line);
      if (w.size () < names.size ())
        throw std::runtime_error (path + ", line " + std::to_string (k) + ": " + std::to_string (w.size ()) 
                                + " columns instead of " + std::to_string (names.size ()));
      t.addRow ();
      for (size_t i = 0; i < names.size (); i++)
        {
          // 3e38 : missing value of the geopoints
          double x;
          t.columns[i].v.back () = isNumber (w[i], &x) && (std::abs (x) > 1.0e+37) ? "" : w[i];
        }
    }

  t.findCoordinates ();

  if (column_t * c = t.get ("elevation"))
    {
      c->units = "m";
      c->axis = "Z";
    }
  else if (column_t * c = t.get ("level"))
    c->axis = "Z";

  // Date (YYYYMMDD) and time (HHMM, or HH) : one time
  column_t * date = t.get ("date"), * time = t.get ("time");
  if ((date != nullptr) && (time != nullptr))
    {
      bool ok = true;
      std::vector<std::string> v (t.n);
      for (size_t i = 0; ok && (i < t.n); i++)
        {
          double d, h;
          ok = isNumber (date->v[i], &d) && isNumber (time->v[i], &h) && (d >= 10000101.0) && (d <= 99991231.0);
          if (! ok)
            break;
          const int id = static_cast<int> (d);
          int ih = static_cast<int> (h);
          if (time->v[i].size () <= 2)
            ih = 100 * ih;
          v[i] = print (seconds (id / 10000, (id / 100) % 100, id % 100, ih / 100, ih % 100, 0.0));
        }
      // Files without dates have zeros here
      if (ok && (t.n > 0))
        {
          time->v = v;
          time->units = "seconds since 1970-01-01 00:00:00";
          time->standard = "time";
          time->axis = "T";
          t.columns.erase (t.columns.begin () + (date - &t.columns[0]));
        }
    }

  // Components of the wind : speed, and direction where the wind comes from
  if (format == "XY_VECTOR")
    {
      t.add ("windSpeed");
      t.add ("windDirection");
      const auto u = t.get ("u")->v, v = t.get ("v")->v;
      for (size_t i = 0; i < t.n; i++)
        {
          double x, y;
          if (! (isNumber (u[i], &x) && isNumber (v[i], &y)))
            continue;
          t.get ("windSpeed")->v[i] = print (std::hypot (x, y));
          double d = rad2deg * std::atan2 (-x, -y);
          t.get ("windDirection")->v[i] = print (d < 0.0 ? d + 360.0 : d);
        }
    }

  return t;
}

// Points of a GeoJSON file, or list of objects with a longitude and a latitude
table_t readJSON (const std::string & text, const std::string & path)
{
  json_t j = json_parser (text, path).parse ();
  table_t t;

  // The list may be the only list of an object : {"obs": [...]} ; or an object is a single observation
  if ((j.type == json_t::OBJECT) && (geoType (j) == ""))
    {
      auto isList = [] (const json_t & l) 
      { 
        return (l.type == json_t::ARRAY) && (! l.list.empty ()) && (l.list[0].type == json_t::OBJECT); 
      };
      json_t l;
      l.type = json_t::ARRAY;
      const auto n = std::count_if (j.list.begin (), j.list.end (), isList);
      if (n == 1)
        l = *std::find_if (j.list.begin (), j.list.end (), isList);
      else if (n == 0)
        l.list.push_back (j);
      else
        throw std::runtime_error (path + ": several lists of objects");
      j = l;
    }

  if ((j.type == json_t::ARRAY) && ((j.list.empty ()) || (geoType (j.list[0]) == "")))
    {
      for (const auto & o : j.list)
        {
          if (o.type != json_t::OBJECT)
            throw std::runtime_error (path + ": neither GeoJSON nor a list of objects");
          std::vector<std::pair<std::string,std::string>> p;
          geojson_reader::flatten (o, "", &p);
          t.addRow ();
          for (const auto & x : p)
            t.add (x.first).v.back () = x.second;
        }
      t.findCoordinates ();
      return t;
    }

  geojson_reader r (path);
  if (j.type == json_t::ARRAY)
    for (size_t i = 0; i < j.list.size (); i++)
      r.read (j.list[i], i);
  else
    r.read (j, -1);

  t.add ("longitude"); t.add ("latitude"); t.add ("track");
  bool lines = false;
  for (const auto & f : r.features)
    {
      if (f.kind != feature_t::POINTS)
        {
          lines = true;
          continue;
        }
      for (const auto & xy : f.parts[0])
        {
          t.addRow ();
          t.columns[0].v.back () = print (xy.first);
          t.columns[1].v.back () = print (xy.second);
          t.columns[2].v.back () = std::to_string (f.track);
          for (const auto & x : f.properties)
            {
              // The position is that of the geometry
              const bool taken = (x.first == "longitude") || (x.first == "latitude") || (x.first == "track");
              t.add (taken ? x.first + "_" : x.first).v.back () = x.second;
            }
        }
    }
  if ((t.n == 0) && lines)
    throw std::runtime_error (path + " holds lines, not points: use --lines[N].path");
  t.findCoordinates ();
  return t;
}

void check (int status, const std::string & path)
{
  if (status != NC_NOERR)
    throw std::runtime_error (path + ": " + nc_strerror (status));
}

// Dataset in memory : one dimension, a variable for each column
int toNetCDF (const table_t & t, const std::string & path)
{
  if (t.n == 0)
    throw std::runtime_error ("No point in " + path);

  int id;
  check (nc_create ("glgrib-text", NC_DISKLESS | NC_NETCDF4, &id), path);
  try
    {
      int dim;
      check (nc_def_dim (id, "obs", t.n, &dim), path);
      auto text = [&] (int var, const char * name, const std::string & s)
      {
        if (s != "")
          check (nc_put_att_text (id, var, name, s.size (), s.c_str ()), path);
      };
      for (const auto & c : t.columns)
        {
          // Numbers, times, or strings
          std::vector<double> v (t.n, NC_FILL_DOUBLE);
          bool number = true, time = c.standard == "", any = false;
          for (size_t i = 0; (i < t.n) && (number || time); i++)
            {
              if (isMissing (c.v[i]))
                continue;
              any = true;
              double x;
              if (number && ((! isNumber (c.v[i], &x)) || isCode (c.v[i], 5)))
                number = false;
              if (time && (! isTime (c.v[i], &x)))
                time = false;
            }
          time = time && any && (! number);
          if (number || time)
            for (size_t i = 0; i < t.n; i++)
              if (! isMissing (c.v[i]))
                {
                  double x;
                  if (time ? isTime (c.v[i], &x) : isNumber (c.v[i], &x))
                    if (std::isfinite (x))
                      v[i] = x;
                }

          // A name of netCDF has no slash
          std::string name = c.name;
          std::replace (name.begin (), name.end (), '/', '_');

          int var;
          check (nc_def_var (id, name.c_str (), number || time ? NC_DOUBLE : NC_STRING, 1, &dim, &var), path + ", " + c.name);
          text (var, "units", time ? "seconds since 1970-01-01 00:00:00" : c.units);
          text (var, "standard_name", time ? "time" : c.standard);
          text (var, "axis", time ? "T" : c.axis);
          if (number || time)
            {
              check (nc_put_var_double (id, var, v.data ()), path);
            }
          else
            {
              std::vector<const char *> s (t.n);
              for (size_t i = 0; i < t.n; i++)
                s[i] = c.v[i].c_str ();
              check (nc_put_var_string (id, var, s.data ()), path);
            }
        }
    }
  catch (...)
    {
      nc_close (id);
      throw;
    }
  return id;
}

}

std::vector<feature_t> readGeoJSON (const std::string & path)
{
  const std::string text = readFile (path);
  const json_t j = json_parser (text, path).parse ();
  geojson_reader r (path);
  if (j.type == json_t::ARRAY)
    for (size_t i = 0; i < j.list.size (); i++)
      r.read (j.list[i], i);
  else
    r.read (j, -1);
  return r.features;
}

namespace
{

// Ranks of the features which match the condition
std::vector<bool> select (const std::vector<feature_t> & features, const std::string & selector, 
                          const std::string & path)
{
  std::vector<bool> keep (features.size (), selector == "");
  if (selector == "")
    return keep;

  // Names of the properties, in the order of the file ; a column of numbers compares as numbers
  std::vector<std::string> names;
  std::map<std::string,bool> number;
  for (const auto & f : features)
    for (const auto & p : f.properties)
      {
        double x;
        auto it = number.find (p.first);
        if (it == number.end ())
          {
            names.push_back (p.first);
            it = number.insert ({p.first, true}).first;
          }
        it->second = it->second && ((p.second == "") || (isNumber (p.second, &x) && (! isCode (p.second, 2))));
      }
  if (names.empty ())
    throw std::runtime_error (path + ": no property for the selector " + selector);

  auto quote = [] (const std::string & s)
  {
    std::string q = "\"";
    for (char c : s)
      q += c == '"' ? std::string ("\"\"") : std::string (1, c);
    return q + "\"";
  };

  SQLite db (":memory:", true);
  std::string create = "CREATE TABLE properties (", insert = "INSERT INTO properties (rowid", values = "?";
  for (size_t k = 0; k < names.size (); k++)
    {
      create += (k > 0 ? ", " : "") + quote (names[k]) + (number[names[k]] ? " REAL" : " TEXT");
      insert += ", " + quote (names[k]);
      values += number[names[k]] ? ", NULLIF (?, '')" : ", ?";
    }
  db.execute (create + ")");
  db.execute ("BEGIN");
  SQLite::stmt st = db.prepare (insert + ") VALUES (" + values + ")");
  for (size_t i = 0; i < features.size (); i++)
    {
      int rowid = i + 1;
      st.bind (0, &rowid);
      // The strings are not copied by SQLite : they must exist until execute
      std::vector<std::string> v (names.size ());
      for (size_t k = 0; k < names.size (); k++)
        {
          for (const auto & p : features[i].properties)
            if (p.first == names[k])
              v[k] = p.second;
          st.bind (k + 1, &v[k]);
        }
      st.execute ();
      st.reset ();
    }
  db.execute ("COMMIT");

  SQLite::stmt sel = db.prepare ("SELECT rowid FROM properties WHERE " + selector + ";");
  int rowid;
  while (sel.fetchRow (&rowid))
    keep[rowid-1] = true;
  return keep;
}

// A line, straight in longitude and latitude (the short way) : points are added every degree, or
// the chord of a long segment would go under the surface of the globe
void addLine (const feature_t::part_t & part, LonLatStrips * strips)
{
  strips->restart ();
  for (size_t i = 0; i < part.size (); i++)
    {
      const double lon = part[i].first, lat = part[i].second;
      if (i > 0)
        {
          const double lon0 = part[i-1].first, lat0 = part[i-1].second;
          const double dlon = std::remainder (lon - lon0, 360.0), dlat = lat - lat0;
          const int n = std::ceil (std::max (std::abs (dlon), std::abs (dlat)));
          for (int k = 1; k < n; k++)
            {
              const double x = std::remainder (lon0 + k * dlon / n, 360.0), y = lat0 + k * dlat / n;
              strips->add (x, y, deg2rad * x, deg2rad * y);
            }
        }
      strips->add (lon, lat, deg2rad * lon, deg2rad * lat);
    }
}

void checkPart (const feature_t::part_t & part, const std::string & path)
{
  for (const auto & p : part)
    if (! ((std::abs (p.second) <= 90.0) && (std::abs (p.first) <= 720.0)))
      throw std::runtime_error (path + ": " + print (p.first) + ", " + print (p.second) 
                              + " is not a longitude and a latitude in degrees");
}

}

void readLines (const OptionsLines & opts, std::vector<float> * lonlat, std::vector<unsigned int> * ind,
                const std::string & selector, bool geojson)
{
  const std::string path = Resolve (opts.path);
  LonLatStrips strips (opts, lonlat, ind);

  if (geojson)
    {
      const auto features = readGeoJSON (path);
      std::vector<bool> keep;
      try
        {
          keep = select (features, selector, opts.path);
        }
      catch (const std::exception & e)
        {
          throw std::runtime_error (opts.path + ": " + e.what ());
        }
      bool points = false, lines = false;
      for (size_t i = 0; i < features.size (); i++)
        {
          if (features[i].kind == feature_t::POINTS)
            {
              points = true;
              continue;
            }
          lines = true;
          if (keep[i])
            for (const auto & part : features[i].parts)
              {
                checkPart (part, opts.path);
                addLine (part, &strips);
              }
        }
      if (points && (! lines))
        throw std::runtime_error (opts.path + " holds points, not lines: use --geopoints[N].path");
      return;
    }

  // Longitude and latitude : the columns of these names, otherwise the first two
  table_t t = readTable (readFile (path), opts.path);
  if (t.columns.size () < 2)
    throw std::runtime_error (opts.path + ": no longitude and latitude");
  const column_t * lon = &t.columns[0], * lat = &t.columns[1];
  const column_t * xlon = nullptr, * xlat = nullptr;
  for (const auto & c : t.columns)
    {
      if (c.standard == "longitude")
        xlon = &c;
      if (c.standard == "latitude")
        xlat = &c;
    }
  if ((xlon != nullptr) && (xlat != nullptr))
    {
      lon = xlon;
      lat = xlat;
    }
  feature_t::part_t part;
  auto flush = [&] ()
  {
    checkPart (part, opts.path);
    addLine (part, &strips);
    part.clear ();
  };
  size_t k = 0;
  for (size_t i = 0; i < t.n; i++)
    {
      if ((k < t.breaks.size ()) && (t.breaks[k] == i))
        {
          flush ();
          k++;
        }
      double x, y;
      // A missing point ends the line
      if (isNumber (lon->v[i], &x) && isNumber (lat->v[i], &y))
        part.push_back ({x, y});
      else
        flush ();
    }
  flush ();
}

Observations::Observations (const std::string & path)
{
  // What the file is, from its first characters ; what cannot be read here is left to netCDF 
  // (which opens addresses too)
  std::ifstream in (path, std::ios::binary);
  std::string head (512, '\0');
  if (in)
    in.read (&head[0], head.size ());
  head.resize (in ? head.size () : static_cast<size_t> (in.gcount ()));
  in.close ();

  for (const char * code : {"BUFR", "GRIB"})
    if (head.compare (0, 4, code) == 0)
      throw std::runtime_error (path + " is a " + code + " file" 
                              + (head[0] == 'B' ? " : convert it with glgrib-bufr2nc" : " : use --field[N].path"));

  if ((head == "") || (head.find ('\0') != std::string::npos) || (head.compare (0, 3, "CDF") == 0) 
   || (head.compare (0, 4, "\x89HDF") == 0))
    {
      file.reset (new netCDF::NcFile (path, netCDF::NcFile::read));
      group = *file;
      return;
    }

  const std::string text = readFile (path);
  const size_t i = text.find_first_not_of (" \t\r\n");
  const char c = i == std::string::npos ? '\0' : text[i];
  table_t t;
  if ((c == '{') || (c == '['))
    t = readJSON (text, path);
  else if (text.compare (i == std::string::npos ? 0 : i, 4, "#GEO") == 0)
    t = readGeopoints (text, path);
  else
    t = readTable (text, path);

  id = toNetCDF (t, path);
  group = netCDF::NcGroup (id);
}

Observations::~Observations ()
{
  if (id >= 0)
    nc_close (id);
}

}

}
