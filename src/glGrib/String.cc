#include "glGrib/String.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Clear.h"
#include "glGrib/Utf8.h"
#include <algorithm>

#include <iostream>
#include <stdexcept>

namespace glGrib
{

namespace
{

// Draw the letters : triangles (0, 1, 2) and (0, 2, 3), corners from gl_VertexID.
// With a background color, the cells of the letters are filled first, then 
// the ink is drawn slightly in front, so that letters (which may overlap,
// with kerning) never hide each other
void drawLetters (Program * program, const Font & font, const OptionColor & color1, float halo, int len)
{
  // Halo (SDF fonts) or box of the background color
  halo = font.isSDF () ? std::min (halo, font.getMaxHalo ()) : 0.0f;
  program->set ("halo", halo);
  bool background = (color1.a > 0) && (halo <= 0.0f);

  if (background)
    {
      program->set ("pass", 0);
      glDrawArraysInstanced (GL_TRIANGLE_FAN, 0, 4, len);
      glEnable (GL_POLYGON_OFFSET_FILL);
      glPolygonOffset (-1.0f, -1.0f);
    }
  program->set ("pass", 1);
  glDrawArraysInstanced (GL_TRIANGLE_FAN, 0, 4, len);
  if (background)
    glDisable (GL_POLYGON_OFFSET_FILL);
}

}

StringTypes::align_t StringTypes::str2align 
  (const std::string & str)
{
#define S2A(x) do { if (str == #x) return x; } while (0)
    S2A (C);  S2A (N);  S2A (S); 
    S2A (W);  S2A (E);  S2A (NE); 
    S2A (SE); S2A (NW); S2A (SW);
#undef S2A
  return C;
}

template <bool SHARED, bool CHANGE>
template <bool OK>
typename std::enable_if<OK,String<SHARED,CHANGE> &>::type
String<SHARED,CHANGE>::operator=
   (const String<SHARED,CHANGE> & str)
{
  if (this != &str)
    {
      clear (this->d);
      this->VAID.clear ();
      if (str.d.ready)
        do_copy (str);
    }
  return *this;
}

template <>
void String<1,0>::do_copy (const String & str)
{
  d = str.d;   
  VAID = str.VAID;
}

template <>
void String<1,1>::do_copy (const String & str)
{
  d = str.d;   
  VAID = str.VAID;
}

template <>
void String<0,1>::do_copy (const String & str)
{
  setup (str.d.font, str.d.data, str.d.x, str.d.y, str.d.scale, 
         str.d.align, str.d.X, str.d.Y, str.d.Z, str.d.A);
  d.color0 = str.d.color0;
  d.color1 = str.d.color1;
  d.halo = str.d.halo;
  d.shared = str.d.shared;
  d.change = str.d.change;
}

template <bool SHARED, bool CHANGE>
void String<SHARED,CHANGE>::setup
  (const_FontPtr ff, const string_v & str, 
   const float_v & _x, const float_v & _y, 
   float s, const align_v & _align,
   const float_v & _X, const float_v & _Y,
   const float_v & _Z, const float_v & _A)
{
  d.data = str;
  d.x = _x;
  d.y = _y;
  d.X = _X; d.Y = _Y;
  d.Z = _Z; d.A = _A;
  d.align = _align;
  
  d.font = ff;
  d.scale = s;

  // Strings are UTF-8; the letters are the code points
  d.text.clear ();
  d.len = 0; // Total number of letters
  for (size_t i = 0; i < d.data.size (); i++)
    {
      d.text.push_back (utf8::decode (d.data[i]));
      d.len += d.text[i].size ();
    }

  float_v xy, uv, xyz, cell;
  layout (&xy, &uv, &xyz, &cell);

  d.vertexbuffer = OpenGLBufferPtr<float> (xy);
  d.uvbuffer = OpenGLBufferPtr<float> (uv);
  d.xyzbuffer = OpenGLBufferPtr<float> (xyz);
  d.cellbuffer = OpenGLBufferPtr<float> (cell);

  d.ready = true;
  
  if (! d.change)
    {
      d.x.clear ();
      d.y.clear ();
      d.X.clear ();
      d.Y.clear ();
      d.Z.clear ();
      d.A.clear ();
    }
}

template <bool SHARED, bool CHANGE>
void String<SHARED,CHANGE>::layout (float_v * xy, float_v * uv, float_v * xyz, float_v * cell) const
{
  using namespace StringTypes;

  xy->reserve (4 * d.len);
  uv->reserve (4 * d.len);
  xyz->reserve (4 * d.len);
  cell->reserve (4 * d.len);

  float dy = d.scale;
     
  float posb = dy * d.font->getPosBelow ();
  float posu = dy * d.font->getPosAbove ();
  float dym  = dy - posu - posb;

  float x0 = 0.0f, y0 = 0.0f; // last coordinates used

  // For each string
  for (size_t j = 0; j < d.text.size (); j++)
    {
      const std::u32string & str = d.text[j];
     
      float xx, yy; // Base position

      // Use coordinates if provided or compute position
      if (j < d.x.size ())
        xx = d.x[j];
      else
        xx = x0;

      // Use coordinates if provided or compute position
      if (j < d.y.size ())
        yy = d.y[j];
      else
        yy = y0 - dy;

      x0 = xx;
      y0 = yy;

      yy = yy - posb;
     
      // Width of the string : sum of the advances (computed as the length
      // times the advance for a fixed width font, which rounds the same way
      // as the pen positions)
      float width = 0.0f;
      if (d.font->getFixedAdvance () > 0.0f)
        width = str.size () * (d.scale * d.font->getFixedAdvance ());
      else
        for (size_t i = 0; i < str.size (); i++)
          {
            if (i > 0)
              width = width + d.scale * d.font->getKerning (str[i-1], str[i]);
            width = width + d.scale * d.font->getGlyph (str[i]).advance;
          }

      align_t _align;

      if (j < d.align.size ())
        _align = d.align[j];
      else
        _align = d.align[0];

      if (_align & CX)
        xx = xx - width / 2;
      else if (_align & EX)
        xx = xx - width;
     
      if (_align & CY)
        yy = yy - dym / 2;
      else if (_align & NY)
        yy = yy - dym;
     
      float X = 0.0f, Y = 0.0f, Z = 0.0f, A = 0.0f;
      
      // 2D setup : average position
      if (j < d.X.size ())
        X = d.X[j];
      else
        X = xx + width / 2;

      if (j < d.Y.size ())
        Y = d.Y[j];
      else
        Y = yy + dym / 2;

      if (j < d.Z.size ())
        Z = d.Z[j];

      A = j < d.A.size () ?  d.A[j] : 0.0f;

      for (size_t i = 0; i < str.size (); i++)
        {
          const Font::glyph_t & g = d.font->getGlyph (str[i]);

          // Kerning with the previous letter; the cell of the previous letter
          // extends to the pen
          if (i > 0)
            {
              float k = d.scale * d.font->getKerning (str[i-1], str[i]);
              if (k != 0.0f)
                {
                  xx = xx + k;
                  (*cell)[cell->size () - 2] += k;
                }
            }
     
          // Box of the glyph, relative to the pen on the baseline
          xy->push_back (xx + d.scale * g.bx);
          xy->push_back (yy + d.scale * g.by);
          xy->push_back (d.scale * g.w);
          xy->push_back (d.scale * g.h);
          uv->push_back (g.u0);
          uv->push_back (g.v0);
          uv->push_back (g.u1);
          uv->push_back (g.v1);
          xyz->push_back (X); 
          xyz->push_back (Y); 
          xyz->push_back (Z); 
          xyz->push_back (A * deg2rad); 
          // Cell of the letter, filled with the background color
          cell->push_back (xx);
          cell->push_back (yy);
          cell->push_back (d.scale * g.advance);
          cell->push_back (d.scale);
     
          // Advance
          xx = xx + d.scale * g.advance;
        }

    }
}

template <bool SHARED, bool CHANGE>
void String<SHARED,CHANGE>::setupVertexAttributes () const
{
  Program * program = d.font->getProgram ();

  auto pattr = program->getAttributeLocation ("letterPos");
  auto vattr = program->getAttributeLocation ("letterUV");
  auto xattr = program->getAttributeLocation ("letterXYZA");

  d.vertexbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (pattr); 
  glVertexAttribPointer (pattr, 4, GL_FLOAT, GL_FALSE, 0, nullptr); 
  glVertexAttribDivisor (pattr, 1);
  
  d.uvbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (vattr); 
  glVertexAttribPointer (vattr, 4, GL_FLOAT, GL_FALSE, 0, nullptr); 
  glVertexAttribDivisor (vattr, 1);
  
  d.xyzbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (xattr); 
  glVertexAttribPointer (xattr, 4, GL_FLOAT, GL_FALSE, 0, nullptr); 
  glVertexAttribDivisor (xattr, 1);

  auto cattr = program->getAttributeLocation ("letterCell");
  d.cellbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (cattr); 
  glVertexAttribPointer (cattr, 4, GL_FLOAT, GL_FALSE, 0, nullptr); 
  glVertexAttribDivisor (cattr, 1);
}

template <bool SHARED, bool CHANGE>
template <bool OK>
typename std::enable_if<OK,void>::type
String<SHARED,CHANGE>::do_update (const string_v & str)
{
  // The number and the lengths (in characters) of the strings are fixed at
  // setup : longer strings are truncated, extra strings dropped, missing ones 
  // left blank
  for (size_t i = 0; i < d.text.size (); i++)
    {
      std::u32string t = i < str.size () ? utf8::decode (str[i]) : std::u32string ();
      t.resize (d.text[i].size (), U' ');
      d.text[i] = t;
      d.data[i] = utf8::encode (t);
    }

  // Lay the letters out again : with a proportional font, the positions
  // depend on the text
  float_v xy, uv, xyz, cell;
  layout (&xy, &uv, &xyz, &cell);

  {
    auto b = d.vertexbuffer->map ();
    for (size_t i = 0; i < xy.size (); i++)
      b[i] = xy[i];
  }
  {
    auto b = d.uvbuffer->map ();
    for (size_t i = 0; i < uv.size (); i++)
      b[i] = uv[i];
  }
  {
    auto b = d.xyzbuffer->map ();
    for (size_t i = 0; i < xyz.size (); i++)
      b[i] = xyz[i];
  }
  {
    auto b = d.cellbuffer->map ();
    for (size_t i = 0; i < cell.size (); i++)
      b[i] = cell[i];
  }
}

template void String<1,1>::do_update (const string_v &);
template void String<0,1>::do_update (const string_v &);


template <bool SHARED, bool CHANGE>
void String2D<SHARED,CHANGE>::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  str.d.font->select ();

  Program * program = str.d.font->getProgram ();
  program->set ("MVP", MVP);
  program->set ("scaleXYZ", 1.0f);
  program->set ("texture", 0);
  program->set ("l3d", 0);
  program->set ("color0", str.d.color0);
  program->set ("color1", str.d.color1);

  str.VAID.bind ();
  drawLetters (program, *str.d.font, str.d.color1, str.d.halo, str.d.len);
  str.VAID.unbind ();
}

template <bool SHARED, bool CHANGE>
void String3D<SHARED,CHANGE>::render
  (const View & view, const OptionsLight & light) 
const
{
  if (! isReady ())
    return;

  str.d.font->select ();

  Program * program = str.d.font->getProgram ();

  view.setMVP (program);

  // The size of the letters is a fraction of the window height, as for 2D
  // text : 50 * length10 is the window height
  float length = view.fracToDistAtNadir (0.02f);

  program->set ("texture", 0);
  program->set ("l3d", 1);
  program->set ("ratio", view.getRatio ());
  program->set ("color0", str.d.color0);
  program->set ("color1", str.d.color1);
  program->set ("length10", length);
  program->set ("scaleXYZ", str.d.scaleXYZ);

  str.VAID.bind ();
  drawLetters (program, *str.d.font, str.d.color1, str.d.halo, str.d.len);
  str.VAID.unbind ();

  view.delMVP (program);
}


#define DEF(SHARED,CHANGE) \
template class String<SHARED,CHANGE>; \
template class String2D<SHARED,CHANGE>; \
template class String3D<SHARED,CHANGE>

DEF (1, 0);
DEF (0, 1);
DEF (1, 1);
DEF (0, 0);

}
