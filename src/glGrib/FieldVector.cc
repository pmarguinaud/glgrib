#include "glGrib/FieldVector.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Clear.h"
#include "glGrib/VectorStyle.h"

#include <iostream>

namespace glGrib
{

FieldVector * FieldVector::clone () const
{
  FieldVector * fld = new FieldVector (Field::Privatizer ());
  *fld = *this;
  return fld;
}

template <>
void FieldVector::scalar_t::setupVertexAttributes () const
{
  Program * program = Program::load ("SCALAR");

  const auto & geometry = field->getGeometry ();

  // Norm/direction

  // Position
  geometry->bindCoordinates (program->getAttributeLocation ("vertexLonLat"));
  
  // Norm
  field->d.buffer_n->bind (GL_ARRAY_BUFFER);

  auto vattr = program->getAttributeLocation ("vertexVal");
  glEnableVertexAttribArray (vattr); 
  glVertexAttribPointer (vattr, 1, getOpenGLType<T> (), GL_TRUE, 
                         sizeof (T), nullptr); 

  geometry->bindTriangles ();

  field->bindHeight (program->getAttributeLocation ("vertexHeight"));

}

template <>
void FieldVector::vector_t::setupVertexAttributes () const
{
  Program * program = Program::load ("VECTOR");

  const auto & geometry = field->getGeometry ();

  // Vector : one instance per arrow kept by sample (compact buffers, see compact)

  const auto & d = field->d;

  // Grid point index
  d.buffer_k->bind (GL_ARRAY_BUFFER);
  auto kattr = program->getAttributeLocation ("vertexIndex");
  glEnableVertexAttribArray (kattr); 
  glVertexAttribIPointer (kattr, 1, GL_UNSIGNED_INT, sizeof (unsigned int), nullptr); 
  glVertexAttribDivisor (kattr, 1);  

  // Position, when the geometry stores coordinates
  auto pattr = program->getAttributeLocation ("vertexLonLat");
  if (d.buffer_ck)
    {
      d.buffer_ck->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (pattr);
      glVertexAttribPointer (pattr, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
      glVertexAttribDivisor (pattr, 1);  
    }
  else
    {
      glDisableVertexAttribArray (pattr);
    }
  
  // Norm
  d.buffer_nk->bind (GL_ARRAY_BUFFER);
  auto nattr = program->getAttributeLocation ("vertexVal_n");
  glEnableVertexAttribArray (nattr); 
  glVertexAttribPointer (nattr, 1, getOpenGLType<T> (), GL_TRUE, 
                         sizeof (T), nullptr); 
  glVertexAttribDivisor (nattr, 1);  

  // Direction
  d.buffer_dk->bind (GL_ARRAY_BUFFER);
  auto dattr = program->getAttributeLocation ("vertexVal_d");
  glEnableVertexAttribArray (dattr); 
  glVertexAttribPointer (dattr, 1, getOpenGLType<T> (), GL_TRUE, 
                         sizeof (T), nullptr); 
  glVertexAttribDivisor (dattr, 1);  

  // Height
  auto hattr = program->getAttributeLocation ("vertexHeight");
  if (d.buffer_hk)
    {
      d.buffer_hk->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (hattr);
      glVertexAttribPointer (hattr, 1, getOpenGLType<T> (), GL_TRUE, 0, nullptr);
      glVertexAttribDivisor (hattr, 1);  
    }
  else
    {
      glDisableVertexAttribArray (hattr);
      glVertexAttrib1f (hattr, 0.0f);
    }

  // Value of the colour
  auto cattr = program->getAttributeLocation ("vertexVal_c");
  if (d.buffer_vk)
    {
      d.buffer_vk->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (cattr);
      glVertexAttribPointer (cattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
      glVertexAttribDivisor (cattr, 1);
    }
  else
    {
      glDisableVertexAttribArray (cattr);
    }

  elements.bind ();
}

// Field whose values give the colours of the arrows

void FieldVector::loadColors (Loader * ld)
{
  const auto & path = opts.vector.color.path;

  if (path.empty ())
    return;

  // A single field is used for all the time steps
  const float slot = path.size () > 1 ? opts.slot : 0.0f;

  if (! Geometry::load (ld, path[static_cast<int> (slot)], opts.geometry)->isEqual (*getGeometry ()))
    throw std::runtime_error ("The wind and the field of vector.color.path have different grids");

  BufferPtr<float> data;
  FieldMetadata m;
  ld->load (&data, Loader::Request (path, slot).setMissing (opts.missing).setUnits (opts.vector.color.units), opts.geometry, &m);

  d.packed_c = packColors (&data[0], getGeometry ()->getNumberOfPoints (), m.valmis, &d.min_c, &d.max_c);
  d.palette_c = Palette (opts.vector.color.palette, d.min_c, d.max_c);
}

void FieldVector::setup 
  (const Field::Privatizer, Loader * ld, 
   const OptionsField & o)
{
  opts = o;

  FieldMetadata meta_u, meta_v;
  FieldMetadata meta_n, meta_d;

  BufferPtr<float> data_u, data_v;


  ld->load (&data_u, Loader::Request (opts.path, opts.slot).setComponent (0, 2).setDiff (opts.diff.on).setMissing (opts.missing)
            .setUnits (opts.units),
            opts.geometry, &meta_u);
  ld->load (&data_v, Loader::Request (opts.path, opts.slot).setComponent (1, 2).setDiff (opts.diff.on).setMissing (opts.missing)
            .setUnits (opts.units),
            opts.geometry, &meta_v);

  setGeometry (ld->loadVectorGeometry (opts.path, opts.geometry, opts.slot));


  const auto & geometry = getGeometry ();
  const int numberOfPoints = geometry->getNumberOfPoints ();

  BufferPtr<float> data_n, data_d;

  Loader::uv2nd 
    (geometry, data_u, data_v, data_n, data_d, 
     meta_u, meta_v, meta_n, meta_d);

  d.buffer_n = OpenGLBufferPtr<T> (numberOfPoints);

  pack (data_n, numberOfPoints, 
        meta_n.valmin, meta_n.valmax, meta_n.valmis, 
        d.buffer_n);

  loadHeight (d.buffer_n, ld, meta_n);

  // Packed norm, direction and height kept on the CPU : the arrows are copied from them
  // to compact buffers each time they are chosen again (reSample)
  auto readBack = [numberOfPoints] (const OpenGLBufferPtr<T> & buf, std::vector<T> & v)
  {
    v.resize (numberOfPoints);
    buf->bind (GL_ARRAY_BUFFER);
    glGetBufferSubData (GL_ARRAY_BUFFER, 0, numberOfPoints * sizeof (T), v.data ());
    glBindBuffer (GL_ARRAY_BUFFER, 0);
  };

  {
    OpenGLBufferPtr<T> buffer_d (numberOfPoints);
    pack (data_d, numberOfPoints,
          meta_d.valmin, meta_d.valmax, meta_d.valmis, 
          buffer_d);
    readBack (buffer_d, d.packed_d);
  }

  readBack (d.buffer_n, d.packed_n);

  if (heightbuffer && (heightbuffer != d.buffer_n))
    readBack (heightbuffer, d.packed_h);

  loadColors (ld);

  const int npts = opts.vector.density;

  std::vector<int> kept;
  float spacing = geometry->sample (kept, npts);

  compact (kept);

  meta.push_back (meta_n);
  meta.push_back (meta_d);

  // Labels (highs and lows, values) of the norm
  setupLabels (data_n);

  if (opts.no_value_pointer.on)
    {
      clear (data_n);
      clear (data_d);
    }

  values.push_back (data_n);
  values.push_back (data_d);

  // Length of an arrow of the reference speed (the shader multiplies by N / arrow_ref) :
  // the distance between the arrows kept by sample
  d.vscale = opts.vector.scale * spacing;

  palette = Palette (opts.palette, getNormedMinValue (), getNormedMaxValue ());
  
  setReady ();
}

template <>
void FieldVector::scalar_t::render
   (const View & view, 
    const OptionsLight & light) 
const
{
  const auto & opts = field->opts;
  const auto & palette = field->palette;
  float scale0 = opts.scale;

  std::vector<float> valmax = field->getMaxValue ();
  std::vector<float> valmin = field->getMinValue ();

  Program * program = Program::load ("SCALAR");
  program->use ();

  const auto & geometry = field->getGeometry ();

  geometry->setProgramParameters (program);

  view.setMVP (program);
  program->set (light);
  field->palette.set (program);

  // The norm is drawn at the scale of the field, like a scalar field, but its
  // depth is pushed back a little, so that lines at the same scale (arrows,
  // streamlines, coastlines) stay in front of it

  // SCALAR is shared with the scalar fields : every uniform is set, so that
  // none keeps the value of the last scalar field drawn
  program->set ("scale0", scale0);
  program->set ("valmin", valmin[0]);
  program->set ("valmax", valmax[0]);
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());
  program->set ("height_scale", field->height_scale);
  program->set ("height_offset", field->height_offset);
  program->set ("Nmax", 255.0f);
  program->set ("discrete", false);
  program->set ("dinteger", false);
  program->set ("smoothed", false);
  program->set ("lreverse", false);
  program->set ("RGBAM", OptionColor (0, 0, 0, 0));
  program->set ("mpiview_scale", 0.0f);
  program->set ("useVertexMask", false);
  program->set ("frame", 0);
  program->set ("reliefLight", light.on && opts.geometry.height.on);

  glEnable (GL_POLYGON_OFFSET_FILL);
  glPolygonOffset (1.0f, 64.0f);
  geometry->renderTriangles ();
  glDisable (GL_POLYGON_OFFSET_FILL);

  view.delMVP (program);
}


namespace
{

class arrow_t
{
public:
  // Filled : triangles of list _list of the elements
  static arrow_t filled (int _numPoints, int _list)
  {
    arrow_t a (_numPoints);
    a.list = _list;
    a.fillable = true;
    return a;
  }
  arrow_t (int _numPoints, GLenum _linemode = GL_LINE_STRIP) 
      : numPoints (_numPoints), fillable (false), linemode (_linemode) {}
  // Shape of filled arrows : list of the elements of the vertex array
  int list = -1;
  // Number of points for each arrow kind
  int numPoints;
  bool fillable;
  GLenum linemode = GL_LINE_STRIP;
  void render (const OpenGLElements & elements, int numberOfPoints, bool fill) const
  {
    if (fillable && fill)
      elements.drawInstanced (GL_TRIANGLES, numberOfPoints, list);
    else
      glDrawArraysInstanced (linemode, 0, numPoints, numberOfPoints); 
  }
};

}

template <>
void FieldVector::vector_t::render 
   (const View & view, 
    const OptionsLight & light) 
const
{
  const auto & opts = field->opts;

  std::vector<float> valmax = field->getMaxValue ();
  std::vector<float> valmin = field->getMinValue ();

// Display vectors

  Program * program = Program::load ("VECTOR");
  program->use ();

  const auto & geometry = field->getGeometry ();

  geometry->setProgramParameters (program);

  view.setMVP (program);
  program->set (light);

  // Colours : from the speed, or from the field vector.color.path
  const bool lcolor = ! field->d.packed_c.empty ();
  const auto & palette = lcolor ? field->d.palette_c : field->palette;
  palette.set (program);

  program->set ("color_val", lcolor);
  program->set ("scale0", opts.scale);
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());
  program->set ("valmin_n", valmin[0]);
  program->set ("valmax_n", valmax[0]);
  program->set ("valmin_d", valmin[1]);
  program->set ("valmax_d", valmax[1]);
  program->set ("valmin", lcolor ? field->d.min_c : valmin[0]);
  program->set ("valmax", lcolor ? field->d.max_c : valmax[0]);
  program->set ("vscale", field->d.vscale);
  program->set ("height_scale", field->height_scale);
  program->set ("height_offset", field->height_offset);

  const arrow_t * arrow = nullptr;
  arrow_t barbs (0);


  if (opts.vector.arrow.on)
    {
      program->set ("color0", field->d.packed_c.empty () ? opts.vector.arrow.color : OptionColor (0, 0, 0, 0));
      program->set ("arrow_fixed", opts.vector.arrow.fixed.on);
      program->set ("arrow_min", opts.vector.arrow.min);
      // Speed drawn with the length of the distance between arrows
      program->set ("arrow_ref", opts.vector.arrow.ref > 0.0f ? opts.vector.arrow.ref : valmax[0]);
      program->set ("head", opts.vector.arrow.head_size);
      // Minimum head size, from pixels to a distance on the sphere
      program->set ("head_min", view.pixelToDistAtNadir (opts.vector.arrow.head_min));
     
      static const std::vector<arrow_t> arrows =
      {
        arrow_t (5),
        arrow_t::filled (8, 0),
        arrow_t::filled (8, 1),
      };
     
      int kind = std::min (int (arrows.size () - 1), std::max (opts.vector.arrow.kind, 0));

      program->set ("arrow_kind", kind);

      arrow = &arrows[kind];
    }
  else if (opts.vector.barb.on)
    {
      program->set ("color0", field->d.packed_c.empty () ? opts.vector.barb.color : OptionColor (0, 0, 0, 0));

      barbs = arrow_t (setBarbs (program, opts.vector, field->d.vscale * opts.vector.barb.shaft, valmax[0]), GL_LINES);
      arrow = &barbs;
    }

  setOrigin (program, opts.vector, view);

  // One instance per arrow kept by sample
  arrow->render (elements, field->d.nkept, opts.vector.arrow.fill.on);

  renderOrigin (program, opts.vector, view, field->d.nkept);

  view.delMVP (program);
}

void FieldVector::render 
  (const View & view, 
   const OptionsLight & light) 
const
{
  if (opts.vector.arrow.on || opts.vector.barb.on)
    vector.VAID.render (view, light);
  if (opts.vector.norm.on)
    scalar.VAID.render (view, light);

  renderLabels (view);

  renderFrame (view);
}

void FieldVector::reSample (const View & view)
{
  if (d.packed_d.empty ())
    return; 

  const OptionsView & view_opts = view.getOptions ();
  float w = view_opts.distance * deg2rad * view_opts.fov;

  const int npts = 2 * opts.vector.density / w;

  const auto & geometry = getGeometry ();

  std::vector<int> kept;
  float spacing = geometry->sample (kept, npts);

  compact (kept);

  d.vscale = opts.vector.scale * spacing;
}

void FieldVector::compact (const std::vector<int> & kept)
{
  // Arrows kept by sample, without the points where the wind is missing (direction 0),
  // (or the value of its colour), copied to compact buffers, so that only they are drawn (one instance each)

  const auto & geometry = getGeometry ();

  std::vector<unsigned int> k;
  std::vector<T> nk, dk, hk;
  std::vector<float> ck;

  k.reserve (kept.size ());
  for (int i : kept)
    if ((d.packed_d[i] != 0) && (d.packed_c.empty () || (d.packed_c[i] > 0.0f)))
      k.push_back (i);

  // Keep the buffers non-empty
  d.nkept = k.size ();
  if (k.empty ())
    k.push_back (0);

  const int n = k.size ();

  nk.resize (n);
  dk.resize (n);
  for (int j = 0; j < n; j++)
    {
      nk[j] = d.packed_n[k[j]];
      dk[j] = d.packed_d[k[j]];
    }

  if (! d.packed_c.empty ())
    {
      std::vector<float> vk (n);
      for (int j = 0; j < n; j++)
        vk[j] = d.packed_c[k[j]];
      d.buffer_vk = OpenGLBufferPtr<float> (vk);
    }

  if (heightbuffer)
    {
      const std::vector<T> & h = d.packed_h.empty () ? d.packed_n : d.packed_h;
      hk.resize (n);
      for (int j = 0; j < n; j++)
        hk[j] = h[k[j]];
    }

  // When the geometry stores coordinates, the shader does not compute them from the index :
  // the coordinates of the arrows are computed here (mapping the stored ones is slow)
  if (geometry->getVertexBuffer ())
    {
      ck.resize (2 * n);
#pragma omp parallel for
      for (int j = 0; j < n; j++)
        geometry->index2latlon (k[j], &ck[2*j+1], &ck[2*j+0]);
    }

  d.buffer_k  = OpenGLBufferPtr<unsigned int> (k);
  d.buffer_nk = OpenGLBufferPtr<T> (nk);
  d.buffer_dk = OpenGLBufferPtr<T> (dk);
  d.buffer_hk = hk.empty () ? OpenGLBufferPtr<T> () : OpenGLBufferPtr<T> (hk);
  d.buffer_ck = ck.empty () ? OpenGLBufferPtr<float> () : OpenGLBufferPtr<float> (ck);

  // The vertex array is set up again with the new buffers
  vector.VAID.clear ();
}

void FieldVector::reSize (const View & view)
{
  reSample (view);
}


}


