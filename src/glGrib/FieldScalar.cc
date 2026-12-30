#include "glGrib/FieldScalar.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Clear.h"

#include <iostream>
#include <algorithm>
#include <vector>
#include <limits>
#include <cmath>

namespace glGrib
{

template <int N>
FieldScalar<N> * FieldScalar<N>::clone () const
{
  FieldScalar<N> * fld = new FieldScalar<N> (Field::Privatizer ());
  *fld = *this;
  return fld;
}

template <int N>
void FieldScalar<N>::scalar_t::setupVertexAttributes () const
{
  auto program = this->getProgram ();
  const auto & field = this->field;

  const auto & geometry = field->getGeometry ();

  // Coordinates
  geometry->bindCoordinates (program->getAttributeLocation ("vertexLonLat"));

  // Values
  auto vattr = program->getAttributeLocation ("vertexVal");
  field->colorbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (vattr); 
  glVertexAttribPointer (vattr, 1, getOpenGLType<T> (), GL_TRUE, 0,  nullptr); 

  // Height
  field->bindHeight (program->getAttributeLocation ("vertexHeight"));

  // MPI view
  auto mattr = program->getAttributeLocation ("vertexMPIView");
  if (field->opts.mpiview.on)
    {
      field->mpivbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (mattr); 
      glVertexAttribPointer (mattr, 3, GL_FLOAT, GL_FALSE, 0, nullptr); 
    }
  else
    {
      glDisableVertexAttribArray (mattr);
      glVertexAttrib3f (mattr, 0.0f, 0.0f, 0.0f);
    }

  // Mask
  field->bindMask (program->getAttributeLocation ("vertexMask"));

  // Triangles
  geometry->bindTriangles (field->opts.geometry.subgrid.on ? 1 : 0);
}

template <int N>
void FieldScalar<N>::points_t::setupVertexAttributes () const
{
  auto program = this->getProgram ();
  const auto & field = this->field;
  const auto & geometry = field->getGeometry ();

  // Coordinates
  auto pattr = program->getAttributeLocation ("vertexLonLat");
  geometry->bindCoordinates (pattr);
  glVertexAttribDivisor (pattr, 1);
  
  // Values
  auto vattr = program->getAttributeLocation ("vertexVal");
  field->colorbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (vattr); 
  glVertexAttribPointer (vattr, 1, getOpenGLType<T> (), GL_TRUE, 0, nullptr); 
  glVertexAttribDivisor (vattr, 1);

  // Height
  auto hattr = program->getAttributeLocation ("vertexHeight");
  field->bindHeight (hattr);
  glVertexAttribDivisor (hattr, 1);

  // MPI view
  auto mattr = program->getAttributeLocation ("vertexMPIView");
  if (field->opts.mpiview.on)
    {
      field->mpivbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (mattr); 
      glVertexAttribPointer (mattr, 3, GL_FLOAT, GL_FALSE, 0, nullptr); 
      glVertexAttribDivisor (mattr, 1);
    }
  else
    {
      glDisableVertexAttribArray (mattr);
      glVertexAttrib3f (mattr, 0.0f, 0.0f, 0.0f);
    }

  // Mask
  auto kattr = program->getAttributeLocation ("vertexMask");
  field->bindMask (kattr);
  glVertexAttribDivisor (kattr, 1);

  // Boundaries (discrete mode)
  auto battr = program->getAttributeLocation ("vertexBound");
  if (field->boundbuffer)
    {
      field->boundbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (battr); 
      glVertexAttribPointer (battr, 1, GL_FLOAT, GL_FALSE, 0, nullptr); 
      glVertexAttribDivisor (battr, 1);
    }
  else
    {
      glDisableVertexAttribArray (battr);
      glVertexAttrib1f (battr, 0.0f);
    }

  // Gradient of the height (relief light)
  auto gattr = program->getAttributeLocation ("vertexGrad");
  if (field->gradbuffer)
    {
      field->gradbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (gattr); 
      glVertexAttribPointer (gattr, 3, GL_FLOAT, GL_FALSE, 0, nullptr); 
      glVertexAttribDivisor (gattr, 1);
    }
  else
    {
      glDisableVertexAttribArray (gattr);
      glVertexAttrib3f (gattr, 0.0f, 0.0f, 0.0f);
    }

  elements.bind ();
}

// Points with height: gradient of the height on the unit sphere at each
// grid point (least squares fit over the neighbours, in the tangent plane),
// with the heights seen by the shader (normalized packed values); the
// vertex shader makes the normal to the relief from it, as the triangles 
// get it from the derivatives of the relief position
template <int N>
void FieldScalar<N>::setupHeightGradient ()
{
  const auto & geometry = this->getGeometry ();
  const int size = geometry->getNumberOfPoints ();
  const double tmax = static_cast<double> (std::numeric_limits<T>::max ());

  std::vector<glm::dvec3> xyz (size);
  std::vector<double> height (size);

  {
    auto h = this->heightbuffer->map ();
#pragma omp parallel for
    for (int jglo = 0; jglo < size; jglo++)
      {
        float lon, lat;
        geometry->index2latlon (jglo, &lat, &lon);
        xyz[jglo] = glm::dvec3 (lonlat2xyz (glm::vec2 (lon, lat)));
        height[jglo] = static_cast<double> (h[jglo]) / tmax;
      }
  }

  gradbuffer = OpenGLBufferPtr<float> (3 * size);
  auto grad = gradbuffer->map ();

#pragma omp parallel 
  {
    std::vector<int> neigh;
#pragma omp for
    for (int jglo = 0; jglo < size; jglo++)
      {
        const glm::dvec3 & x = xyz[jglo];
        // Tangent basis
        glm::dvec3 a = std::abs (x.z) < 0.9 ? glm::dvec3 (0.0, 0.0, 1.0) : glm::dvec3 (1.0, 0.0, 0.0);
        glm::dvec3 e1 = glm::normalize (glm::cross (a, x));
        glm::dvec3 e2 = glm::cross (x, e1);

        geometry->getPointNeighbours (jglo, &neigh);

        double s11 = 0.0, s12 = 0.0, s22 = 0.0, b1 = 0.0, b2 = 0.0;
        for (auto jglh : neigh)
          {
            glm::dvec3 d = xyz[jglh] - x;
            double u = glm::dot (d, e1), v = glm::dot (d, e2);
            double dh = height[jglh] - height[jglo];
            s11 += u * u; s12 += u * v; s22 += v * v;
            b1 += u * dh; b2 += v * dh;
          }

        double det = s11 * s22 - s12 * s12;
        glm::dvec3 g (0.0, 0.0, 0.0);
        if (det > 1.0e-12 * (s11 + s22) * (s11 + s22))
          g = ((s22 * b1 - s12 * b2) / det) * e1 + ((s11 * b2 - s12 * b1) / det) * e2;

        grad[3*jglo+0] = static_cast<float> (g.x);
        grad[3*jglo+1] = static_cast<float> (g.y);
        grad[3*jglo+2] = static_cast<float> (g.z);
      }
  }
}

// Points in discrete mode: a point lies on a boundary when one of its
// neighbours has another value (the triangles draw a band there)
template <int N>
void FieldScalar<N>::setupBoundaries (const BufferPtr<float> & data)
{
  const auto & geometry = this->getGeometry ();
  const int size = geometry->getNumberOfPoints ();

  boundbuffer = OpenGLBufferPtr<float> (size);
  auto bound = boundbuffer->map ();

#pragma omp parallel 
  {
    std::vector<int> neigh;
#pragma omp for
    for (int jglo = 0; jglo < size; jglo++)
      {
        geometry->getPointNeighbours (jglo, &neigh);
        bound[jglo] = std::any_of (neigh.begin (), neigh.end (), 
                                   [&] (int jglh) { return data[jglh] != data[jglo]; }) 
                    ? 1.0f : 0.0f;
      }
  }
}

static void mergeRegion (const std::vector<float> & values, const_GeometryPtr geometry, 
                         BufferPtr<float> & data, FieldMetadata & meta, const OptionsField & opts)
{
  const int sz = geometry->size ();

  const bool def = opts.scalar.widen.merge.defaultValue () == opts.scalar.widen.merge.value;
  const float val = def ? meta.valmis : opts.scalar.widen.merge.value;
  
  if (! def)
    {
      meta.valmin = std::min (meta.valmin, val);
      meta.valmax = std::max (meta.valmax, val);
    }

#pragma omp parallel for 
  for (int jglo = 0; jglo < sz; jglo++)
    {
      if (std::any_of (values.begin (), values.end (), [&] (float x) 
          { return x == data[jglo]; }))
        continue;
      data[jglo] = val;
    }

}

static void widenRegion (const std::vector<float> & values, const std::vector<int> & radius,
                         const_GeometryPtr geometry, BufferPtr<float> & data) 
{
  const int size = *std::max_element (radius.begin (), radius.end ());

  const int sz = geometry->size ();
  const int nb = values.size ();

  std::vector<std::set<int>> halo1 (nb), halo2 (nb);
  
  std::vector<int> neigh;

  // Find halo : scan whole grid

#pragma omp parallel for private (neigh) 
  for (int jglo = 0; jglo < sz; jglo++) 
  for (int ib = 0; ib < nb; ib++)
    {
      if (data[jglo] != values[ib])
        continue;

      geometry->getPointNeighbours (jglo, &neigh);

      for (auto jglh : neigh)
        {
          if (data[jglh] == values[ib])
            continue;
#pragma omp critical
          halo1[ib].insert (jglh);
        }
    }
  
  // halo1 contains the previous halo
  // halo2 is filled with the next halo

  for (int iter = 0; iter < size; iter++)
  for (int ib = 0; ib < nb; ib++)
    {
      if (iter >= radius[ib % radius.size ()])
        continue;

      for (auto jglh : halo1[ib])
        {
          if (std::any_of (values.begin (), values.begin () + ib, [&] (float x) 
              { return x == data[jglh]; }))
            continue;
          data[jglh] = values[ib];
        }

      for (auto jglo : halo1[ib])
        {
          geometry->getPointNeighbours (jglo, &neigh);
          for (auto jglh : neigh)
            {
              if (data[jglh] == values[ib])
                continue;
              halo2[ib].insert (jglh);
            }
        }

      std::swap (halo1[ib], halo2[ib]);
      halo2[ib].clear ();

    }


}

template <int N>
void FieldScalar<N>::setup (const Field::Privatizer, Loader * ld, const OptionsField & o)
{
  auto & opts = this->opts;
  auto & palette = this->palette;

  opts = o;

  FieldMetadata meta1;

  BufferPtr<float> data;
  ld->load (&data, Loader::Request (opts.path, opts.slot).setDiff (opts.diff.on).setMissing (opts.missing)
            .setUnits (opts.units),
            opts.geometry, &meta1);
  this->meta.push_back (meta1);

  palette = Palette (opts.palette, this->getNormedMinValue (), this->getNormedMaxValue ());

  this->setGeometry (Geometry::load (ld, opts.path[int (opts.slot)], opts.geometry));

  this->setupLabels (data);

  const auto & geometry = this->getGeometry ();

  colorbuffer = OpenGLBufferPtr<T> (geometry->getNumberOfPoints ());


  // Values are packed for every palette: the thresholds of fixed palettes
  // are looked up by the fragment shader

  if (opts.scalar.widen.on)
    {
      widenRegion (opts.scalar.widen.values, opts.scalar.widen.radius, geometry, data);
      if (opts.scalar.widen.merge.on)
        {
          mergeRegion (opts.scalar.widen.values, geometry, data, meta1, opts);
          // The range may include the merge value : the shader unpacks
          // the values with the range of this->meta
          this->meta.back () = meta1;
        }
    }

  if (opts.scalar.points.on && opts.scalar.discrete.on)
    setupBoundaries (data);

  this->pack (data, geometry->getNumberOfPoints (), meta1.valmin, 
              meta1.valmax, meta1.valmis, colorbuffer);

  this->loadHeight (colorbuffer, ld, meta1);

  if (opts.scalar.points.on && this->heightbuffer)
    setupHeightGradient ();

  this->createMask (ld);

  if (opts.mpiview.on)
    setupMpiView (ld, o);

  if (opts.no_value_pointer.on)
    clear (data);

  this->values.push_back (data);

  this->setReady ();
}

template <int N>
void FieldScalar<N>::setupMpiView (Loader * ld, const OptionsField & o)
{
  auto & opts = this->opts;
  const auto & geometry = this->getGeometry ();
  const int size = geometry->getNumberOfPoints ();

  FieldMetadata mpiview_meta;
  BufferPtr<float> mpiview;

  // A single file, whatever the slot of the field
  ld->load (&mpiview, opts.mpiview.path, opts.geometry, &mpiview_meta);

  float pmax = mpiview_meta.valmax;

  int max = static_cast<int> (pmax);

  std::vector<glm::dvec3> Disp (max, glm::dvec3 (0.0, 0.0, 0.0));
  std::vector<glm::vec2> Disl (max);
  std::vector<int> count (max, 0);

  // Positions of the grid points, computed in parallel
  std::vector<glm::vec3> xyz (size);

#pragma omp parallel for
  for (int jglo = 0; jglo < size; jglo++)
    {
      float lon, lat;
      geometry->index2latlon (jglo, &lat, &lon);
      xyz[jglo] = lonlat2xyz (glm::vec2 (lon, lat));
    }

  // Centre of each task: sum in the order of the grid points, so that the
  // result does not depend on the number of threads or on their scheduling
  // (a float sum in thread order changed from run to run)
  for (int jglo = 0; jglo < size; jglo++)
    {
      int mpi = static_cast<int> (std::round (mpiview[jglo])) - 1;
      Disp[mpi] += glm::dvec3 (xyz[jglo]);
      count[mpi]++;
    }

#pragma omp parallel for
  for (int mpi = 0; mpi < max; mpi++)
    Disl[mpi] = xyz2lonlat (glm::normalize (glm::vec3 (Disp[mpi] / static_cast<double> (count[mpi]))));

  mpivbuffer = OpenGLBufferPtr<float> (3 * size);

  auto mpiv = mpivbuffer->map ();

#pragma omp parallel for
  for (int jglo = 0; jglo < size; jglo++)
    {
      int mpi = static_cast<int> (std::round (mpiview[jglo]))-1;
      mpiv[3*jglo+0] = mpi + 1;
      mpiv[3*jglo+1] = Disl[mpi].x;
      mpiv[3*jglo+2] = Disl[mpi].y;
    }

}

template <int N>
void FieldScalar<N>::scalar_t::render (const View & view) const
{
  Program * program = this->getProgram ();
  const auto & field = this->field;
  const auto & geometry = field->getGeometry ();

  program->set ("smoothed", field->opts.scalar.smooth.on);
  
  if (field->opts.scalar.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_LINE);
  
  geometry->renderTriangles (field->opts.geometry.subgrid.on ? 1 : 0);
  
  if (field->opts.scalar.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_FILL);
}

template <int N>
void FieldScalar<N>::points_t::render (const View & view) const
{
  Program * program = this->getProgram ();
  const auto & field = this->field;
  const auto & geometry = field->getGeometry ();

  float length = view.pixelToDistAtNadir (10);
  
  program->set ("length10", length);
  program->set ("pointSiz", field->opts.scalar.points.size.value);
  program->set ("lpointZoo", field->opts.scalar.points.size.variable.on);
  program->set ("factor", field->opts.scalar.points.size.factor.on);
  
  const int numberOfPoints = geometry->getNumberOfPoints ();
  elements.drawInstanced (GL_TRIANGLES, numberOfPoints);
}

template <int N>
void FieldScalar<N>::render (const View & view, const OptionsLight & light) const
{
  const auto & opts = this->opts;
  const auto & palette = this->palette;
  const auto & geometry = this->getGeometry ();
  float scale0 = opts.scale;

  if (opts.mpiview.on)
    scale0 = scale0 / (1.0f + opts.mpiview.scale);

  Program * program = opts.scalar.points.on 
                            ? points.getProgram () 
                            : opts.scalar.nearest.on
                            ? nearest.getProgram ()
                            : scalar.getProgram ();

  program->use ();

  view.setMVP (program);
  program->set (light);
  program->set ("lreverse", opts.scalar.light.reverse.on);
  program->set ("breverse", opts.scalar.light.reverse.b);
  program->set ("creverse", opts.scalar.light.reverse.c);

  palette.set (program);
  program->set ("scale0", scale0);
  program->set ("valmin", this->getNormedMinValue ());
  program->set ("valmax", this->getNormedMaxValue ());
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());
  program->set ("height_scale", this->height_scale);
  program->set ("height_offset", this->height_offset);
  program->set ("discrete", opts.scalar.discrete.on);
  program->set ("dinteger", opts.scalar.discrete.integer.on);
  program->set ("mpiview_scale", opts.mpiview.on ? opts.mpiview.scale : 0.0f);

  program->set ("useVertexMask", this->maskbuffer ? true : false);
  program->set ("frame", this->frameNumber);

  program->set ("RGBAM", opts.scalar.discrete.missing_color);
 
  geometry->setProgramParameters (program);

  program->set ("Nmax", static_cast<float> (std::numeric_limits<T>::max ()));

  // Light on the relief
  program->set ("reliefLight", light.on && opts.geometry.height.on);
    
  if (opts.scalar.points.on)
    points.VAID.render (view);
  else if (opts.scalar.nearest.on)
    nearest.VAID.render (view);
  else
    scalar.VAID.render (view);

  view.delMVP (program);

  this->renderLabels (view);
  
  this->renderFrame (view);

}


template class FieldScalar< 8>;
template class FieldScalar<16>;
template class FieldScalar<32>;

}
