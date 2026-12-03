#include "glGrib/FieldStream.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Clear.h"

#include <iostream>
#include <algorithm>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/string_cast.hpp>

namespace glGrib
{

namespace
{

double getTime ()
{
  struct timeval tv;
  struct timezone tz;
  gettimeofday (&tv, &tz);
  return double (tv.tv_sec) + 0.000001 * double (tv.tv_usec);
}

}

FieldStream * FieldStream::clone () const
{
  FieldStream * fld = new FieldStream (Field::Privatizer ());
  *fld = *this;
  return fld;
}

void FieldStream::streamline_t::setupVertexAttributes () const
{
  d.vertexbuffer->bind (GL_ARRAY_BUFFER);
  
  for (int j = 0; j < 3; j++)
    {
      auto attr = d.vertexLonLat_attr[j];
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 2, GL_FLOAT, GL_FALSE, 0, 
                             (const void *)(j * 2 * sizeof (float)));
      glVertexAttribDivisor (attr, 1);
    }
  
  d.normalbuffer->bind (GL_ARRAY_BUFFER);
  
  for (int j = 0; j < 2; j++)
    {
      auto attr = d.norm_attr[j];
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 1, GL_FLOAT, GL_FALSE, 0, 
                             (const void *)(j * sizeof (float)));
      glVertexAttribDivisor (attr, 1);
    }
  
  d.distancebuffer->bind (GL_ARRAY_BUFFER);
  
  for (int j = 0; j < 2; j++)
    {
      auto attr = d.dist_attr[j];
      glEnableVertexAttribArray (attr); 
      glVertexAttribPointer (attr, 1, GL_FLOAT, GL_FALSE, 0, 
                             (const void *)(j * sizeof (float))); 
      glVertexAttribDivisor (attr, 1);
    }
  
}

void FieldStream::streamline_t::setup 
  (const streamline_data_t & stream_data, GLint _vertexLonLat_attr[], 
   GLint _norm_attr[], GLint _dist_attr[])
{
  for (int j = 0; j < 3; j++)
    d.vertexLonLat_attr[j] = _vertexLonLat_attr[j];
  for (int j = 0; j < 2; j++)
    d.norm_attr[j] = _norm_attr[j];
  for (int j = 0; j < 2; j++)
    d.dist_attr[j] = _dist_attr[j];

  d.vertexbuffer   = OpenGLBufferPtr<float> (stream_data.lonlat);
  d.normalbuffer   = OpenGLBufferPtr<float> (stream_data.values);
  d.distancebuffer = OpenGLBufferPtr<float> (stream_data.length);
  d.size = std::max (0, stream_data.size () - 1);
}

void FieldStream::setup (const Field::Privatizer, Loader * ld, const OptionsField & o)
{
  opts = o;

  d.time0 = getTime ();

  FieldMetadata meta_u, meta_v;
  FieldMetadata meta_n, meta_d;

  BufferPtr<float> data_u, data_v;
  ld->load (&data_u, opts.path, opts.geometry, opts.slot, &meta_u, 2, 0);
  ld->load (&data_v, opts.path, opts.geometry, opts.slot, &meta_v, 2, 1);

  setGeometry (Geometry::load (ld, opts.path[int (2 * opts.slot)], opts.geometry));

  BufferPtr<float> data_n, data_d;

  const auto & geometry = getGeometry ();

  Loader::uv2nd (geometry, data_u, data_v, data_n, data_d, meta_u, meta_v, meta_n, meta_d);

  palette = Palette (opts.palette, 0.0f, meta_n.valmax);

  std::vector<streamline_data_t> stream_data;

  int N = 16;

  stream_data.resize (N);
  d.stream.resize (N);

  std::vector<int> it;

  const int nt = geometry->getNumberOfTriangles ();

  const int np = static_cast<int> (std::sqrt (geometry->getNumberOfPoints ()));
  int level = static_cast<int> (opts.stream.density * np / 40.0f);

  {
    BufferPtr<unsigned char> sample (nt);
    for (int i = 0; i < nt; i++)
      sample[i] = 0;

    geometry->sampleTriangle (sample, 1, level);

    for (int i = 0; i < nt; i++)
      if (sample[i])
        it.push_back (i);
  }


  if (opts.stream.even.on)
    {
      computeEvenStreamLines (it, data_u, data_v, stream_data, geometry);
    }
  else
    {
#pragma omp parallel for
      for (int j = 0; j < N; j++)
        {
          int i0 = ((j + 0) * it.size ()) / N;
          int i1 = ((j + 1) * it.size ()) / N;
          for (int i = i0; i < i1; i++)
            computeStreamLine (it[i], data_u, data_v, &stream_data[j], geometry);
        }
    }


  Program * program = Program::load ("STREAM");

  GLint vertexLonLat_attr[3];
  GLint norm_attr[2];
  GLint dist_attr[2];

  for (int j = 0; j < 3; j++)
    vertexLonLat_attr[j] = program->getAttributeLocation (std::string ("vertexLonLat")
                                                        + std::to_string (j));
  for (int j = 0; j < 2; j++)
    norm_attr[j] = program->getAttributeLocation (std::string ("norm")
                                                        + std::to_string (j));
  for (int j = 0; j < 2; j++)
    dist_attr[j] = program->getAttributeLocation (std::string ("dist")
                                                        + std::to_string (j));

  for (int i = 0; i < N; i++)
    d.stream[i].setup (stream_data[i], vertexLonLat_attr, norm_attr, dist_attr);

  meta.push_back (meta_n);
  meta.push_back (meta_d);

  if (opts.no_value_pointer.on)
    {
      clear (data_n);
      clear (data_d);
    }

  values.push_back (data_n);
  values.push_back (data_d);

  setReady ();
}

float lineLineIntersect (const glm::vec2 & P1, const glm::vec2 & V1,
                         const glm::vec2 & P,  const glm::vec2 & Q)
{
  const float inf = std::numeric_limits<float>::infinity ();

  float b = V1.x * (P.y - Q.y ) - V1.y * (P.x - Q.x ); 
  float a = V1.y * (Q.x - P1.x) - V1.x * (Q.y - P1.y);

  if (std::abs (b) < 1e-6)
    return inf;

  float lambda = a / b;

  glm::vec2 M = P * lambda + Q * (1.0f - lambda);

  if (glm::dot (M - P1, V1) < 0.0f)
    return inf;

  return lambda;
}


void FieldStream::getFirstPoint 
  (int it, const BufferPtr<float> & ru, const BufferPtr<float> & rv, 
   glm::vec2 & M, glm::vec2 & Vp, glm::vec2 & Vm,
   std::valarray<float> & wp, std::valarray<float> & wm, 
   int & itp, int & itm, const const_GeometryPtr & geometry)
{
  // First point of the list; see which segment to start with, initialize weights, V and M
  int jglo[3], itri[3];

  std::valarray<float> w (3);
  glm::vec2 P[3];

  w[0] = w[1] = w[2] = 0.0f;

  geometry->getTriangleNeighbours (it, jglo, itri, P);

  // Find best edge to start with
  int i0 = std::numeric_limits<int>::max ();
  float s0 = std::numeric_limits<float>::max ();
  for (int i = 0; i < 3; i++)
    {
      int j = (i + 1) % 3;
      int k = (i + 2) % 3;
      w[i] = w[j] = 0.5f; w[k] = 0.0f;
      glm::vec2 V = glm::vec2 (w[0] * ru[jglo[0]] + w[1] * ru[jglo[1]] + w[2] * ru[jglo[2]],
                               w[0] * rv[jglo[0]] + w[1] * rv[jglo[1]] + w[2] * rv[jglo[2]]) / w.sum ();
      V = glm::normalize (V);
      glm::vec2 U = glm::normalize (P[j] - P[i]);
      float s = glm::dot (U, V);
      if (std::abs (s) < std::abs (s0))
        {
          s0 = s;
          i0 = i;
        }
    }

  
  int j0 = (i0 + 1) % 3;
  int k0 = (i0 + 2) % 3;
  
  w[i0] = w[j0] = 0.5f; w[k0] = 0.0f;
  
  // Starting point, starting vector
  M = (w[0] * P[0] + w[1] * P[1] + w[2] * P[2]) / w.sum ();

  glm::vec2 V = glm::vec2 (w[0] * ru[jglo[0]] + w[1] * ru[jglo[1]] + w[2] * ru[jglo[2]],
                           w[0] * rv[jglo[0]] + w[1] * rv[jglo[1]] + w[2] * rv[jglo[2]]) 
	                 / w.sum ();

  Vp = V; itp = it; wp = w;

  // Opposite triangle
  if ((itm = itri[i0]) >= 0)
    {
      int jglom[3], itrim[3];
      glm::vec3 xyzm[3];
      geometry->getTriangleNeighbours (itm, jglom, itrim, xyzm);

      wm[0] = wm[1] = wm[2] = 0.0f;

      for (int i = 0; i < 3; i++)
      for (int im = 0; im < 3; im++)
        if (jglom[im] == jglo[i])
          wm[im] = w[i];

      Vm = Vp;
    }

  glm::vec2 v = glm::normalize (P[j0] - P[i0]);
  glm::vec2 u = P[k0] - P[i0];
  u = glm::normalize (u - glm::dot (u, v) * v);

  // Pointing outside of triangle
  if (glm::dot (u, Vp) < 0.0f)
    {
      std::swap (Vp, Vm); std::swap (wp, wm); std::swap (itp, itm);
    }

}

namespace
{

// Exit of the triangle P from M in direction D (the entry edge, marked by two non-zero
// weights, is skipped); returns the edge (i, i+1) and its parameter, or -1
int exitEdge (const glm::vec2 & M, const glm::vec2 & D, const std::valarray<float> & w,
              const glm::vec2 P[3], float * lambda)
{
  for (int i = 0; i < 3; i++)
    {
      int j = (i + 1) % 3;
      if ((w[i] != 0.0f) && (w[j] != 0.0f))
        continue;
      float l = lineLineIntersect (M, D, P[i], P[j]);
      if ((l < 0.0f) || (1.0f < l))
        continue;
      *lambda = l;
      return i;
    }
  return -1;
}

// Midpoint step : direction of the wind in the middle of the chord predicted with the 
// wind V at the entry point M (linear interpolation in the triangle)
glm::vec2 midpointDirection (const glm::vec2 & M, const glm::vec2 & V, float sign,
                             const std::valarray<float> & w, const glm::vec2 P[3], const int jglo[3],
                             const BufferPtr<float> & ru, const BufferPtr<float> & rv)
{
  float lambda;
  int i = exitEdge (M, sign * V, w, P, &lambda);
  if (i < 0)
    return V;

  int j = (i + 1) % 3;
  glm::vec2 E = P[i] * lambda + P[j] * (1.0f - lambda);
  glm::vec2 Q = 0.5f * (M + E);

  auto cross = [] (const glm::vec2 & a, const glm::vec2 & b) { return a.x * b.y - a.y * b.x; };
  float den = cross (P[1] - P[0], P[2] - P[0]);
  if (den == 0.0f)
    return V;

  float b0 = cross (P[1] - Q, P[2] - Q) / den;
  float b1 = cross (P[2] - Q, P[0] - Q) / den;
  float b2 = 1.0f - b0 - b1;

  glm::vec2 Vq (b0 * ru[jglo[0]] + b1 * ru[jglo[1]] + b2 * ru[jglo[2]],
                b0 * rv[jglo[0]] + b1 * rv[jglo[1]] + b2 * rv[jglo[2]]);

  // Keep the first-order direction if the corrected one turns back or leaves through the entry edge
  if (glm::dot (Vq, V) <= 0.0f)
    return V;
  if (exitEdge (M, sign * Vq, w, P, &lambda) < 0)
    return V;

  return Vq;
}

}

void FieldStream::computeStreamLineDir 
  (int it, const BufferPtr<float> & ru, const BufferPtr<float> & rv, 
   const glm::vec2 & M0, const glm::vec2 & V0,
   stream_seen_t & seen, float sign, std::valarray<float> w,
   std::vector<glm::vec3> & list, const const_GeometryPtr & geometry,
   const accept_t * accept)
{
  glm::vec2 V = V0, M = M0;
  bool again_flag = false;

  while (1)
    {

      if (seen[it])
        break;

      seen.add (it);

      int jglo[3], itri[3];

      glm::vec2 P[3];
      geometry->getTriangleNeighbours (it, jglo, itri, P);

      geometry->fixPeriodicity (M, P, 3);

      // Direction in this triangle : wind at the entry point (first order), or wind in the
      // middle of the predicted chord (midpoint, second order)
      const glm::vec2 D = opts.stream.midpoint.on 
                        ? midpointDirection (M, V, sign, w, P, jglo, ru, rv) : V;

      // Try all edges : intersection of vector line with triangle edges
      for (int i = 0; i < 3; i++)
        {
          int j = (i + 1) % 3;
          int k = (i + 2) % 3;

          if ((w[i] != 0.0f) && (w[j] != 0.0f)) // Exit triangle through other edge
            continue;

          float lambda = lineLineIntersect (M, sign * D, P[i], P[j]);

          if ((lambda < 0.0f) || (1.0f < lambda)) // Cross edge line between P[i] and P[j]
            continue;

          bool lpoint = (lambda == 0.0f) || (lambda == 1.0f);
           
          int itn = itri[i], jglon[3];

          if (itn < 0)
            {
              if (lpoint)
                continue;
              else  
                goto last;
            }

          if (seen[itn])
            {
              if (lpoint)
                continue;
              else
                goto last;
            }
          
          M = P[i] * lambda + P[j] * (1.0f - lambda);

          V = glm::vec2 (lambda * ru[jglo[i]] + (1.0f - lambda) * ru[jglo[j]],
                         lambda * rv[jglo[i]] + (1.0f - lambda) * rv[jglo[j]]);
 
          if (accept && (! (*accept) (M, it)))
            goto last;

          list.push_back (glm::vec3 (M.x, M.y, glm::length (V)));

          glm::vec2 v = glm::normalize (P[j] - P[i]);
	  glm::vec2 u = P[k] - P[i];
	  u = u - glm::dot (u, v) * v;

          if ((! again_flag) && (glm::dot (u, sign * V) > 0.0f))
            {
              // Special case
              seen.del (it);
              w[i] = lambda;
	      w[j] = 1.0f - lambda;
	      w[k] = 0.0f;
	      again_flag = true;
	    }
	  else
            {
              glm::vec3 xyzn[3]; int itrin[3];
              geometry->getTriangleNeighbours (itn, jglon, itrin, xyzn);

              w[0] = w[1] = w[2] = 0.0f;

              // Find weights for next triangle
              for (int k = 0; k < 3; k++)
                {
                  if (jglon[k] == jglo[i])
                    w[k] = lambda;
                  if (jglon[k] == jglo[j])
                    w[k] = 1.0f - lambda;
                }

              it = itn;

	      again_flag = false;
	    }

          break;
        }

    }

last:

  return;
}


void FieldStream::computeStreamLine 
  (int it0, const BufferPtr<float> & ru, const BufferPtr<float> & rv, 
   streamline_data_t * stream, const const_GeometryPtr & geometry)
{
  std::vector<glm::vec3> listf, listb;

  stream_seen_t seen;
  
  int itp, itm;
  std::valarray<float> wp (3), wm (3);
  glm::vec2 Vp, Vm, M;

  getFirstPoint (it0, ru, rv, M, Vp, Vm, wp, wm, itp, itm, geometry);

  // Forward 
  listf.push_back (glm::vec3 (M.x, M.y, glm::length (Vp)));

  if (itp >= 0)
    computeStreamLineDir (itp, ru, rv, M, Vp, seen, +1.0f, wp, listf, geometry);

  // Backward
  
  if (itm >= 0)
    computeStreamLineDir (itm, ru, rv, M, Vm, seen, -1.0f, wm, listb, geometry);

  // Add points to stream
  for (int i = listb.size () - 1; i >= 0; i--)
    stream->push (geometry->conformal2xyz (glm::vec2 (listb[i].x, listb[i].y)), listb[i].z);
  for (size_t i = 0; i < listf.size (); i++)
    stream->push (geometry->conformal2xyz (glm::vec2 (listf[i].x, listf[i].y)), listf[i].z);

  if (listb.size () + listf.size () > 0)
    stream->push (0.0f, 0.0f, 0.0f, 0.0f);

  return;
}

bool FieldStream::getInteriorPoint 
  (int it, const glm::vec3 & p, const BufferPtr<float> & ru, const BufferPtr<float> & rv, 
   glm::vec2 & M, glm::vec2 & V, const const_GeometryPtr & geometry)
{
  // Point p (unit sphere) inside triangle it : conformal coordinates and wind, 
  // from the barycentric weights of p in the plane of the triangle
  int jglo[3], itri[3];
  glm::vec3 X[3];
  glm::vec2 P[3];

  geometry->getTriangleNeighbours (it, jglo, itri, X);
  geometry->getTriangleNeighbours (it, jglo, itri, P);
  geometry->fixPeriodicity (P[0], P, 3);

  glm::vec3 n = glm::cross (X[1] - X[0], X[2] - X[0]);
  float n2 = glm::dot (n, n), pn = glm::dot (p, n);
  if ((n2 <= 0.0f) || (pn == 0.0f))
    return false;

  glm::vec3 q = p * (glm::dot (X[0], n) / pn); // Projection on the plane of the triangle

  float w[3];
  for (int k = 0; k < 3; k++)
    {
      const glm::vec3 & B = X[(k+1)%3], & C = X[(k+2)%3];
      w[k] = std::max (0.0f, glm::dot (glm::cross (C - B, q - B), n) / n2);
    }
  float ws = w[0] + w[1] + w[2];
  if (ws <= 0.0f)
    return false;

  M = glm::vec2 (0.0f); V = glm::vec2 (0.0f);
  for (int k = 0; k < 3; k++)
    {
      M += (w[k] / ws) * P[k];
      V += (w[k] / ws) * glm::vec2 (ru[jglo[k]], rv[jglo[k]]);
    }

  return glm::length (V) > 0.0f;
}

namespace
{

// Samples of the lines on the unit sphere, hashed on a regular 3D grid of cells of size h
class stream_samples_t
{
public:
  struct sample_t
  {
    glm::vec3 p;    // Position (unit sphere)
    glm::vec3 t;    // Tangent
    float s;        // Arc length from the seed of the line
    int line;       // Line rank
    int it;         // Triangle
  };

  explicit stream_samples_t (float _h) : h (_h) {}

  void add (const sample_t & smp)
  {
    sample.push_back (smp);
    cell[key (smp.p)].push_back (sample.size () - 1);
  }

  // Remove the samples added after the first n (they are the last ones of their cells)
  void truncate (size_t n)
  {
    while (sample.size () > n)
      {
        cell[key (sample.back ().p)].pop_back ();
        sample.pop_back ();
      }
  }

  // Is there a sample closer than r (r <= h) ? Samples of line `line' count only if further
  // than `gap' along the line
  bool near (const glm::vec3 & p, float r, int line, float s, float gap) const
  {
    const int ix = coord (p.x), iy = coord (p.y), iz = coord (p.z);
    const float r2 = r * r;
    for (int dx = -1; dx <= 1; dx++)
    for (int dy = -1; dy <= 1; dy++)
    for (int dz = -1; dz <= 1; dz++)
      {
        auto c = cell.find (pack (ix + dx, iy + dy, iz + dz));
        if (c == cell.end ())
          continue;
        for (int k : c->second)
          {
            const sample_t & smp = sample[k];
            glm::vec3 d = smp.p - p;
            if (glm::dot (d, d) >= r2)
              continue;
            if ((smp.line != line) || (std::abs (smp.s - s) > gap))
              return true;
          }
      }
    return false;
  }

  std::vector<sample_t> sample;

private:
  int coord (float x) const
  {
    return static_cast<int> (std::floor (x / h));
  }
  static int64_t pack (int ix, int iy, int iz)
  {
    const int64_t o = 1 << 20;
    return ((ix + o) << 42) | ((iy + o) << 21) | (iz + o);
  }
  int64_t key (const glm::vec3 & p) const
  {
    return pack (coord (p.x), coord (p.y), coord (p.z));
  }
  float h;
  std::unordered_map<int64_t, std::vector<int>> cell;
};

}

void FieldStream::computeEvenStreamLines 
  (const std::vector<int> & seeds, const BufferPtr<float> & ru, const BufferPtr<float> & rv, 
   std::vector<streamline_data_t> & stream_data, const const_GeometryPtr & geometry)
{
  // Evenly-spaced streamlines : B. Jobard, W. Lefer, Creating evenly-spaced streamlines 
  // of arbitrary density, 1997. Lines are computed one at a time; a line stops when it comes
  // closer than dtest to another line; new seeds are taken at distance dsep from the lines
  // already accepted. Distances are measured on the unit sphere.

  const float a = 6371.229f; // Earth radius, km

  float dsep = opts.stream.even.dsep / a;

  if (dsep <= 0.0f)
    {
      // Area of the domain; partial sums over fixed chunks, added in order (reproducible)
      const int nt = geometry->getNumberOfTriangles (), nc = 64;
      std::vector<double> areac (nc, 0.0);
#pragma omp parallel for
      for (int c = 0; c < nc; c++)
        for (int it = (c * (long) nt) / nc; it < ((c + 1) * (long) nt) / nc; it++)
          {
            int jglo[3], itri[3];
            glm::vec3 X[3];
            geometry->getTriangleNeighbours (it, jglo, itri, X);
            areac[c] += 0.5 * glm::length (glm::cross (X[1] - X[0], X[2] - X[0]));
          }
      double area = 0.0;
      for (int c = 0; c < nc; c++)
        area += areac[c];
      dsep = opts.stream.density * std::sqrt (area) / 80.0;
    }

  const float dtest = opts.stream.even.dtest * dsep;
  const float step = 0.5f * dtest;            // Max distance between samples of a line
  const float gap = 2.0f * dsep;              // Own samples closer than this along the line are ignored
  const float minlen = opts.stream.even.minlen * dsep;

  stream_samples_t samples (dsep);

  struct line_t
  {
    std::vector<glm::vec3> xyz;   // Position
    std::vector<float> norm;      // Wind speed
  };

  std::vector<line_t> lines;
  std::vector<std::pair<size_t,size_t>> range; // Samples of each line

  // Compute a line from point p in triangle it; returns true if the line is accepted
  auto computeLine = [&] (int it, const glm::vec3 & p) -> bool
  {
    glm::vec2 M, V;

    if (! getInteriorPoint (it, p, ru, rv, M, V, geometry))
      return false;

    const int line = lines.size ();
    const size_t nsample0 = samples.sample.size ();

    glm::vec3 last = p;
    float s = 0.0f, sign = +1.0f;
    int itlast = it;

    // Add samples between the last point and the new point q, unless one of them is too close to a line
    auto accept = [&] (const glm::vec3 & q, int itq) -> bool
    {
      glm::vec3 d = q - last;
      float len = glm::length (d);
      if (len <= 0.0f)
        return true;
      glm::vec3 t = sign * d / len;
      int n = std::max (1, static_cast<int> (std::ceil (len / step)));
      for (int k = 1; k <= n; k++)
        {
          glm::vec3 r = glm::normalize (last + d * (float (k) / float (n)));
          if (samples.near (r, dtest, line, s + sign * len * float (k) / float (n), gap))
            return false;
        }
      for (int k = 1; k <= n; k++)
        {
          glm::vec3 r = glm::normalize (last + d * (float (k) / float (n)));
          samples.add ({r, t, s + sign * len * float (k) / float (n), line, k < n ? itlast : itq});
        }
      s += sign * len;
      last = q;
      itlast = itq;
      return true;
    };

    std::vector<glm::vec3> listf, listb;
    std::vector<float> normf, normb;

    accept_t acc = [&] (const glm::vec2 & Mq, int itq) -> bool
    {
      return accept (geometry->conformal2xyz (Mq), itq);
    };

    samples.add ({p, glm::vec3 (0.0f), 0.0f, line, it});

    stream_seen_t seen;
    std::valarray<float> w (3);

    // Forward
    listf.push_back (glm::vec3 (M.x, M.y, glm::length (V)));
    computeStreamLineDir (it, ru, rv, M, V, seen, +1.0f, w, listf, geometry, &acc);
    float sf = s;

    // Backward
    last = p; s = 0.0f; sign = -1.0f; itlast = it;
    seen.del (it);
    computeStreamLineDir (it, ru, rv, M, V, seen, -1.0f, w, listb, geometry, &acc);
    float sb = -s;

    if ((sf + sb < minlen) || (listf.size () + listb.size () < 2))
      {
        samples.truncate (nsample0);
        return false;
      }

    line_t l;
    for (int i = listb.size () - 1; i >= 0; i--)
      {
        l.xyz.push_back (geometry->conformal2xyz (glm::vec2 (listb[i].x, listb[i].y)));
        l.norm.push_back (listb[i].z);
      }
    for (size_t i = 0; i < listf.size (); i++)
      {
        l.xyz.push_back (geometry->conformal2xyz (glm::vec2 (listf[i].x, listf[i].y)));
        l.norm.push_back (listf[i].z);
      }
    lines.push_back (l);
    range.push_back (std::make_pair (nsample0, samples.sample.size ()));

    return true;
  };

  // Seeds at distance dsep on both sides of the samples of a line
  auto growFrom = [&] (int line0)
  {
    std::queue<int> queue;
    queue.push (line0);
    while (! queue.empty ())
      {
        int line = queue.front (); queue.pop ();

        // Samples of this line (they are contiguous); one candidate pair every dsep / 2 along the line
        std::vector<int> ks;
        for (size_t k = range[line].first; k < range[line].second; k++)
          ks.push_back (k);
        std::sort (ks.begin (), ks.end (), [&] (int i, int j) 
                   { return samples.sample[i].s < samples.sample[j].s; });

        float slast = -std::numeric_limits<float>::max ();
        for (int k : ks)
          {
            const auto smp = samples.sample[k];
            if (smp.s - slast < 0.5f * dsep)
              continue;
            if (glm::length (smp.t) == 0.0f)
              continue;
            slast = smp.s;
            glm::vec3 n = glm::normalize (glm::cross (smp.p, smp.t));
            for (float side : {-1.0f, +1.0f})
              {
                glm::vec3 c = glm::normalize (smp.p + side * dsep * n);
                if (samples.near (c, 0.99f * dsep, -1, 0.0f, 0.0f))
                  continue;
                int itc = geometry->locateTriangle (smp.it, c);
                if (itc < 0)
                  continue;
                if (computeLine (itc, c))
                  queue.push (lines.size () - 1);
              }
          }
      }
  };

  // Initial seeds : the regular sample of triangles, in order; each one that is far enough 
  // from the existing lines starts a new family of lines
  for (int it : seeds)
    {
      int jglo[3], itri[3];
      glm::vec3 X[3];
      geometry->getTriangleNeighbours (it, jglo, itri, X);
      glm::vec3 c = glm::normalize (X[0] + X[1] + X[2]);
      if (samples.near (c, dsep, -1, 0.0f, 0.0f))
        continue;
      if (computeLine (it, c))
        growFrom (lines.size () - 1);
    }

  // Distribute the lines over the buffers
  const int N = stream_data.size ();
  for (size_t i = 0; i < lines.size (); i++)
    {
      auto & sd = stream_data[i % N];
      for (size_t k = 0; k < lines[i].xyz.size (); k++)
        sd.push (lines[i].xyz[k], lines[i].norm[k]);
      sd.push (0.0f, 0.0f, 0.0f, 0.0f);
    }

}

void FieldStream::streamline_t::render 
  (const bool & wide, const float & Width, const View & view) const
{
  Program * program = Program::load ("STREAM");
  if (wide)
    {
      float width = view.pixelToDistAtNadir (Width);
      program->set ("width", width);
      unsigned int ind[12] = {1, 0, 2, 3, 1, 2, 1, 3, 4, 1, 4, 5};
      glDrawElementsInstanced (GL_TRIANGLES, 12, GL_UNSIGNED_INT, ind, d.size);
    }
  else
    {
      glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, d.size);
    }
}

void FieldStream::render (const View & view, const OptionsLight & light) const
{
  Program * program = Program::load ("STREAM");
  program->use ();

  view.setMVP (program);
  program->set ("scale0", opts.scale);

  palette.set (program);

  std::vector<float> valmin = getMinValue ();
  std::vector<float> valmax = getMaxValue ();

  program->set ("valmin", valmin[0]);
  program->set ("valmax", valmax[0]);
  program->set ("normmax", valmax[0]);
  program->set ("accelt", opts.stream.motion.timeaccel);
  program->set ("nwaves", opts.stream.motion.nwaves);

  double timea = getTime () - d.time0;
  program->set ("timea", float (timea));

  bool wide = opts.stream.width > 0.0f;
  float Width = 5.0f * opts.stream.width;

  program->set ("motion", opts.stream.motion.on);
  program->set ("scalenorm", ! opts.stream.motion.on);

  for (const auto & s : d.stream)
    s.VAID.render (wide, Width, view);

  view.delMVP (program);

}

}
