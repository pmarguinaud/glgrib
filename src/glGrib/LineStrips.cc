#include "glGrib/LineStrips.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Program.h"
#include "glGrib/Trigonometry.h"

#include <cmath>

namespace glGrib
{

void LineStrips::setup (const std::vector <float> & lonlat, const std::vector <unsigned int> & ind,
                        const style_t & style)
{
  // New lines in a layer already drawn (NP14 E) : the vertex array keeps the bindings of
  // the former buffers, it is made again at the next render
  VAID.clear ();

  wide = (width = style.width) > 0.0f;
  dash = (style.pattern != "") && ((length = style.length) > 0.0f);

  pattern.clear ();
  if (dash)
    for (size_t j = 0; j < style.pattern.length (); j++)
      pattern.push_back (style.pattern[j] == style.pattern[0]);

  vertexbuffer = OpenGLBufferPtr<float> ();
  elementbuffer = OpenGLBufferPtr<unsigned int> ();
  distancebuffer = OpenGLBufferPtr<float> ();

  if (! styled ())
    {
      vertexbuffer = OpenGLBufferPtr<float> (lonlat);
      elementbuffer = OpenGLBufferPtr<unsigned int> (ind);
      return;
    }

  // As FieldContour::isoline_data_t : a separator (latitude 2 pi) between strips; 
  // each segment is an instance reading 3 points (the third one for the join)
  std::vector<float> seq, dist;
  seq.reserve (2 * ind.size () + 4);
  if (dash)
    dist.reserve (ind.size () + 2);

  float x0 = 0.0f, y0 = 0.0f, z0 = 0.0f, d = 0.0f;
  bool first = true;

  auto separator = [&seq, &dist, &first, this] ()
  {
    seq.push_back (0.0f);
    seq.push_back (twopi);
    if (dash)
      dist.push_back (0.0f);
    first = true;
  };

  for (const auto i : ind)
    {
      if (i == OpenGL::restart)
        {
          if (! first)
            separator ();
          continue;
        }
      const float lon = lonlat[2*i+0], lat = lonlat[2*i+1];
      seq.push_back (lon);
      seq.push_back (lat);
      if (dash)
        {
          // Distance along the line on the unit sphere
          const float x = std::cos (lon) * std::cos (lat), y = std::sin (lon) * std::cos (lat), z = std::sin (lat);
          if (! first)
            d += std::sqrt ((x - x0) * (x - x0) + (y - y0) * (y - y0) + (z - z0) * (z - z0));
          dist.push_back (d);
          x0 = x; y0 = y; z0 = z;
        }
      first = false;
    }

  separator ();
  separator ();

  size = seq.size () / 2 - 2;
  vertexbuffer = OpenGLBufferPtr<float> (seq);
  if (dash)
    distancebuffer = OpenGLBufferPtr<float> (dist);
}

void LineStrips::setupVertexAttributes () const
{
  if (! styled ())
    {
      vertexbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (0); 
      glVertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 0, nullptr); 
      elementbuffer->bind (GL_ELEMENT_ARRAY_BUFFER);
      return;
    }

  // Attributes of the contour program (FieldContour::isoline_t::setupVertexAttributes)
  Program * program = Program::load ("CONTOUR");

  vertexbuffer->bind (GL_ARRAY_BUFFER);

  for (int j = 0; j < 3; j++)
    {
      auto attr = program->getAttributeLocation (std::string ("vertexLonLat") + std::to_string (j));
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 2, GL_FLOAT, GL_FALSE, 0, (const void *)(j * 2 * sizeof (float)));
      glVertexAttribDivisor (attr, 1);
    }

  for (int j = 0; j < 2; j++)
    {
      auto attr = program->getAttributeLocation (std::string ("vertexHeight") + std::to_string (j));
      glDisableVertexAttribArray (attr);
      glVertexAttrib1f (attr, 0.0f);
    }

  if (dash)
    distancebuffer->bind (GL_ARRAY_BUFFER);

  for (int j = 0; j < 2; j++)
    {
      auto attr = program->getAttributeLocation (std::string ("dist") + std::to_string (j));
      if (dash)
        {
          glEnableVertexAttribArray (attr);
          glVertexAttribPointer (attr, 1, GL_FLOAT, GL_FALSE, 0, (const void *)(j * sizeof (float))); 
          glVertexAttribDivisor (attr, 1);
        }
      else
        {
          glDisableVertexAttribArray (attr);
          glVertexAttrib1f (attr, 0.0f);
        }
    }

  if (wide)
    elements.bind ();
}

void LineStrips::render (const View & view, const OptionsLight & light) const
{
  if (! styled ())
    {
      VAID.bind ();
      glEnable (GL_PRIMITIVE_RESTART);
      glPrimitiveRestartIndex (OpenGL::restart);
      glDrawElements (GL_LINE_STRIP, getNumberOfIndices (), GL_UNSIGNED_INT, nullptr);
      glDisable (GL_PRIMITIVE_RESTART);
      VAID.unbind ();
      return;
    }

  // The contour program is in use (FieldContour::isoline_t::render)
  Program * program = Program::load ("CONTOUR");

  program->set ("dash", dash);
  if (dash)
    {
      program->set ("length", view.pixelToDistAtNadir (length));
      program->set ("N", static_cast<int> (pattern.size ()));
      program->set ("pattern", pattern);
    }

  VAID.bind ();
  if (wide)
    {
      program->set ("width", view.pixelToDistAtNadir (width));
      elements.drawInstanced (GL_TRIANGLES, size);
    }
  else
    {
      glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, size);
    }
  VAID.unbind ();
}

}
