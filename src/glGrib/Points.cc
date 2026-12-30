#include "glGrib/Points.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Bitmap.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <limits>
#include <cmath>


namespace glGrib
{

void Points::setupVertexAttributes () const
{
  Program * program = Program::load ("POINTS");
  auto attr = program->getAttributeLocation ("aPos");

  d.llsbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (attr); 

  glVertexAttribPointer (attr, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (attr, 1);

  auto hattr = program->getAttributeLocation ("aHgt");
  if (d.hgtbuffer)
    {
      d.hgtbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (hattr);
      glVertexAttribPointer (hattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
      glVertexAttribDivisor (hattr, 1);
    }
  else
    {
      glDisableVertexAttribArray (hattr);
      glVertexAttrib1f (hattr, 0.0f);
    }

  elements.bind ();
}

void Points::setup 
  (const OptionsPoints & o, const std::vector<float> & lon, 
   const std::vector<float> & lat, const std::vector<float> & val,
   const std::vector<float> & hgt)
{
  d.opts = o;

  // Shapes, in the order of the shader POINTS.fs
  static const std::vector<std::string> shapes =
    {"square", "circle", "triangle", "triangle_down", "diamond", "star", "hexagram", "plus", "cross", "asterisk"};
  const auto it = std::find (shapes.begin (), shapes.end (), d.opts.shape.name);
  if (it == shapes.end ())
    throw std::runtime_error ("Unknown point shape " + d.opts.shape.name);
  d.shape = it - shapes.begin ();

  // Keep only the points whose coordinates and value are valid (missing values are NaN)
  std::vector<int> keep;
  keep.reserve (lon.size ());
  for (size_t i = 0; i < lon.size (); i++)
    if (std::isfinite (lon[i]) && std::isfinite (lat[i]) && std::isfinite (val[i])
     && (hgt.empty () || std::isfinite (hgt[i])))
      keep.push_back (i);

  d.len = keep.size ();

  std::vector<float> lls;
  lls.reserve (3 * std::max (d.len, 1));

  d.min = 0.0f;
  d.max = 0.0f;

  if (d.len > 0)
    {
      d.min = +std::numeric_limits<float>::max ();
      d.max = -std::numeric_limits<float>::max ();
    }

  for (int i : keep)
    {
      d.min = std::min (d.min, val[i]);
      d.max = std::max (d.max, val[i]);
      lls.push_back (lon[i] * deg2rad);
      lls.push_back (lat[i] * deg2rad);
      lls.push_back (val[i]);
    }

  // Keep the buffer non-empty
  if (d.len == 0)
    lls.assign (3, 0.0f);

  d.llsbuffer = OpenGLBufferPtr<float> (lls);

  d.hgtbuffer = OpenGLBufferPtr<float> ();
  if (! hgt.empty ())
    {
      std::vector<float> h;
      for (int i : keep)
        h.push_back (hgt[i]);
      if (h.empty ())
        h.push_back (0.0f);
      d.hgtbuffer = OpenGLBufferPtr<float> (h);
    }
  d.values = BufferPtr<float> (std::max (d.len, 1));

  d.p = Palette (d.opts.palette, d.min, d.max);

  // The search tree serves only to pick a point under the cursor : its points are
  // set here, the tree is built on the first search (getNearestPoint)
  d.tree = std::shared_ptr<KdTree<3>> (new KdTree<3> ());
  auto & points = d.tree->getPoints ();

  const int n = d.len;
  points.resize (n);

#pragma omp parallel for
  for (int j = 0; j < n; j++)
    {
      const int i = keep[j];
      float xyz[3];
      lonlat2xyz (deg2rad * lon[i], deg2rad * lat[i], &xyz[0], &xyz[1], &xyz[2]);
      points[j] = glGrib::KdTree<3>::Point (xyz);
      d.values[j] = val[i];
    }

  setReady ();
}

void Points::render (const View & view, const OptionsLight & light) const
{
  render (view, light, 0, d.len);
}

void Points::render (const View & view, const OptionsLight & light, const int offset, const int length_) const
{
  if (! isReady ())
    return;

  // Points appearing with time (GeoPoints, time.on) : do not draw past the last point
  const int length = std::min (length_, d.len - offset);

  if (length <= 0)
    return;

  float length10 = view.pixelToDistAtNadir (10);

  Program * program = Program::load ("POINTS");
  program->use ();

  program->set ("scale0", d.opts.scale);
  program->set ("length10", length10);
  program->set ("valmax", d.max);
  program->set ("ratio", view.getRatio ());
  program->set (light);

  // Range of the palette : the options if given, the range of the values otherwise
  // (the options hold +/- FLT_MAX by default, which drew every point with one colour)
  program->set ("palmin", d.p.getMin ());
  program->set ("palmax", d.p.getMax ());
  program->set ("pointSiz", d.opts.size.value);
  program->set ("pointKm", d.opts.size.km);

  program->set ("lpointSiz", d.opts.size.variable.on ? 1 : 0);

  program->set ("shape", d.shape);
  program->set ("fill", d.opts.shape.fill.on);
  program->set ("outline", d.opts.shape.outline.on);
  program->set ("outlineWidth", d.opts.shape.outline.width);
  program->set ("outlineColor", d.opts.shape.outline.color);

  if (d.opts.palette.name != "none")
    {
      d.p.set (program);
      program->set ("lcolor0", false);
    }
  else
    {
      program->set ("color0", d.opts.color);
      program->set ("lcolor0", true);
    }

  view.setMVP (program);

  VAID.bind ();
  elements.drawInstanced (GL_TRIANGLES, length, 0, offset);
  VAID.unbind ();

  view.delMVP (program);

}

int Points::getNearestPoint (float lat, float lon) const
{
  if ((! d.tree) || (d.len == 0))
    return -1;

  if (! d.tree->isBuilt ())
    d.tree->build ();

  KdTree<3>::Point p;
  lonlat2xyz (deg2rad * lon, deg2rad * lat, &p.x[0], &p.x[1], &p.x[2]);
  const auto res = d.tree->search (p, 100);
  return res.rank;
}

const std::vector<float> Points::getValue (int jrank) const
{
  std::vector<float> v;
  v.push_back (d.values[jrank]);
  return v;
}

}


