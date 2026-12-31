#include "glGrib/Options.h"
#include "glGrib/Resolve.h"
#include "glGrib/Palette.h"
#include "glGrib/SQLite.h"
#include "glGrib/Grok.h"
#include "glGrib/Shell.h"

#include <cstring>
#include <cctype>
#include <locale>
#include <time.h>
#include <cmath>
#include <map>
#include <list>
#include <fstream>

namespace glGrib
{

// Values

const std::string OptionsUtil::floatToString (float f)
{
  // Fewest digits that read back to the same float : 0.1 is written 0.1,
  // and the largest float 3.40282347e+38
  std::string str;
  for (int p = 6; p <= 9; p++)
    {
      std::ostringstream out;
      out.imbue (std::locale::classic ());
      out.precision (p);
      out << f;
      str = out.str ();
      std::istringstream in (str);
      in.imbue (std::locale::classic ());
      float g;
      if ((in >> g) && (g == f))
        break;
    }
  return str;
}

namespace
{

// Read a whole number : the text must hold the number and nothing else
template <typename T>
void readNumber (const std::string & str, T * v, const char * what)
{
  std::istringstream in (str);
  in.imbue (std::locale::classic ());
  T x;
  in >> x;
  if (in.fail ())
    throw std::runtime_error (what);
  in >> std::ws;
  if (! in.eof ())
    throw std::runtime_error (what);
  *v = x;
}

}

void OptionsUtil::stringToFloat (const std::string & str, float * v)
{
  readNumber (str, v, "not a number, or out of the range of floats");
}

void OptionsUtil::stringToInt (const std::string & str, int * v)
{
  long int i;
  readNumber (str, &i, "not an integer");
  if ((i < std::numeric_limits<int>::min ()) || (i > std::numeric_limits<int>::max ()))
    throw std::runtime_error ("out of the range of integers");
  *v = static_cast<int> (i);
}

void OptionPaletteName::check (const std::string & name)
{
  // none : no palette (points drawn with one colour); every other name,
  // default, cold_hot and cloud_auto included, is a row of table PALETTES
  if (name == "none")
    return;

  // The glGrib.db of the user, then the installed one (see namedPalette in Palette.cc)
  for (const auto & path : ResolveAll ("glGrib.db"))
    {
      SQLite db (path);
      SQLite::stmt st = db.prepare ("SELECT name FROM PALETTES WHERE name = ?;");
      st.bindall (&name);
      std::string n;
      if (st.fetchRow (&n))
        return;
    }
  throw std::runtime_error ("unknown palette " + name + " : not in table PALETTES of glGrib.db");
}

std::string OptionNumberFormat::print (float v) const
{
  // The format has one floating point conversion (check)
  const std::string & fmt = *this;
  const int len = snprintf (nullptr, 0, fmt.c_str (), v);
  std::vector<char> tmp (len + 1);
  snprintf (tmp.data (), tmp.size (), fmt.c_str (), v);
  std::string str = tmp.data ();

  // Leading and trailing blanks would shift a centred label
  const size_t i1 = str.find_first_not_of (' '), i2 = str.find_last_not_of (' ');
  str = i1 == std::string::npos ? "" : str.substr (i1, i2 - i1 + 1);

  // Negative value rounded to zero : no sign
  if ((str.size () > 1) && (str[0] == '-') && (str.find_first_of ("123456789") == std::string::npos))
    str = str.substr (1);

  return str;
}

void OptionNumberFormat::check (const std::string & format)
{
  // %[flags][width][.precision]conversion, once; %% allowed anywhere
  int nconv = 0;
  for (size_t i = 0; i < format.size (); i++)
    {
      if (format[i] != '%')
        continue;
      i++;
      if ((i < format.size ()) && (format[i] == '%'))
        continue;
      while ((i < format.size ()) && strchr ("-+ #0", format[i]))
        i++;
      while ((i < format.size ()) && isdigit (format[i]))
        i++;
      if ((i < format.size ()) && (format[i] == '.'))
        for (i++; (i < format.size ()) && isdigit (format[i]); i++);
      if ((i >= format.size ()) || (! strchr ("efgEFGaA", format[i])))
        throw std::runtime_error ("format needs one conversion among e f g E F G a A (eg %6.4g)");
      nconv++;
    }
  if (nconv != 1)
    throw std::runtime_error ("format needs exactly one conversion (eg %6.4g)");
}

namespace
{

// Without the blanks at both ends (lists written by former versions : "#000000ff ")
const std::string trim (const std::string & str)
{
  const size_t i = str.find_first_not_of (" \t");
  if (i == std::string::npos)
    return "";
  const size_t j = str.find_last_not_of (" \t");
  return str.substr (i, j - i + 1);
}

}

namespace OptionsParserDetail
{

namespace
{

const std::vector<std::string> split (const std::string & str)
{
  std::vector<std::string> list;
  std::istringstream in (str);
  std::string word;
  while (in >> word)
    list.push_back (word);
  return list;
}

const std::string upper (std::string str)
{
  for (auto & c : str)
    c = std::toupper (c);
  return str;
}

}

optionBase * optionBase::setChoices (const std::string & values)
{
  choices = split (values);
  return this;
}

optionBase * optionBase::setRange (double min, double max)
{
  range = true;
  rmin = min;
  rmax = max;
  return this;
}

const std::string optionBase::getChoices () const
{
  std::string str;
  for (const auto & c : choices)
    str += (str.size () ? " " : "") + c;
  return str;
}

const std::string optionBase::getRange () const
{
  if (! range)
    return "";
  std::ostringstream out;
  out << rmin << " to " << rmax;
  return out.str ();
}

const std::string optionBase::choose (const std::string & str) const
{
  if (choices.size () == 0)
    return str;
  for (const auto & c : choices)
    if (upper (c) == upper (trim (str)))
      return c;
  throw std::runtime_error (badValue (str, "accepted values : " + getChoices ()));
}

void optionBase::checkRange (double x, const std::string & str) const
{
  if (range && ((x < rmin) || (x > rmax)))
    throw std::runtime_error (badValue (str, "accepted values : " + getRange ()));
}

const std::string optionBase::badValue (const std::string & str, const std::string & why) const
{
  return "Option " + name + " : `" + str + "' is not a valid " + type () + " (" + why + ")";
}

};

// Option values of the type of OptionDate and OptionColor

std::ostream & operator << (std::ostream & out, const OptionDate & date)
{
  return out << date.asString ();
}

std::istream & operator >> (std::istream & in, OptionDate & date)
{
  std::string str;
  in >> str;
  OptionDate::parse (&date, str);
  return in;
}

void OptionDate::parse (OptionDate * date, const std::string & str)
{
  const std::string v = trim (str);
  OptionDate d;
  int n = 0;
  if ((sscanf (v.c_str (), "%4ld/%2ld/%2ld_%2ld:%2ld:%2ld%n", &d.year, &d.month, &d.day,
               &d.hour, &d.minute, &d.second, &n) == 6) && (n == static_cast<int> (v.size ())))
    ;
  else if ((d = OptionDate (), n = 0, sscanf (v.c_str (), "%4ld/%2ld/%2ld%n", &d.year, &d.month, &d.day, &n) == 3)
        && (n == static_cast<int> (v.size ())))
    ;
  else
    throw std::runtime_error ("dates are written YYYY/MM/DD_hh:mm:ss or YYYY/MM/DD");

  // The date by default (not set)
  if (d == OptionDate ())
    {
      *date = d;
      return;
    }

  if ((d.month < 1) || (d.month > 12) || (d.day < 1) || (d.day > 31)
   || (d.hour < 0) || (d.hour > 23) || (d.minute < 0) || (d.minute > 59)
   || (d.second < 0) || (d.second > 60))
    throw std::runtime_error ("a field of the date is out of range");

  *date = d;
}

const std::string OptionDate::asString () const
{
  char tmp[128];
  sprintf (tmp, "%4.4ld/%2.2ld/%2.2ld_%2.2ld:%2.2ld:%2.2ld", year, month, day, hour, minute, second);
  return std::string (tmp);
}

OptionDate OptionDate::date_from_t (time_t time)
{
  struct tm t;
  OptionDate d;
  memset (&t, 0, sizeof (t));
  gmtime_r (&time, &t);
  d.second = t.tm_sec;
  d.minute = t.tm_min;
  d.hour   = t.tm_hour;
  d.day    = t.tm_mday;
  d.month  = t.tm_mon + 1;
  d.year   = t.tm_year + 1900;
  return d;
}

time_t OptionDate::tFromDate (const OptionDate & d)
{
  struct tm t;
  memset (&t, 0, sizeof (t));
  t.tm_sec    = d.second;
  t.tm_min    = d.minute;
  t.tm_hour   = d.hour;
  t.tm_mday   = d.day;
  t.tm_mon    = d.month - 1;
  t.tm_year   = d.year - 1900;
  return timegm (&t);
}

OptionDate OptionDate::interpolate
(
  const OptionDate & d1, const OptionDate & d2, const float alpha
)
{
  return date_from_t (round (static_cast<double> (alpha) * tFromDate (d1) + (1.0 - static_cast<double> (alpha)) * tFromDate (d2)));
}

std::ostream & operator << (std::ostream & out, const OptionColor & color)
{
  return out << color.asString ();
}

std::istream & operator >> (std::istream & in, OptionColor & color)
{
  std::string str;
  in >> str;
  OptionColor::parse (&color, str);
  return in;
}

void OptionColor::parse (OptionColor * value, const std::string & str)
{
  const std::string v = trim (str);
  if (v.size () == 0)
    throw std::runtime_error ("empty colour");
  if (v[0] == '#')
    *value = colorByHexa (v);
  else
    *value = colorByName (v);
}

OptionColor::OptionColor (const std::string & str)
{
  parse (this, str);
}

OptionColor OptionColor::colorByHexa (const std::string & name)
{
  OptionColor color;

  const bool hexa = std::all_of (name.begin () + 1, name.end (), [] (char c) { return isxdigit (c); });

  if (hexa && (name.length () == 7))
    sscanf (name.c_str (), "#%2x%2x%2x", &color.r, &color.g, &color.b);
  else if (hexa && (name.length () == 9))
    sscanf (name.c_str (), "#%2x%2x%2x%2x", &color.r, &color.g, &color.b, &color.a);
  else
    throw std::runtime_error ("colours are written #rrggbb, #rrggbbaa, name or name#aa");

  return color;
}

namespace
{
typedef std::map<std::string,std::string> name2hexa_t;
name2hexa_t name2hexa =
{
   {"red",   "#ff0000"},
   {"green", "#00ff00"},
   {"blue",  "#0000ff"},
   {"white", "#ffffff"},
   {"black", "#000000"}
};
}

OptionColor OptionColor::colorByName (const std::string & n)
{
  int len = n.length ();
  std::string name = n;
  int alpha = 255;

  // name#aa : alpha in hexadecimal
  if ((len > 3) && (n[len-3] == '#') && isxdigit (n[len-2]) && isxdigit (n[len-1]))
    {
      name = n.substr (0, len-3);
      sscanf (n.substr (len-2).c_str (), "%2x", &alpha);
    }

  OptionColor color;

  name2hexa_t::const_iterator it = name2hexa.find (name);
  if (it != name2hexa.end ())
    {
      color = colorByHexa (it->second);
    }
  else
    {
      SQLite db (Resolve ("glGrib.db"));

      SQLite::stmt st = db.prepare ("SELECT hexa FROM COLORS WHERE name = ?;");
      st.bindall (&name);

      std::string hexa;
      if (! st.fetchRow (&hexa))
        throw std::runtime_error ("unknown colour name");
      color = colorByHexa (hexa);
      name2hexa.insert (std::pair<std::string,std::string> (name, hexa));
    }

  color.a = alpha;

  return color;
}

// Tokens

const std::string OptionsUtil::escape (const std::string & token)
{
  std::string tok;

  for (size_t i = 0; i < token.length (); i++)
    {
      if (token[i] == '"')
        tok.push_back ('\\');
      if (token[i] == '\\')
        tok.push_back ('\\');
      tok.push_back (token[i]);
    }

  return '"' + tok + '"';
}

const std::string OptionsUtil::stripComment (const std::string & line)
{
  int q = 0, qq = 0;
  for (size_t i = 0; i < line.length (); i++)
    {
      char c = line[i];
      if (c == '\\')
        {
          i++;
          continue;
        }
      if ((c == '"') && (q == 0))
        qq = 1 - qq;
      else if ((c == '\'') && (qq == 0))
        q = 1 - q;
      else if ((c == '#') && (q == 0) && (qq == 0)
            && ((i == 0) || (line[i-1] == ' ') || (line[i-1] == '\t'))
            && ((i + 1 == line.length ()) || (line[i+1] == ' ') || (line[i+1] == '\t')))
        return line.substr (0, i);
    }
  return line;
}

const std::string OptionsUtil::nextToken (std::string * line)
{
  while (line->length () && (((*line)[0] == ' ') || ((*line)[0] == '\t')))
    *line = line->substr (1);

  std::string token = std::string ("");

  int q = 0, qq = 0;

  while (line->length ())
    {
      char c = (*line)[0];
      *line = line->substr (1);


      if ((qq == 0) && (q == 0))
        {
          if ((c == ' ') || (c == '\t'))
            break;
          if (c == '"')
            {
              qq = 1;
              goto cont;
            }
          if (c == '\'')
            {
              q = 1;
              goto cont;
            }
        }
      else
        {
          if ((c == '"') && (qq == 1))
            {
              qq = 0;
              goto cont;
            }
          if ((c == '\'') && (q == 1))
            {
              q = 0;
              goto cont;
            }
        }

      if (c == '\\')
        {
          if (line->length ())
            {
              c = (*line)[0];
              *line = line->substr (1);
            }
          else
            throw std::runtime_error (std::string ("Stray '\\'"));
        }
      token.push_back (c);

cont:
      continue;
    }

  if (qq || q)
    throw std::runtime_error (std::string ("Unterminated character string"));

  return token;
}

// Parser

void OptionsParser::add (OptionsParserDetail::optionBase * option, const OptionsCallback::opt * o)
{
  if (o != nullptr)
    option->hidden = o->hidden;
  if (! name2option.insert (std::make_pair (option->name, option)).second)
    {
      const std::string name = option->name;
      delete option;
      throw std::logic_error ("Option " + name + " declared twice");
    }
  listoptions.push_back (option->name);
}

bool OptionsParser::parse (int _argc, const char * _argv[],
		           const std::set<std::string> * skip)
{
  int argc = _argc;
  bool do_skip = false;

  error = "";

  std::list<std::string> argv;
  for (int i = 1; i < argc; i++)
    argv.push_back (_argv[i]);

  try
    {
      OptionsParserDetail::optionBase * opt = nullptr;
      int nval = 0; // Number of values given to opt

      while (argv.size () > 0)
        {
          std::string arg = argv.front ();
          argv.pop_front ();
          int len = arg.length ();

          // Options read from file
          if ((len > 4) && (arg.substr (0, 3) == "--{") && (arg[len-1] == '}'))
            {
              const std::string include = arg.substr (3, len-4);
              std::list<std::string> ll;
              std::ifstream fp (include);
              if (! fp)
                throw std::runtime_error (std::string ("Cannot open file `")
                      + include + std::string ("' for reading"));
              std::string line;
              while (std::getline (fp, line))
                {
                  line = OptionsUtil::stripComment (line);
                  while (1)
                    {
                      std::string token = OptionsUtil::nextToken (&line);
                      if (token == "")
                        break;
                      ll.push_back (token);
                    }
                }
              while (ll.size ())
                {
                  argv.push_front (ll.back ());
                  ll.pop_back ();
                }

              continue;
            }
          else if (arg == std::string ("}-")) // Close option group
            {
              if (ctx.size () == 0)
                throw std::runtime_error ("`}-' closes no group of options");
              ctx.pop_back ();
              opt = nullptr;
            }
          else if ((len > 2) && (arg.substr (0, 2) == std::string ("--")))
            {
              if ((len > 4) && (arg.substr (len-2, 2) == std::string ("-{"))) // Start option group
                {
                  ctx.push_back (arg.substr (2, len-4));
                  opt = nullptr;
                  continue;
                }

              if (ctx.size () > 0) // We have an active option group; prepend its name to the option being processed
                {
                  std::string a = arg.substr (2);
                  arg = "";
                  for (size_t i = 0; i < ctx.size (); i++)
                    if (i == 0)
                      arg = ctx[i];
                    else
                      arg = arg + "." + ctx[i];
                  arg = "--" + arg + "." + a;
                }

              if ((arg == "--pod") || (arg == "--json") || (arg == "--help") || (arg == "--help-long"))
                {
                  help = true;
                  if (arg == "--pod")
                    showPOD ();
                  else if (arg == "--json")
                    showJSON ();
                  else if (arg == "--help")
                    showHelpShort ();
                  else if (argv.size () > 0) // --help-long PREFIX
                    {
                      std::string prefix = argv.front ();
                      if (prefix.substr (0, 2) != "--")
                        prefix = "--" + prefix;
                      showHelpLong (prefix);
                    }
                  else
                    showHelpLong ();
                  return false;
                }

              auto it = name2option.find (arg);
              bool off = false;

              if (it != name2option.end ()) // Set option
                {
                  opt = it->second;
                  // A group of options given alone (as written by former versions of get) does nothing
                  if (opt->isBlock ())
                    {
                      nval = 0;
                      do_skip = false;
                      continue;
                    }
                }
              else if ((arg.length () > 4) && (arg.substr (arg.length () - 4, 4) == ".off"))
                {
                  std::string a = arg;
                  a.replace (a.length () - 4, 4, ".on");
                  it = name2option.find (a);
                  if ((it == name2option.end ()) || it->second->hasArg ())
                    throw std::runtime_error (std::string ("Unknown option ") + arg);
                  arg = a;
                  opt = it->second;
                  off = true;
                }
              else
                {
                  throw std::runtime_error (std::string ("Unknown option ") + arg);
                }

              do_skip = skip && (skip->find (arg) != skip->end ());
              seen.insert (arg);
              nval = 0;

	      if (! do_skip)
		{
                  // If an option appears several times, the last setting is taken into account
                  opt->clear ();
                  if ((! opt->hasArg ()) && (! off)) // --x.on
                    opt->set ();
		}
            }
          else if (opt == nullptr)
            {
              throw std::runtime_error (std::string ("Error parsing options: no valid option for `") + arg + std::string ("'"));
            }
          else
            {
              nval++;
              if (opt->hasArg () && (! opt->isList ()) && (nval > 1))
                throw std::runtime_error ("Option " + opt->name + " takes one value (`" + arg + "' is one too many)");
              if (! do_skip)
                opt->set (arg);
              else if (! opt->hasArg ())
                opt->set (arg); // Throws
            }

        }

      if (ctx.size () > 0)
        throw std::runtime_error ("Group of options --" + ctx.back () + "-{ not closed by }-");
    }
  catch (const std::exception & e)
    {
      std::cerr << "Failed to parse options : " << e.what () << std::endl;
      error = e.what ();
      return false;
    }

  return true;
}

bool OptionsBase::parse (int argc, const char * argv[],
		                 const std::set<std::string> * skip)
{
  OptionsParser p;
  traverse ("", &p);
  return p.parse (argc, argv, skip);
}

bool OptionsBase::parse (const char * args, const std::set<std::string> * skip)
{
  std::string line (args);
  std::vector<std::string> list;

  while (1)
    {
      std::string token = OptionsUtil::nextToken (&line);
      if (token == "")
        break;
      list.push_back (token);
    }

  int argc = 1 + list.size ();
  std::vector<const char *> argv (argc);

  for (size_t i = 0; i < list.size (); i++)
    argv[1+i] = list[i].c_str ();

  OptionsParser p;
  traverse ("", &p);
  return p.parse (argc, argv.data (), skip);
}

bool Options::parse (int argc, const char * argv[], const std::set<std::string> * skip)
{
  auto & opts = *this;

  if ((argc == 2) && strncmp (argv[1], "--", 2))
    {
      bool simple = false;
      switch (Grok (argv[1]))
        {
          case grok_t::MISSING:
            std::cerr << "Cannot open " << argv[1] << std::endl;
            return false;
          case grok_t::UNKNOWN:
            opts.shell.on = true;
            opts.shell.script = std::string (argv[1]);
            break;
          case grok_t::LFI:
          case grok_t::NETCDF:
            opts.review.on = true;
            opts.review.path = std::string (argv[1]);
            opts.scene.title.on = true;
            simple = true;
            break;
          case grok_t::LFI_EXT:
          case grok_t::GRIB:
          case grok_t::GRIB_EXT:
          case grok_t::NETCDF_EXT:
            opts.field[0].path.push_back (std::string (argv[1]));
            simple = true;
            break;
        }
      if (simple)
        {
          opts.colorbar.on = true;
          opts.grid.on = true;
          opts.coast.on = true;
          opts.render.width = opts.render.height * 1.4;
          opts.scene.center.on = true;
        }
      return true;
    }
  else if ((argc == 4) && (strcmp (argv[1], "--diff") == 0))
    {
      opts.diff.on = true;
      opts.colorbar.on = true;
      opts.grid.on = true;
      opts.coast.on = true;
      opts.scene.title.on = true;
      opts.diff.path.push_back (std::string (argv[2]));
      opts.diff.path.push_back (std::string (argv[3]));
      return true;
    }


  OptionsParser p;
  traverse ("", &p);
  if (! p.parse (argc, argv, skip))
    {
      helpShown = p.helpShown ();
      return false;
    }

  std::set<std::string> seen = p.getSeenOptions ();

  // --landscape.color alone implies --landscape.uniform.on (compatibility)
  if (seen.count ("--landscape.color") && (! seen.count ("--landscape.uniform.on")))
    landscape.uniform.on = true;

  // Options given for each field, without the prefix --field[i]
  for (size_t i = 0; i < field.size (); i++)
    {
      std::string prefix = "--field[" +  std::to_string (i) + "].";
      for (const auto & s : seen)
        if (s.substr (0, prefix.length ()) == prefix)
          field[i].seen.insert ("--" + s.substr (prefix.length ()));
    }

  // A script is run by the shell
  if (shell.script != "")
    shell.on = true;

  return true;
}

bool OptionsParser::seenOption (const std::string & name) const
{
  for (const auto & n : seen)
    if (n.substr (0, name.length ()) == name)
      return true;
  return false;
}

namespace
{

// Under a prefix : the option itself, or an option whose name continues with . or [
bool underPrefix (const std::string & name, const std::string & prefix)
{
  if (name.substr (0, prefix.size ()) != prefix)
    return false;
  if ((name.size () == prefix.size ()) || (prefix == "--"))
    return true;
  const char c = name[prefix.size ()];
  return (c == '.') || (c == '[') || (prefix.back () == '.');
}

// Long names and descriptions : a buffer of the size of the text
const std::string format (const char * fmt, const std::string & name, const std::string & type,
                          const std::string & value, const std::string & desc)
{
  const int size = snprintf (nullptr, 0, fmt, name.c_str (), type.c_str (), value.c_str (), desc.c_str ());
  std::vector<char> str (size + 1);
  snprintf (str.data (), str.size (), fmt, name.c_str (), type.c_str (), value.c_str (), desc.c_str ());
  return std::string (str.data ());
}

}

const std::string OptionsParser::getPOD
  (const std::string & prefix, bool show_hidden, bool sort)
{
  std::string pod;

  pod = R"POD(
=encoding UTF-8

=head1 NAME

glgrib - Display GRIB edition fields using OpenGL

=head1 SYNOPSIS

)POD";

pod += getHelpShort ();

  pod += R"POD(

=head1 DESCRIPTION

glgrib is an application to display fields encoded in GRIB edition 2 using OpenGL.

Features : raster, contour, vector, colorbar, mapscale, coastlines, borders. Lat/lon, lambert,
gaussian grid. GLFW backend for interactive display, EGL backend for batch processing without
X11 display. Backends are plugins, loaded at run time (--render.backend auto, glfw or egl);
glgrib --backends lists those installed. glgrib-glfw and glgrib-egl are glgrib with --render.backend
glfw and egl. glgrib --help-keys lists the keys and mouse actions of the windows (Alt-H in a
window).

Options are given as --name value; boolean options as --name.on or --name.off. Options taking
a list take every value up to the next option. --name-{ ... }- prefixes name. to the options
between the braces. --{file} reads options from file; a # at the start of a word followed by a
blank starts a comment.

Tested on :

VGA compatible controller: Intel Corporation Xeon E3-1200 v3/4th Gen Core Processor Integrated Graphics Controller (rev 06)

VGA compatible controller: Intel Corporation HD Graphics 530 (rev 06)

VGA compatible controller: Advanced Micro Devices, Inc. [AMD/ATI] Wani [Radeon R5/R6/R7 Graphics] (rev c8)

3D controller: NVIDIA Corporation GV100GL [Tesla V100S PCIe 32GB] (rev a1)


=head1 OPTIONS

=over 4


)POD";

  const char * fmt = R"FORMAT(
=item C<%s>

Type : C<%s>

Default : C<%s>

Description : %s

)FORMAT";

  for (auto & it : filterOptions (prefix, show_hidden, sort))
    {
      OptionsParserDetail::optionBase * opt = it->second;
      if (! opt->hasHelp ())
        continue;
      pod += format (fmt, it->first, opt->type (), opt->asHelp (), opt->desc);
      if (opt->getChoices () != "")
        pod += "Values : C<" + opt->getChoices () + ">\n\n";
      if (opt->getRange () != "")
        pod += "Values : C<" + opt->getRange () + ">\n\n";
    }

  pod += R"POD(

=back
)POD";

  pod += Shell::getCommandsPOD ();

  pod += R"POD(
=head1 SEE ALSO

glgrib page on github.com :

https://github.com/pmarguinaud/glgrib

OpenGL :

  https://www.opengl.org/

GRIB edition 2 :

  https://community.wmo.int/activity-areas/wis/latest-version

=head1 AUTHORS

Philippe Marguinaud (pmarguinaud@hotmail.com)

=cut

)POD";

  return pod;
}

void OptionsParser::showPOD ()
{
  std::cout << getPOD ("--", false, true);
}

void OptionsParser::showJSON ()
{
  std::cout << getJSON ("--", true);
}

void OptionsParser::showHelpShort ()
{
  std::cout << getHelpShort ();
}

const std::string OptionsParser::getHelpShort () const
{
  std::string help = R"HELP(

Review (use PageUp/PageDown) :

  $ glgrib share/data/diff/ICMSHFCST+0001

Single field :

  $ glgrib share/data/diff/ICMSHFCST+0001%PROFTEMPERATURE
  $ glgrib share/data/ecmwf/ecmf_0_1_0_ml_137_q.grib2

Diff :

  $ glgrib --diff  share/data/diff/ICMSHFCST+0001 share/data/diff/ICMSHFCST+0002

With full options :

  $ glgrib --field[0].path share/data/ecmwf/ecmf_0_1_0_ml_137_q.grib2 --coast.on

Use option --help-long to get full help, --help-long PREFIX for the options under PREFIX
(for instance --help-long --field[0].palette).

)HELP";

  return help;
}

void OptionsParser::showHelpLong (const std::string & prefix)
{
  showHelpShort ();
  std::cout << "All options:" << std::endl << std::endl;
  // Options of a prefix : also the hidden ones (--field[1], ...)
  std::cout << getHelp (prefix, prefix != "--");
}

const std::string OptionsParser::asOption (OptionsParser & p2)
{
  std::string str;

  for (auto & it : filterOptions ("--", true, false, &p2))
    {
      const std::string opt = it->second->asOption ();
      if (opt != "")
        str += (str.size () ? " " : "") + opt;
    }

  return str;
}

bool OptionsParser::isEqual (OptionsParser & p2)
{
  for (const auto & it : name2option)
    {
      auto it2 = p2.name2option.find (it.first);
      if ((it2 == p2.name2option.end ()) || (! it.second->isEqual (it2->second)))
        return false;
    }
  return name2option.size () == p2.name2option.size ();
}

void OptionsParser::getValue
   (std::vector<std::string> * list, const std::string & prefix,
    bool show_hidden, bool sort, OptionsParser * p1)
{
  for (auto & it : filterOptions (prefix, show_hidden, sort, p1))
    {
      OptionsParserDetail::optionBase * opt = it->second;
      if (opt->isBlock ())
        continue;
      if (opt->hasArg ())
        {
          list->push_back (it->first);
          list->push_back (opt->asString ());
        }
      else
        {
          list->push_back (opt->asOption ());
        }
    }

}

const std::string OptionsParser::getHelp
  (const std::string & prefix, bool show_hidden, bool sort)
{
  std::string help;

  size_t name_size = 0, type_size = 0;

  const auto list = filterOptions (prefix, show_hidden, sort);

  for (auto & it : list)
    {
      name_size = std::max (it->first.length (), name_size);
      type_size = std::max (it->second->type ().length (), type_size);
    }

  char fmt[64];
  sprintf (fmt,
           " %%-%lds : %%-%lds :"
	   "      %%s\n"
	   "      %%s\n",
	   name_size, type_size);

  for (auto & it : list)
    {
      OptionsParserDetail::optionBase * opt = it->second;
      if (! opt->hasHelp ())
        continue;
      help += format (fmt, it->first, opt->type (), opt->asHelp (), opt->desc);
      if (opt->getChoices () != "")
        help += "      Values : " + opt->getChoices () + "\n";
      if (opt->getRange () != "")
        help += "      Values : " + opt->getRange () + "\n";
      help += "\n";
    }

  return help;
}

const std::vector<OptionsParser::name2option_t::iterator>
OptionsParser::filterOptions
   (const std::string & prefix, bool show_hidden, bool sort,
    OptionsParser * p1)
{
  std::vector<name2option_t::iterator> listOpts;

  std::vector<std::string> list;

  if (sort)
    {
      for (const auto & it : name2option)
        list.push_back (it.first);
    }
  else
    {
      list = listoptions;
    }

  for (const auto & opt_name : list)
    if (underPrefix (opt_name, prefix))
      {
        auto it0 = name2option.find (opt_name);
	OptionsParserDetail::optionBase * opt0 = it0->second;

        if ((! show_hidden) && (opt0->hidden))
          continue;

        if (p1 != nullptr)
          {
            auto it1 = p1->name2option.find (opt_name);
            if ((it1 != p1->name2option.end ()) && opt0->isEqual (it1->second))
              continue;
          }

        listOpts.push_back (it0);
      }

  return listOpts;
}

const std::string OptionsParser::getJSON
   (const std::string & prefix, bool show_hidden, bool sort, OptionsParser * p1)
{
  std::string json = "[";

  for (auto & it : filterOptions (prefix, show_hidden, sort, p1))
    {
      OptionsParserDetail::optionBase * opt = it->second;
      const std::string json_opt = opt->asJSON ();

      if (json.length () > 1)
        json += ",";

      json += "[" + OptionsUtil::escape (it->first) + ","
                  + OptionsUtil::escape (opt->type ()) + ","
                  + OptionsUtil::escape (opt->desc);

      if (json_opt.length () > 0)
        json += "," + json_opt;

      // The group of a block of the top level, for glgrib-tk
      const auto * block = dynamic_cast<const OptionsParserDetail::optionBlock*> (opt);
      if ((block != nullptr) && (block->group != ""))
        json += "," + OptionsUtil::escape (block->group);

      json += "]";
    }

  json += "]";

  return json;
}

const std::string OptionsBase::asOption (OptionsBase & opt2)
{
  auto & opt1 = *this;
  OptionsParser p1, p2;
  opt1.traverse ("", &p1);
  opt2.traverse ("", &p2);
  return p1.asOption (p2);
}


bool OptionsField::parseUnseen (const char * args)
{
  return parse (args, &seen);
}

bool operator== (const OptionsBase & o1, const OptionsBase & o2)
{
  OptionsBase * _o1 = const_cast<OptionsBase*> (&o1);
  OptionsBase * _o2 = const_cast<OptionsBase*> (&o2);
  OptionsParser p1, p2;
  _o1->traverse ("", &p1);
  _o2->traverse ("", &p2);
  return p1.isEqual (p2);
}

}
