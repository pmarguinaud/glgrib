#include "glGrib/FieldParticle.h"
#include "glGrib/GeometryLambert.h"
#include "glGrib/GeometryGaussian.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Clear.h"
#include "glGrib/Trigonometry.h"

#include <random>
#include <algorithm>

namespace glGrib
{

namespace
{

const int particle_state_idx = 4;  // As in shaders/include/particle/buffer_index.h
const int particle_trail_idx = 5;
const int particle_count0_idx = 6;
const int particle_count1_idx = 7;
const float a = 6371229.0f;        // Earth radius, m

// Cube maps (OpenGL conventions) : direction of the centre of texel (i, j) of face f, and texel
// containing a direction

glm::vec3 cubeDirection (int f, int i, int j, int nf)
{
  float u = 2.0f * (i + 0.5f) / nf - 1.0f, v = 2.0f * (j + 0.5f) / nf - 1.0f;
  glm::vec3 r;
  switch (f)
    {
      case 0: r = glm::vec3 (+1.0f, -v, -u); break;
      case 1: r = glm::vec3 (-1.0f, -v, +u); break;
      case 2: r = glm::vec3 (+u, +1.0f, +v); break;
      case 3: r = glm::vec3 (+u, -1.0f, -v); break;
      case 4: r = glm::vec3 (+u, -v, +1.0f); break;
      default: r = glm::vec3 (-u, -v, -1.0f); break;
    }
  return glm::normalize (r);
}

int cubeTexel (const glm::vec3 & r, int nf)
{
  float ax = std::abs (r.x), ay = std::abs (r.y), az = std::abs (r.z);
  int f;
  float sc, tc, ma;
  if ((ax >= ay) && (ax >= az))
    {
      f = r.x > 0.0f ? 0 : 1; ma = ax;
      sc = r.x > 0.0f ? -r.z : +r.z; tc = -r.y;
    }
  else if (ay >= az)
    {
      f = r.y > 0.0f ? 2 : 3; ma = ay;
      sc = r.x; tc = r.y > 0.0f ? +r.z : -r.z;
    }
  else
    {
      f = r.z > 0.0f ? 4 : 5; ma = az;
      sc = r.z > 0.0f ? +r.x : -r.x; tc = -r.y;
    }
  int i = static_cast<int> (0.5f * (sc / ma + 1.0f) * nf);
  int j = static_cast<int> (0.5f * (tc / ma + 1.0f) * nf);
  i = std::max (0, std::min (nf - 1, i));
  j = std::max (0, std::min (nf - 1, j));
  return (f * nf + j) * nf + i;
}

}

glm::vec3 FieldParticle::fromComputational (const glm::vec3 & c) const
{
  // Stretching of the latitude, then rotation
  // (cos (lat) / cos (coordy) = sqrt (opc2^2 - omc2^2) / (opc2 + omc2 * sin (coordy)), exact near the poles)
  float sc = std::max (-1.0f, std::min (1.0f, c.z));
  float den = d.opc2 + d.omc2 * sc;
  float sg = (d.omc2 + d.opc2 * sc) / den;
  float h = std::sqrt (d.opc2 * d.opc2 - d.omc2 * d.omc2) / den;
  return d.rot * glm::vec3 (h * c.x, h * c.y, sg);
}

glm::vec3 FieldParticle::toComputational (const glm::vec3 & p) const
{
  // Inverse of fromComputational : rotation by the transpose, then inverse stretching
  glm::vec3 q = glm::transpose (d.rot) * p;
  float sg = std::max (-1.0f, std::min (1.0f, q.z));
  float den = d.opc2 - d.omc2 * sg;
  float sc = (d.opc2 * sg - d.omc2) / den;
  float h = std::sqrt (d.opc2 * d.opc2 - d.omc2 * d.omc2) / den;
  return glm::vec3 (h * q.x, h * q.y, sc);
}

FieldParticle::gl_object_t::~gl_object_t ()
{
  if (texture)
    glDeleteTextures (1, &texture);
  if (vao)
    glDeleteVertexArrays (1, &vao);
  if (counts[0])
    glDeleteBuffers (2, counts);
}

FieldParticle * FieldParticle::clone () const
{
  FieldParticle * fld = new FieldParticle (Field::Privatizer ());
  *fld = *this;
  return fld;
}

void FieldParticle::setup (const Field::Privatizer, Loader * ld, const OptionsField & o)
{
  opts = o;

  FieldMetadata meta_u, meta_v, meta_n, meta_d;
  BufferPtr<float> data_u, data_v, data_n, data_d;


  ld->load (&data_u, Loader::Request (opts.path, opts.slot).setComponent (0, 2).setDiff (opts.diff.on).setMissing (opts.missing),
            opts.geometry, &meta_u);
  ld->load (&data_v, Loader::Request (opts.path, opts.slot).setComponent (1, 2).setDiff (opts.diff.on).setMissing (opts.missing),
            opts.geometry, &meta_v);

  setGeometry (ld->loadVectorGeometry (opts.path, opts.geometry, opts.slot));

  const auto & geometry = getGeometry ();
  const int np = geometry->getNumberOfPoints ();

  Loader::uv2nd (geometry, data_u, data_v, data_n, data_d, meta_u, meta_v, meta_n, meta_d);

  palette = Palette (opts.palette, 0.0f, meta_n.valmax);
  d.speedmax = std::max (meta_n.valmax, 1.0f);

  // Wind as 3D vectors tangent to the sphere (m/s) : grid-relative components are rotated
  // to the local East/North (angle of the grid x-axis from applyUVangle), and the speed
  // is scaled like data_n (map factor)

  BufferPtr<float> angle (np);
  for (int i = 0; i < np; i++)
    angle[i] = 0.0f;
  bool earth_relative = (meta_u.uvRelativeToGrid == 0)
                     && dynamic_cast<const GeometryLambert *> (geometry.get ());
  if (! earth_relative)
    geometry->applyUVangle (angle);

  std::vector<glm::vec3> w (np);
  // One byte per point : threads writing bits of the same word of a std::vector<bool> race
  std::vector<char> valid (np);

  float latmin = +pi, latmax = -pi, lonref = 0.0f, dlmin = +2 * pi, dlmax = -2 * pi;

  {
    float lat, lon;
    geometry->index2latlon (0, &lat, &lon);
    lonref = lon;
  }

#pragma omp parallel for reduction (min:latmin,dlmin) reduction (max:latmax,dlmax)
  for (int i = 0; i < np; i++)
    {
      float lat, lon;
      geometry->index2latlon (i, &lat, &lon);
      latmin = std::min (latmin, lat); latmax = std::max (latmax, lat);
      float dl = std::remainder (lon - lonref, 2.0f * pi);
      dlmin = std::min (dlmin, dl); dlmax = std::max (dlmax, dl);

      valid[i] = (data_u[i] != meta_u.valmis) && (data_v[i] != meta_v.valmis);
      if (! valid[i])
        {
          w[i] = glm::vec3 (0.0f);
          continue;
        }
      float uv = std::sqrt (data_u[i] * data_u[i] + data_v[i] * data_v[i]);
      float f = uv > 0.0f ? data_n[i] / uv : 1.0f;
      float c = std::cos (deg2rad * angle[i]), s = std::sin (deg2rad * angle[i]);
      float ue = f * (c * data_u[i] - s * data_v[i]);
      float ve = f * (s * data_u[i] + c * data_v[i]);
      glm::vec3 e (-std::sin (lon), std::cos (lon), 0.0f);
      glm::vec3 n (-std::sin (lat) * std::cos (lon), -std::sin (lat) * std::sin (lon), std::cos (lat));
      w[i] = ue * e + ve * n;
    }

  // Wind at a point (radians) : barycentric interpolation in the triangle of the grid
  // containing the point; false where the wind is not defined
  auto windAt = [&] (float lon, float lat, glm::vec3 * v) -> bool
  {
    int it = geometry->getTriangle (rad2deg * lon, rad2deg * lat);
    if (it < 0)
      return false;
    int jglo[3], itri[3];
    glm::vec3 X[3];
    geometry->getTriangleNeighbours (it, jglo, itri, X);
    if ((! valid[jglo[0]]) || (! valid[jglo[1]]) || (! valid[jglo[2]]))
      return false;
    glm::vec3 p (std::cos (lat) * std::cos (lon), std::cos (lat) * std::sin (lon), std::sin (lat));
    // Barycentric weights in the plane of the triangle
    glm::vec3 nt = glm::cross (X[1] - X[0], X[2] - X[0]);
    float n2 = glm::dot (nt, nt);
    if (n2 <= 0.0f)
      return false;
    glm::vec3 s (0.0f);
    float ws = 0.0f;
    for (int k = 0; k < 3; k++)
      {
        const glm::vec3 & B = X[(k+1)%3], & C = X[(k+2)%3];
        float wk = std::max (0.0f, glm::dot (glm::cross (C - B, p - B), nt) / n2);
        s += wk * w[jglo[k]];
        ws += wk;
      }
    if (ws <= 0.0f)
      return false;
    *v = s / ws;
    return true;
  };

  float res = opts.particle.resolution > 0.0f ? deg2rad * opts.particle.resolution
                                              : geometry->resolution ();
  res = std::max (res, 0.01f * deg2rad);

  d.gl = std::make_shared<gl_object_t> ();
  glGenTextures (1, &d.gl->texture);

  std::vector<float> tex;

  const GeometryGaussian * gg = dynamic_cast<const GeometryGaussian *> (geometry.get ());
  d.cube = gg != nullptr;

  if (d.cube)
    {
      // Cube map on the computational sphere, where the grid is uniform (no pole over the
      // stretching pole); res is the spacing of the grid on this sphere, and the texels at the
      // centre of the faces, the largest ones, measure 2 / nf
      gg->getStretching (&d.rot, &d.omc2, &d.opc2);
      d.nf = std::min (4096, static_cast<int> (std::ceil (2.0f / res)));

      const int nf = d.nf;
      tex.resize (6 * 4 * nf * nf, 0.0f);

#pragma omp parallel for collapse (2)
      for (int f = 0; f < 6; f++)
      for (int j = 0; j < nf; j++)
        for (int i = 0; i < nf; i++)
          {
            glm::vec3 p = fromComputational (cubeDirection (f, i, j, nf));
            float lon = std::atan2 (p.y, p.x), lat = std::asin (std::max (-1.0f, std::min (1.0f, p.z)));
            glm::vec3 v;
            if (! windAt (lon, lat, &v))
              continue;
            float * t = &tex[4 * ((f * nf + j) * nf + i)];
            t[0] = v.x; t[1] = v.y; t[2] = v.z; t[3] = 1.0f;
          }

      glBindTexture (GL_TEXTURE_CUBE_MAP, d.gl->texture);
      for (int f = 0; f < 6; f++)
        glTexImage2D (GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA16F, nf, nf, 0, GL_RGBA, GL_FLOAT, &tex[4 * f * nf * nf]);
      glTexParameteri (GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri (GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glTexParameteri (GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
      glBindTexture (GL_TEXTURE_CUBE_MAP, 0);
    }
  else
    {
      // Regular lon/lat texture over the domain
      d.periodic = (dlmax - dlmin) > 2.0f * pi - 3.0f * res;

      if (d.periodic)
        {
          d.nx = std::min (8192, static_cast<int> (std::round (2.0f * pi / res)));
          d.lon0 = -pi;
          d.dlon = 2.0f * pi / d.nx;
        }
      else
        {
          d.nx = std::min (8192, static_cast<int> (std::ceil ((dlmax - dlmin) / res)) + 1);
          d.lon0 = lonref + dlmin;
          d.dlon = (dlmax - dlmin) / (d.nx - 1);
        }

      d.ny = std::min (4096, static_cast<int> (std::ceil ((latmax - latmin) / res)) + 1);
      d.lat0 = latmin;
      d.dlat = (latmax - latmin) / (d.ny - 1);

      tex.resize (4 * d.nx * d.ny, 0.0f);

#pragma omp parallel for
      for (int j = 0; j < d.ny; j++)
        for (int i = 0; i < d.nx; i++)
          {
            glm::vec3 v;
            if (! windAt (d.lon0 + i * d.dlon, d.lat0 + j * d.dlat, &v))
              continue;
            float * t = &tex[4 * (j * d.nx + i)];
            t[0] = v.x; t[1] = v.y; t[2] = v.z; t[3] = 1.0f;
          }

      glBindTexture (GL_TEXTURE_2D, d.gl->texture);
      glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA16F, d.nx, d.ny, 0, GL_RGBA, GL_FLOAT, tex.data ());
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, d.periodic ? GL_REPEAT : GL_CLAMP_TO_EDGE);
      glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glBindTexture (GL_TEXTURE_2D, 0);
    }

  glGenVertexArrays (1, &d.gl->vao);

  d.mask.resize (tex.size () / 4);
  for (size_t k = 0; k < d.mask.size (); k++)
    d.mask[k] = tex[4 * k + 3] > 0.0f;

  // Particles : random positions in the domain (reproducible), random ages

  // Buffers for particle.number particles; the number of active particles depends on the view
  const float lonw = d.periodic ? 2.0f * pi : (d.nx - 1) * d.dlon;
  const float zmin = d.cube ? -1.0f : std::sin (d.lat0);
  const float zmax = d.cube ? +1.0f : std::sin (d.lat0 + (d.ny - 1) * d.dlat);
  const float lonmin = d.cube ? -pi : d.lon0;
  const float lonlen = d.cube ? 2.0f * pi : lonw;
  d.N = std::max (100, opts.particle.number);
  d.K = std::max (2, opts.particle.trail);

  std::vector<float> state (4 * d.N), trail (4 * d.N * d.K);
  std::mt19937 gen (opts.particle.seed);
  std::uniform_real_distribution<float> uni (0.0f, 1.0f);

  for (int i = 0; i < d.N; i++)
    {
      glm::vec3 p (1.0f, 0.0f, 0.0f);
      for (int k = 0; k < 100; k++)
        {
          float z = zmin + uni (gen) * (zmax - zmin);
          float lon = lonmin + uni (gen) * lonlen, r = std::sqrt (std::max (0.0f, 1.0f - z * z));
          p = glm::vec3 (r * std::cos (lon), r * std::sin (lon), z);
          if (defined (p))
            break;
        }
      state[4*i+0] = p.x; state[4*i+1] = p.y; state[4*i+2] = p.z;
      state[4*i+3] = uni (gen) * opts.particle.lifetime;
      for (int k = 0; k < d.K; k++)
        {
          float * t = &trail[4 * (i * d.K + k)];
          t[0] = p.x; t[1] = p.y; t[2] = p.z; t[3] = 0.0f;
        }
    }

  // Even density : G x G cells of equal area (Lambert azimuthal projection centred on the
  // respawn cap), about even.cell particles per cell when the domain fills the cap; element 0
  // of each buffer counts the occupied cells
  d.G = std::max (4, static_cast<int> (std::ceil (std::sqrt (4.0f * d.N / (pi * std::max (1.0f, opts.particle.even.cell))))));
  glGenBuffers (2, d.gl->counts);
  for (int k = 0; k < 2; k++)
    {
      std::vector<GLuint> zero (1 + d.G * d.G, 0);
      glBindBuffer (GL_SHADER_STORAGE_BUFFER, d.gl->counts[k]);
      glBufferData (GL_SHADER_STORAGE_BUFFER, zero.size () * sizeof (GLuint), zero.data (), GL_DYNAMIC_COPY);
    }
  glBindBuffer (GL_SHADER_STORAGE_BUFFER, 0);

  d.state = OpenGLBufferPtr<float> (state);
  d.trail = OpenGLBufferPtr<float> (trail);

  meta.push_back (meta_n);
  meta.push_back (meta_d);

  // High and low labels of the norm
  if (opts.hilo.on)
    setupHilo (data_n);

  if (opts.no_value_pointer.on)
    {
      clear (data_n);
      clear (data_d);
    }

  values.push_back (data_n);
  values.push_back (data_d);

  setReady ();
}

void FieldParticle::setWindUniforms (Program * program) const
{
  // Lon/lat texture on unit 0, cube map on unit 1 (samplers of different types)
  program->set ("wind", 0);
  program->set ("wind_cube", 1);
  program->set ("wind_is_cube", d.cube);
  if (d.cube)
    {
      glEnable (GL_TEXTURE_CUBE_MAP_SEAMLESS);
      glActiveTexture (GL_TEXTURE1);
      glBindTexture (GL_TEXTURE_CUBE_MAP, d.gl->texture);
      glActiveTexture (GL_TEXTURE0);
      program->set ("wind_rot", d.rot);
      program->set ("wind_omc2", d.omc2);
      program->set ("wind_opc2", d.opc2);
      return;
    }
  glActiveTexture (GL_TEXTURE0);
  glBindTexture (GL_TEXTURE_2D, d.gl->texture);
  program->set ("wind_lon0", d.lon0);
  program->set ("wind_lat0", d.lat0);
  program->set ("wind_dlon", d.dlon);
  program->set ("wind_dlat", d.dlat);
  program->set ("wind_nx", d.nx);
  program->set ("wind_ny", d.ny);
  program->set ("wind_periodic", d.periodic);
}

bool FieldParticle::defined (const glm::vec3 & p) const
{
  if (d.cube)
    return d.mask[cubeTexel (toComputational (p), d.nf)];
  float lon = std::atan2 (p.y, p.x), lat = std::asin (std::max (-1.0f, std::min (1.0f, p.z)));
  float x = std::fmod (lon - d.lon0 + 4.0f * pi, 2.0f * pi) / d.dlon;
  float y = (lat - d.lat0) / d.dlat;
  int ix = static_cast<int> (std::round (x)), iy = static_cast<int> (std::round (y));
  if (d.periodic)
    ix = ix % d.nx;
  if ((ix < 0) || (ix >= d.nx) || (iy < 0) || (iy >= d.ny))
    return false;
  return d.mask[iy * d.nx + ix];
}

void FieldParticle::update (const View & view) const
{
  // Visible part of the domain : screen points sampled on a regular grid. The number of
  // active particles follows the fraction of the screen covered by the domain; particles
  // respawn in a spherical cap containing the visible points, and die when they leave it
  const int ns = 16;
  int nin = 0;
  std::vector<glm::vec3> vis;
  for (int j = 0; j < ns; j++)
  for (int i = 0; i < ns; i++)
    {
      glm::vec3 p;
      float x = (i + 0.5f) * view.getWidth () / ns, y = (j + 0.5f) * view.getHeight () / ns;
      if (! view.getXYZFromScreenCoords (x, y, &p))
        continue;
      p = glm::normalize (p);
      if (defined (p))
        {
          nin++;
          vis.push_back (p);
        }
    }

  glm::vec3 cap_c (0.0f, 0.0f, 1.0f);
  float cap_cos = -1.0f;   // Whole sphere
  if (vis.size () > 0)
    {
      glm::vec3 s (0.0f);
      for (const auto & p : vis)
        s += p;
      if (glm::length (s) > 0.0f)
        {
          cap_c = glm::normalize (s);
          float cmin = 1.0f;
          for (const auto & p : vis)
            cmin = std::min (cmin, glm::dot (p, cap_c));
          // Margin of one sample interval
          float r = std::acos (std::max (-1.0f, cmin)) * (1.0f + 2.0f / ns);
          cap_cos = r >= pi ? -1.0f : std::cos (r);
        }
    }

  int Nactive = std::max (std::min (d.N, 100), static_cast<int> (static_cast<float> (d.N) * nin / (ns * ns)));

  Program * program = Program::load ("PARTICLE_UPDATE");
  program->use ();

  setWindUniforms (program);

  program->set ("N", d.N);
  program->set ("Nactive", Nactive);
  program->set ("cap_c", cap_c);
  program->set ("cap_cos", cap_cos);
  program->set ("K", d.K);
  program->set ("head", static_cast<int> ((d.frame + 1) % d.K));
  program->set ("frame", static_cast<int> (d.frame));
  program->set ("seed", opts.particle.seed);
  // Time step : given, or such that the fastest particles move by particle.speed pixels
  float dta = opts.particle.dt > 0.0f ? opts.particle.dt / a
            : opts.particle.speed * view.pixelToDistAtNadir (1.0f) / d.speedmax;
  program->set ("dta", dta);
  program->set ("lifetime", std::max (1.0f, opts.particle.lifetime));
  program->set ("droprate", opts.particle.droprate);
  program->set ("dropbump", opts.particle.dropbump);
  program->set ("speedmax", d.speedmax);

  // Particles per cell : counts of the previous frame (read), counts of this frame (cleared, written)
  program->set ("even", opts.particle.even.on);
  program->set ("G", d.G);
  program->set ("cell_R", std::sqrt (std::max (1e-12f, 2.0f * (1.0f - cap_cos))));   // Radius of the cap in the projection
  program->set ("crowd", opts.particle.even.crowd);
  const GLuint cprev = d.gl->counts[d.frame % 2], ccur = d.gl->counts[(d.frame + 1) % 2];
  // (counted also without even density : cheap, and useful for diagnostics)
  GLuint zero = 0;
  glBindBuffer (GL_SHADER_STORAGE_BUFFER, ccur);
  glClearBufferData (GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
  glBindBuffer (GL_SHADER_STORAGE_BUFFER, 0);
  glBindBufferBase (GL_SHADER_STORAGE_BUFFER, particle_count0_idx, cprev);
  glBindBufferBase (GL_SHADER_STORAGE_BUFFER, particle_count1_idx, ccur);

  d.state->bind (GL_SHADER_STORAGE_BUFFER, particle_state_idx);
  d.trail->bind (GL_SHADER_STORAGE_BUFFER, particle_trail_idx);

  glDispatchCompute ((d.N + 255) / 256, 1, 1);
  glMemoryBarrier (GL_SHADER_STORAGE_BARRIER_BIT);

  d.frame++;
}

void FieldParticle::render (const View & view, const OptionsLight & light) const
{
  // Move the particles once per frame (cylindrical maps draw the field several times),
  // on the first pass drawn : the passes outside the window are skipped
  int first = 0;
  while ((first + 1 < view.getNumberOfPasses ()) && (! view.isPassNeeded (first)))
    first++;
  if (view.getPass () == first)
    update (view);

  Program * program = Program::load ("PARTICLE");
  program->use ();

  view.setMVP (program);
  program->set ("scale0", opts.scale);
  palette.set (program);

  std::vector<float> valmax = getMaxValue ();
  program->set ("valmax", valmax[0]);
  program->set ("K", d.K);
  program->set ("head", static_cast<int> (d.frame % d.K));
  program->set ("fade", opts.particle.fade);
  program->set ("opacity", opts.particle.opacity);
  program->set (light);

  d.trail->bind (GL_SHADER_STORAGE_BUFFER, particle_trail_idx);

  glBindVertexArray (d.gl->vao);

  const int n = d.N * (d.K - 1);

  if (opts.particle.width > 0.0f)
    {
      program->set ("width", view.pixelToDistAtNadir (5.0f * opts.particle.width));
      unsigned int ind[12] = {1, 0, 2, 3, 1, 2, 1, 3, 4, 1, 4, 5};
      glDrawElementsInstanced (GL_TRIANGLES, 12, GL_UNSIGNED_INT, ind, n);
    }
  else
    {
      glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, n);
    }

  glBindVertexArray (0);

  view.delMVP (program);

  renderHilo (view);

  renderFrame (view);
}

}
