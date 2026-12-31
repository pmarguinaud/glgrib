#include "glGrib/Json.h"
#include "glGrib/Utf8.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace glGrib
{

namespace
{

bool isNumber (const std::string & s, double * x)
{
  if (s.empty ())
    return false;
  char * end = nullptr;
  *x = strtod (s.c_str (), &end);
  return *end == '\0';
}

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

}

json_t parseJson (const std::string & text, const std::string & path)
{
  return json_parser (text, path).parse ();
}

}
