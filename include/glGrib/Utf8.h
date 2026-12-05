#pragma once

#include <string>

namespace glGrib
{

namespace utf8
{

// Decode UTF-8 into code points; a byte that does not start a valid UTF-8
// sequence (overlong forms, surrogates and code points above U+10FFFF are
// invalid) is taken as a Latin-1 character, so that ISO-8859-1 text works too
inline std::u32string decode (const std::string & str)
{
  std::u32string text;
  text.reserve (str.size ());

  const size_t n = str.size ();
  auto byte = [&str] (size_t i) { return static_cast<unsigned char> (str[i]); };
  auto cont = [&] (size_t i) { return (i < n) && ((byte (i) & 0xC0) == 0x80); };

  for (size_t i = 0; i < n; )
    {
      unsigned char c = byte (i);
      char32_t cp = c;
      size_t len = 1;

      if ((c >= 0xC2) && (c <= 0xDF) && cont (i + 1))
        {
          cp = ((c & 0x1F) << 6) | (byte (i + 1) & 0x3F);
          len = 2;
        }
      else if ((c >= 0xE0) && (c <= 0xEF) && cont (i + 1) && cont (i + 2))
        {
          unsigned char c1 = byte (i + 1);
          bool ok = ((c != 0xE0) || (c1 >= 0xA0))   // Overlong
                 && ((c != 0xED) || (c1 <= 0x9F));  // Surrogates
          if (ok)
            {
              cp = ((c & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (byte (i + 2) & 0x3F);
              len = 3;
            }
        }
      else if ((c >= 0xF0) && (c <= 0xF4) && cont (i + 1) && cont (i + 2) && cont (i + 3))
        {
          unsigned char c1 = byte (i + 1);
          bool ok = ((c != 0xF0) || (c1 >= 0x90))   // Overlong
                 && ((c != 0xF4) || (c1 <= 0x8F));  // Above U+10FFFF
          if (ok)
            {
              cp = ((c & 0x07) << 18) | ((c1 & 0x3F) << 12) | ((byte (i + 2) & 0x3F) << 6) | (byte (i + 3) & 0x3F);
              len = 4;
            }
        }

      text.push_back (cp);
      i += len;
    }

  return text;
}

inline std::string encode (const std::u32string & text)
{
  std::string str;
  str.reserve (text.size ());
  for (char32_t cp : text)
    {
      if (cp < 0x80)
        {
          str.push_back (static_cast<char> (cp));
        }
      else if (cp < 0x800)
        {
          str.push_back (static_cast<char> (0xC0 | (cp >> 6)));
          str.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
        }
      else if (cp < 0x10000)
        {
          str.push_back (static_cast<char> (0xE0 | (cp >> 12)));
          str.push_back (static_cast<char> (0x80 | ((cp >> 6) & 0x3F)));
          str.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
        }
      else
        {
          str.push_back (static_cast<char> (0xF0 | (cp >> 18)));
          str.push_back (static_cast<char> (0x80 | ((cp >> 12) & 0x3F)));
          str.push_back (static_cast<char> (0x80 | ((cp >> 6) & 0x3F)));
          str.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
        }
    }
  return str;
}

}

}
