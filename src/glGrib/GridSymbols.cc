#include "glGrib/GridSymbols.h"
#include "glGrib/Font.h"
#include "glGrib/Symbols.h"

#include <algorithm>

namespace glGrib
{

void GridSymbols::setup (const OptionsIsofillSymbol & o, const FillClasses & c, const_GeometryPtr g,
                         const BufferPtr<float> & d, float valmis)
{
  classes = c;
  data = d;

  GridPoints::options p;
  p.density = o.density;
  p.step = o.step;
  p.margin = *std::max_element (o.size.begin (), o.size.end ());
  p.what = "symbols";
  p.name = "isofill.symbol.step";
  p.keep = [c] (float v) { return c.symbols[c.getClass (v)].text != ""; };
  points.setup (p, g, d, valmis);

  strings.clear ();
  ready = true;
}

void GridSymbols::setScale (float s)
{
  // The strings may be shared with a clone of the field : they are made again
  if (s != scale)
    points.reset ();
  scale = s;
}

void GridSymbols::choose (const View & view) const
{
  if (! points.choose (view))
    return;

  strings.clear ();

  std::vector<std::vector<size_t>> rank (classes.symbols.size ());
  for (size_t k = 0; k < points.size (); k++)
    rank[classes.getClass (data[points.index (k)])].push_back (k);

  for (size_t i = 0; i < rank.size (); i++)
    {
      const size_t n = rank[i].size ();
      if (n == 0)
        continue;

      std::vector<float> X (n), Y (n), Z (n), A (n, 0.0f);
      for (size_t j = 0; j < n; j++)
        {
          const glm::vec3 & xyz = points.xyz (rank[i][j]);
          X[j] = xyz.x; Y[j] = xyz.y; Z[j] = xyz.z;
        }

      const auto & s = classes.symbols[i];
      FontPtr font = getGlGribFontPtr (OptionsFont (s.font, s.size));
      float cx, cy;
      centreInk (font, s.text, s.size, &cx, &cy);

      auto str = std::make_shared<String3D<0,0>> ();
      str->setup (font, std::vector<std::string> (n, s.text), X, Y, Z, A, s.size, StringTypes::C, cx, cy);
      str->setForegroundColor (s.color);
      str->setBackgroundColor (OptionColor (0, 0, 0, 0));
      str->setScale (scale);
      strings.push_back (str);
    }
}

void GridSymbols::render (const View & view) const
{
  if (! ready)
    return;

  choose (view);

  // In front of the field, as the values (GridValues::render)
  GLint func;
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  glDepthFunc (view.isPlane () ? GL_LESS : GL_ALWAYS);

  for (const auto & s : strings)
    s->render (view, OptionsLight ());

  glDepthFunc (func);
}

}
