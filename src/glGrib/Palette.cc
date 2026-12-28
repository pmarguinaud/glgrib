#include "glGrib/Palette.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"

#include <algorithm>
#include <iostream>
#include <cmath>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>


namespace glGrib
{

namespace
{

class hsva_t
{
public:
  hsva_t (float _h, float _s, float _v, float _a)
     : h (_h), s (_s), v (_v), a (_a) {}
  float h, s, v, a;
};

const hsva_t rgba2hsva (const OptionColor & rgba)
{
  float r = float (rgba.r) / 255.0f, g = float (rgba.g) / 255.0f;
  float b = float (rgba.b) / 255.0f, a = float (rgba.a) / 255.0f;

  float h = 0.0f, s, v;
  float min = std::min (std::min (r, g), b);
  float max = std::max (std::max (r, g), b);

  if (max == min)
    h = 0.0f;
  else if (max == r)
    h = std::fmod (60.0f * (g - b) / (max - min) + 360.0f, 360.0f);
  else if (max == g)
    h =       60.0f * (b - r) / (max - min) + 120.0f;
  else
    h =       60.0f * (r - g) / (max - min) + 240.0f;

  s = max == 0.0f ? 0.0f : 1.0f - min / max;
  v = max;

  return hsva_t (h, s, v, a);
}

int to255 (float x)
{
  return std::max (0, std::min (255, static_cast<int> (std::lround (255.0f * x))));
}

const OptionColor hsva2rgba (const hsva_t & hsva)
{
  float s = hsva.s, v = hsva.v, a = hsva.a;

  // Hue in [0, 360) : fmod keeps the sign of negative hues
  float h = hsva.h - 360.0f * std::floor (hsva.h / 360.0f);

  int hi = std::min (5, std::max (0, static_cast<int> (h / 60.0f)));
  float f = h / 60.0f - float (hi);

  float l = v * (1.0f - s);
  float m = v * (1.0f - f * s);
  float n = v * (1.0f - (1.0f - f) * s);

  float r = 0.0f, g = 0.0f, b = 0.0f;

  switch (hi)
    {
      case 0: r = v; g = n; b = l; break;
      case 1: r = m; g = v; b = l; break;
      case 2: r = l; g = v; b = n; break;
      case 3: r = l; g = m; b = v; break;
      case 4: r = n; g = l; b = v; break;
      case 5: r = v; g = l; b = m; break;
    }

  return OptionColor (to255 (r), to255 (g), to255 (b), to255 (a));
}

const glm::vec4 toVec4 (const OptionColor & c)
{
  return glm::vec4 (c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f);
}

// b * w + a * (1 - w), with premultiplied alpha (P9 b) : a transparent colour
// does not darken its neighbour, the mix of a colour and a transparent one is
// that colour, more and more transparent
const glm::vec4 mix (const OptionColor & a, const OptionColor & b, float w)
{
  const glm::vec4 ca = toVec4 (a), cb = toVec4 (b);
  const float alpha = ca.a * (1.0f - w) + cb.a * w;
  if (alpha <= 0.0f)
    return glm::vec4 (ca.r * (1.0f - w) + cb.r * w, ca.g * (1.0f - w) + cb.g * w,
                      ca.b * (1.0f - w) + cb.b * w, 0.0f);
  const glm::vec3 rgb = (glm::vec3 (ca) * ca.a * (1.0f - w) + glm::vec3 (cb) * cb.a * w) / alpha;
  return glm::vec4 (rgb, alpha);
}

const std::vector<float> linearRange (const float min, const float max, const int n)
{
  std::vector<float> values (n);
  for (int i = 0; i < n; i++)
    {
      float a = static_cast<float> (i) / static_cast<float> (n - 1);
      values[i] = a * max + (1.0f - a) * min;
    }
  return values;
}

// Colours of a palette, read once from table PALETTES of glGrib.db (the
// first one for missing values, not used); default, cold_hot and cloud_auto
// are rows of that table too. none (no palette : points drawn with one colour)
// takes the colours of default. The column kind (P9 a) says whether the
// colours are a gradient or classes; a glGrib.db without it holds gradients

struct NamedPalette
{
  std::vector<OptionColor> colors;
  bool classes = false;
};

const NamedPalette namedPalette (const std::string & name)
{
  static std::mutex mutex;
  static std::map<std::string,NamedPalette> cache;

  std::lock_guard<std::mutex> lock (mutex);

  const std::string key = name == "none" ? "default" : name;

  auto it = cache.find (key);
  if (it != cache.end ())
    return it->second;

  NamedPalette pal;
  std::vector<OptionColor> & colors = pal.colors;

  // The glGrib.db of the user, then the installed one (an older glGrib.db of the user
  // lacks the palettes that were built in glgrib, default for instance, and the column kind)
  std::string hexa, kind = "gradient";
  bool found = false;

  for (const auto & path : ResolveAll ("glGrib.db"))
    {
      SQLite db (path);
      bool haskind = true;
      try
        {
          db.prepare ("SELECT kind FROM PALETTES LIMIT 1;");
        }
      catch (const std::exception &)
        {
          haskind = false;
        }
      SQLite::stmt st = db.prepare (haskind ? "SELECT hexa, kind FROM PALETTES WHERE name = ?;"
                                            : "SELECT hexa FROM PALETTES WHERE name = ?;");
      st.bindall (&key);
      if (haskind)
        found = st.fetchRow (&hexa, &kind);
      else
        found = st.fetchRow (&hexa);
      if (found)
        break;
    }

  if (! found)
    throw std::runtime_error ("Unknown palette " + key + " : not in table PALETTES of glGrib.db");

  for (size_t i = 0; 8 * i + 7 < hexa.length (); i++)
    {
      int r, g, b, a;
      if (sscanf (&hexa[8*i], "%2x%2x%2x%2x", &r, &g, &b, &a) != 4)
        throw std::runtime_error ("Cannot parse colours of palette " + key + " in glGrib.db");
      colors.push_back (OptionColor (r, g, b, a));
    }
  if (colors.size () < 2)
    throw std::runtime_error ("Palette " + key + " of glGrib.db has no colour");
  if ((kind != "gradient") && (kind != "classes"))
    throw std::runtime_error ("Palette " + key + " of glGrib.db : kind " + kind + ", not gradient or classes");
  pal.classes = kind == "classes";

  cache.insert (std::make_pair (key, pal));

  return pal;
}

const std::string str (size_t n)
{
  return std::to_string (n);
}

}

Palette::Palette (const OptionsPalette & o, float min, float max) : opts (o)
{
  checkOptions ();

  // User range if given, else range of the field
  if (isDefaultMin (opts.min))
    opts.min = min;
  if (isDefaultMax (opts.max))
    opts.max = max;

  if (opts.colors.size () == 0)
    {
      // Named palette : colours evenly spread over the range; the user
      // values serve only as labels of the colour bar
      const NamedPalette pal = namedPalette (opts.name);
      colors = pal.colors;
      rgba_mis = colors[0];
      colors.erase (colors.begin ());
      values = opts.values;
      if (opts.reverse.on)
        std::reverse (colors.begin (), colors.end ());
      widenRange (&opts.min, &opts.max);

      // Classes (P9 a) : one class per colour, equal intervals of the range, or
      // the user values if there is one more than colours; --palette.gradient.on
      // draws them as a gradient
      if (pal.classes && (! opts.gradient.on) && (colors.size () >= 2) 
       && (! isDefaultMin (opts.min)) && (! isDefaultMax (opts.max)))
        {
          if (values.size () != colors.size () + 1)
            values = linearRange (opts.min, opts.max, colors.size () + 1);
          else if (std::is_sorted (values.begin (), values.end ()))
            {
              opts.min = values.front ();
              opts.max = values.back ();
            }
          else
            throw std::runtime_error ("Palette : values must be in increasing order");
          exact = true;
          rgba.resize (1 + colors.size ());
          rgba[0] = toVec4 (rgba_mis);
          for (size_t i = 0; i < colors.size (); i++)
            rgba[1+i] = toVec4 (colors[i]);
          return;
        }

      createTable (true);
      return;
    }

  colors = opts.colors;
  values = opts.values;

  // Thresholds evenly spaced over the range, one class per colour
  if (values.size () == 0)
    values = linearRange (opts.min, opts.max, colors.size () + 1);

  // Generate values
  if (opts.generate.on)
    values = linearRange (values.front (), values.back (), opts.generate.levels);

  // Generate rainbow (HSV rotation)
  if (opts.rainbow.on)
    createRainbow ();

  // More colours than classes : the last ones are not used
  if ((! opts.fixed.on) && (values.size () >= 2) && (values.size () < colors.size ()))
    {
      std::cerr << "Warning : palette with " << colors.size () << " colours and " << values.size () 
                << " values; the last " << colors.size () - values.size () + 1 << " colours are not used" << std::endl;
      colors.resize (values.size () - 1);
    }

  const size_t nc = colors.size (), nv = values.size ();

  if (opts.fixed.on && (nv != nc + 1))
    throw std::runtime_error ("Fixed palette : " + str (nc) + " colours need " + str (nc + 1) 
                            + " values, not " + str (nv));
  if ((nv != nc) && (nv != nc + 1))
    throw std::runtime_error ("Palette : " + str (nc) + " colours need " + str (nc) + " values (gradient) or " 
                            + str (nc + 1) + " values (classes), not " + str (nv));
  for (size_t i = 1; i < nv; i++)
    if (values[i] < values[i-1])
      throw std::runtime_error ("Palette : values must be in increasing order");

  if (opts.reverse.on)
    std::reverse (colors.begin (), colors.end ());

  // Range of the thresholds, unless given by the user
  if (isDefaultMin (o.min))
    opts.min = values.front ();
  if (isDefaultMax (o.max))
    opts.max = values.back ();

  // Classes : one entry per class, looked up with the thresholds; values 
  // below the first threshold take the first colour, above the last the last
  exact = nv == nc + 1;

  if (exact)
    {
      rgba.resize (1 + nc);
      rgba[0] = toVec4 (rgba_mis);
      for (size_t i = 0; i < nc; i++)
        rgba[1+i] = toVec4 (colors[i]);
      return;
    }

  // A constant field: the range is widened so that the field takes
  // the colour of the middle of the palette
  widenRange (&opts.min, &opts.max);

  createTable (false);
}

void Palette::checkOptions () const
{
  if (opts.fixed.on && (opts.colors.size () == 0))
    throw std::runtime_error ("Fixed palette : colours are needed");
  if (opts.rainbow.on && (opts.colors.size () == 0))
    throw std::runtime_error ("Rainbow palette : colours are needed");
  if (opts.generate.on && (opts.colors.size () > 0) && (! opts.rainbow.on))
    {
      size_t nc = opts.colors.size (), nv = opts.generate.levels;
      if ((nv != nc) && (nv != nc + 1))
        throw std::runtime_error ("Palette : generate.levels " + str (nv) + " needs rainbow.on, or "
                                + str (nv - 1) + " or " + str (nv) + " colours, not " + str (nc));
    }
}

// Rainbow : colours between the first and the last colour, by interpolation
// of hue, saturation, value and alpha; the hue goes up (direct) or down

void Palette::createRainbow ()
{
  hsva_t hsva1 = rgba2hsva (colors.front ());
  hsva_t hsva2 = rgba2hsva (colors.back  ());

  float h1 = hsva1.h, h2 = hsva2.h;

  if (opts.rainbow.direct.on)
    while (h2 < h1)
      h2 += 360.0f;
  else
    while (h2 > h1)
      h2 -= 360.0f;

  // One colour per class; with two thresholds, a continuous rainbow (gradient)
  const int nv = values.size ();
  const int n = nv > 2 ? nv - 1 : 64;

  std::vector<OptionColor> rainbow (n);

  for (int i = 0; i < n; i++)
    {
      float c = n > 1 ? float (i) / float (n - 1) : 0.0f;
      float h = h1 * (1.0f - c) + h2 * c;
      float s = hsva1.s * (1.0f - c) + hsva2.s * c;
      float v = hsva1.v * (1.0f - c) + hsva2.v * c;
      float a = hsva1.a * (1.0f - c) + hsva2.a * c;
      rainbow[i] = hsva2rgba (hsva_t (h, s, v, a));
    }

  rainbow.front () = colors.front ();
  rainbow.back () = colors.back ();

  if (nv <= 2)
    values = linearRange (values.front (), values.back (), n);

  colors = rainbow;
}

// Table of a palette without classes : entry k (1 .. n-1) stands for
// the class [(k-1)/(n-1), k/(n-1)) of the range
// stretch : colours evenly spread from min to max (named palettes)
// otherwise : values are the positions of the colours (gradient)

void Palette::createTable (bool stretch)
{
  const int n = opts.ncolors;
  const int nc = colors.size ();

  rgba.resize (n);
  rgba[0] = toVec4 (rgba_mis);

  for (int k = 1; k < n; k++)
    {
      if (stretch)
        {
          // First and last colours at both ends of the range
          float pos = static_cast<float> (k - 1) / static_cast<float> (n - 2) * (nc - 1);
          int i = std::min (static_cast<int> (pos), nc - 1);
          rgba[k] = i == nc - 1 ? toVec4 (colors[i]) : mix (colors[i], colors[i+1], pos - i);
        }
      else
        {
          // Colours interpolated between the values; first and last colours at both ends
          float val = opts.min + static_cast<float> (k - 1) / static_cast<float> (n - 2) * (opts.max - opts.min);
          size_t j = std::upper_bound (values.begin (), values.end (), val) - values.begin ();
          if (j == 0)
            rgba[k] = toVec4 (colors.front ());
          else if (j >= values.size ())
            rgba[k] = toVec4 (colors.back ());
          else
            rgba[k] = mix (colors[j-1], colors[j], (val - values[j-1]) / (values[j] - values[j-1]));
        }
    }
}

void Palette::widenRange (float * min, float * max)
{
  if (isDefaultMin (*min) || isDefaultMax (*max))
    return;
  if (*max > *min)
    return;
  float d = *min == 0.0f ? 1.0f : 0.01f * std::abs (*min);
  *min = *min - d;
  *max = *max + d;
}

void Palette::set (Program * program) const
{
#include "shaders/include/palette/buffer_index.h"

  if (! rgba_buffer)
    {
      rgba_buffer = OpenGLBufferPtr<glm::vec4> (rgba);
      // Thresholds of a fixed palette, looked up by the shaders
      std::vector<float> v = exact ? values : std::vector<float> ();
      if (v.size () == 0)
        v.push_back (0.0f);
      values_buffer = OpenGLBufferPtr<float> (v);
    }

  program->set ("rgba_fixed", exact);
  program->set ("rgba_size", static_cast<int> (rgba.size ()));
  program->set ("rgba_nvalues", exact ? static_cast<int> (values.size ()) : 0);
  program->set ("palmin", opts.min);
  program->set ("palmax", opts.max);
  rgba_buffer->bind (GL_SHADER_STORAGE_BUFFER, palette_buffer_idx);
  values_buffer->bind (GL_SHADER_STORAGE_BUFFER, palette_values_buffer_idx);
}

bool operator== (const Palette & p1, const Palette & p2)
{
  return p1.isEqual (p2);
}

bool operator!= (const Palette & p1, const Palette & p2)
{
  return ! p1.isEqual (p2);
}

bool Palette::isEqual (const Palette & p) const
{
#define TEST(x) \
  if (x != p.x) return false;
  TEST (opts.min);
  TEST (opts.max);
  TEST (values);
  TEST (colors.size ());
  TEST (exact);
  TEST (opts.linear.on);
  TEST (opts.scale);
  TEST (opts.offset);
  TEST (rgba_mis);
  TEST (rgba);
#undef TEST
  return true;
}

// Same as paletteIndex of shaders/include/palette.h

int Palette::getColorIndex (const float val) const
{
  const int n = rgba.size ();

  if (n < 2)
    return 0;

  if (exact)
    {
      if (val < values.front ())
        return 1;
      if (val >= values.back ())
        return n - 1;
      int j = std::upper_bound (values.begin (), values.end (), val) - values.begin ();
      return std::min (j, n - 1);
    }

  if (opts.max > opts.min)
    {
      float x = (val - opts.min) / (opts.max - opts.min);
      float k = 1.0f + std::floor (static_cast<float> (n - 1) * x);
      return static_cast<int> (std::max (1.0f, std::min (k, static_cast<float> (n - 1))));
    }

  return n / 2;
}

const OptionColor Palette::getColor (const float val) const
{
  int k = getColorIndex (val);
  if (k == 0)
    return rgba_mis;
  const glm::vec4 & c = rgba[k];
  return OptionColor (to255 (c[0]), to255 (c[1]), to255 (c[2]), to255 (c[3]));
}

}
