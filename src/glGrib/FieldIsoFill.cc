#include "glGrib/FieldIsoFill.h"
#include "glGrib/Levels.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Clear.h"

#include <iostream>
#include <algorithm>

#include <glm/glm.hpp>


namespace glGrib
{

FieldIsoFill * FieldIsoFill::clone () const
{
  FieldIsoFill * fld = new FieldIsoFill (Field::Privatizer ());
  *fld = *this;
  return fld;
}

void FieldIsoFill::setupVertexAttributes () const
{
  Program * program = Program::load ("ISOFILL");

  const auto & geometry = getGeometry ();

  // Triangles of the grid
  geometry->bindTriangles ();

  // Coordinates
  auto pattr = program->getAttributeLocation ("vertexLonLat");
  geometry->bindCoordinates (pattr);

  // Values
  auto vattr = program->getAttributeLocation ("vertexVal");
  d.valuebuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (vattr);
  glVertexAttribPointer (vattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
}

void FieldIsoFill::setup (const Field::Privatizer, Loader * ld, const OptionsField & o)
{
  opts = o;

  FieldMetadata meta1;
  BufferPtr<float> data;
  ld->load (&data, Loader::Request (opts.path, opts.slot).setDiff (opts.diff.on).setMissing (opts.missing)
            .setUnits (opts.units),
            opts.geometry, &meta1);
  meta.push_back (meta1);

  palette = Palette (opts.palette, getNormedMinValue (), getNormedMaxValue ());

  setGeometry (Geometry::load (ld, opts.path[int (opts.slot)], opts.geometry));

  setupLabels (data);

  setupFragment (data, meta1, Levels (opts.isofill, meta1.valmin, meta1.valmax, "isofill").values);

  if (opts.no_value_pointer.on)
    clear (data);

  values.push_back (data);

  setReady ();
}

void FieldIsoFill::setupFragment (const BufferPtr<float> & data, const FieldMetadata & meta1, 
                                  std::vector<float> levels)
{
  // Levels sorted, without duplicates
  std::sort (levels.begin (), levels.end ());
  levels.erase (std::unique (levels.begin (), levels.end ()), levels.end ());

  const int n = levels.size ();

  // Color of each band : palette color of the middle of the band; the outer
  // bands are given the width of their neighbour (or reach the min/max of the field)
  std::vector<glm::vec4> colors (n + 1);
  std::vector<OptionColor> bandcolors (n + 1);

  for (int i = 0; i <= n; i++)
    {
      float v;
      if (n == 0)
        {
          v = (meta1.valmin + meta1.valmax) / 2.0f;
        }
      else if (i == 0)
        {
          if (n > 1)
            v = levels[0] - (levels[1] - levels[0]) / 2.0f;
          else if (meta1.valmin < levels[0])
            v = (meta1.valmin + levels[0]) / 2.0f;
          else
            v = levels[0] - 1.0f;
        }
      else if (i == n)
        {
          if (n > 1)
            v = levels[n-1] + (levels[n-1] - levels[n-2]) / 2.0f;
          else if (meta1.valmax > levels[n-1])
            v = (meta1.valmax + levels[n-1]) / 2.0f;
          else
            v = levels[n-1] + 1.0f;
        }
      else
        {
          v = (levels[i-1] + levels[i]) / 2.0f;
        }

      OptionColor c = palette.getColor (v);
      bandcolors[i] = c;
      colors[i] = glm::vec4 (c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f);
    }

  // Nothing outside of the levels : colours of the neighbours for the blending of the edges
  if (! opts.isofill.outside.on)
    for (int i : {0, n})
      {
        if (n > 1)
          colors[i] = colors[i == 0 ? 1 : n - 1];
        colors[i].a = 0.0f;
      }

  if (opts.isofill.pattern.on || opts.isofill.symbol.on)
    {
      d.classes.levels = levels;
      d.classes.colors = colors;
      if (opts.isofill.pattern.on)
        d.classes.setPatterns (opts.isofill.pattern, colors.size ());
      if (opts.isofill.symbol.on)
        {
          d.classes.setSymbols (opts.isofill.symbol, bandcolors);
          if (! opts.isofill.outside.on)
            d.classes.symbols[0].text = d.classes.symbols[n].text = "";
          d.symbols.setup (opts.isofill.symbol, d.classes, getGeometry (), data, meta1.valmis);
          d.symbols.setScale (opts.scale);
        }
      // No background either (shaders/include/isofill/pattern.h)
      if (! opts.isofill.outside.on)
        d.classes.patterns[0].x = d.classes.patterns[n].x = -1.0f;
      d.bandpatternbuffer = OpenGLBufferPtr<glm::vec4> (d.classes.patterns.size (), d.classes.patterns.data ());
    }

  // Buffers must not be empty
  if (n == 0)
    levels.push_back (0.0f);

  d.nlevels = n;
  d.valmis = meta1.valmis;
  d.levelbuffer = OpenGLBufferPtr<float> (levels.size (), levels.data ());
  d.bandcolorbuffer = OpenGLBufferPtr<glm::vec4> (colors.size (), colors.data ());

  const int size = getGeometry ()->size ();
  d.valuebuffer = OpenGLBufferPtr<float> (size, &data[0]);
}

void FieldIsoFill::renderFragment (const View & view, const OptionsLight & light) const
{
#include "shaders/include/isofill/buffer_index.h"

  Program * program = Program::load ("ISOFILL");
  program->use ();

  view.setMVP (program);
  program->set ("scale0", opts.scale);
  program->set ("valmis", d.valmis);
  program->set ("nlevels", d.nlevels);
  program->set ("smoothed", opts.isofill.smooth.on);
  program->set ("patterned", ! d.classes.empty ());
  program->set (light);

  if (! d.classes.empty ())
    {
      program->set ("patternBackground", d.classes.background);
      d.bandpatternbuffer->bind (GL_SHADER_STORAGE_BUFFER, isofill_patterns_idx);
    }

  d.levelbuffer->bind (GL_SHADER_STORAGE_BUFFER, isofill_levels_idx);
  d.bandcolorbuffer->bind (GL_SHADER_STORAGE_BUFFER, isofill_colors_idx);

  d.VAID.bind ();
  getGeometry ()->renderTriangles ();
  d.VAID.unbind ();

  view.delMVP (program);
}

void FieldIsoFill::render (const View & view, const OptionsLight & light) const
{
  if (opts.scalar.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_LINE);

  // Symbols alone : the bands are not filled
  if (opts.isofill.pattern.on || (! opts.isofill.symbol.on))
    renderFragment (view, light);

  if (opts.scalar.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_FILL);
}

void FieldIsoFill::renderFront (const View & view, const OptionsLight & light) const
{
  d.symbols.render (view);

  Field::renderFront (view, light);
}

}
