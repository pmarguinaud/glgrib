#include "glGrib/Landscape.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Png.h"
#include "glGrib/Jpeg.h"
#include "glGrib/Resolve.h"

#include <iostream>
#include <algorithm>
#include <exception>
#include <vector>

#include <cmath>
#include <cctype>
#include <fstream>

namespace glGrib
{

void Landscape::setupVertexAttributes () const
{
  Program * program = Program::load ("LANDSCAPE");

  const auto & geometry = getGeometry ();

  auto attr_lonlat = program->getAttributeLocation ("vertexLonLat");

  if (geometry)
    {
      geometry->bindCoordinates (attr_lonlat);
    }
  else
    {
      d.mesh.lonlat->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (attr_lonlat);
      glVertexAttribPointer (attr_lonlat, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    }

  auto attr = program->getAttributeLocation ("vertexHeight");
  if (d.heightbuffer)
    {
      d.heightbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
    }
  else
    {
      glDisableVertexAttribArray (attr);
      glVertexAttrib1f (attr, 0.0f);
    }

  if (geometry)
    geometry->bindTriangles ();
  else
    d.mesh.triangles->bind (GL_ELEMENT_ARRAY_BUFFER);
}

namespace
{

// Case-insensitive
bool endsWith (const std::string & str, const std::string & end)
{
  if (str.length () < end.length ())
    return false;
  std::string tail = str.substr (str.length () - end.length ());
  for (auto & c : tail)
    c = std::tolower (static_cast<unsigned char> (c));
  return tail == end;
}

// A PNG image has an alpha channel : colour type with alpha (4 : grey and alpha, 6 : RGBA),
// or a tRNS chunk (transparent colour or palette entries) before the image data
bool pngHasAlpha (const std::string & path)
{
  std::ifstream fh (path, std::ios::in | std::ifstream::binary);
  unsigned char h[8];

  if (! fh.read (reinterpret_cast<char*> (&h[0]), 8))
    return false;

  while (true)
    {
      if (! fh.read (reinterpret_cast<char*> (&h[0]), 8))
        return false;
      const unsigned int len = (static_cast<unsigned int> (h[0]) << 24) | (h[1] << 16) | (h[2] << 8) | h[3];
      const std::string type (reinterpret_cast<char*> (&h[4]), 4);
      if (type == "IHDR")
        {
          unsigned char ihdr[13];
          if ((len < 13) || (! fh.read (reinterpret_cast<char*> (&ihdr[0]), 13)))
            return false;
          if ((ihdr[9] == 4) || (ihdr[9] == 6))
            return true;
          fh.seekg (len - 13 + 4, std::ios::cur);
        }
      else if (type == "tRNS")
        return true;
      else if ((type == "IDAT") || (type == "IEND"))
        return false;
      else
        fh.seekg (len + 4, std::ios::cur);
      if (! fh)
        return false;
    }
}

}

void Landscape::setupMesh (int Nj)
{
  // Rows from pole to pole : Nj rows at regular latitudes, about 2 Nj cos (lat) points
  // per row (at least one per degree), and one row at +/-(90 - 1e-4) degrees on each side,
  // with one point per longitude, so that the mesh covers the poles and the longitude
  // stays defined in LATLON and MERCATOR
  Nj = std::max (Nj, 2);

  const int nrow = Nj + 2;
  const int plmin = std::min (2 * Nj, 360);
  std::vector<float> lat (nrow);
  std::vector<int> pl (nrow), off (nrow + 1);

  for (int j = 1; j <= Nj; j++)
    {
      lat[j] = halfpi - pi * static_cast<float> (j) / static_cast<float> (Nj + 1);
      pl[j] = std::max (plmin, static_cast<int> (2.0f * Nj * std::cos (lat[j])));
    }

  lat[0] = +(halfpi - 1.0e-4f * deg2rad); pl[0] = pl[1];
  lat[nrow-1] = -(halfpi - 1.0e-4f * deg2rad); pl[nrow-1] = pl[nrow-2];

  off[0] = 0;
  for (int j = 0; j < nrow; j++)
    off[j+1] = off[j] + pl[j];

  const int np = off[nrow];

  std::vector<float> lonlat (2 * np);
  for (int j = 0; j < nrow; j++)
    for (int i = 0; i < pl[j]; i++)
      {
        lonlat[2*(off[j]+i)+0] = twopi * static_cast<float> (i) / static_cast<float> (pl[j]);
        lonlat[2*(off[j]+i)+1] = lat[j];
      }

  // Triangles between two rows : walk along both rows, and advance on the row
  // whose next point has the smaller longitude
  std::vector<unsigned int> ind;
  ind.reserve (3 * 2 * np);

  for (int j = 0; j < nrow - 1; j++)
    {
      const int na = pl[j], nb = pl[j+1];
      int ia = 0, ib = 0;
      while ((ia < na) || (ib < nb))
        {
          bool advance_a = (ia < na) && ((ib == nb) || ((ia + 1) * nb <= (ib + 1) * na));
          ind.push_back (off[j+0] + ia % na);
          ind.push_back (off[j+1] + ib % nb);
          if (advance_a)
            {
              ind.push_back (off[j+0] + (ia + 1) % na);
              ia++;
            }
          else
            {
              ind.push_back (off[j+1] + (ib + 1) % nb);
              ib++;
            }
        }
    }

  d.mesh.lonlat = OpenGLBufferPtr<float> (lonlat);
  d.mesh.triangles = OpenGLBufferPtr<unsigned int> (ind);
  d.mesh.numberOfTriangles = ind.size () / 3;
}

void Landscape::setWrap ()
{
  if (! d.image.texture)
    return;

  // Repeat in longitude only when the image goes round the Earth
  bool repeat = false;

  if (d.opts.projection == "LONLAT")
    {
      float lon1 = d.opts.lonlat.position.lon1, lon2 = d.opts.lonlat.position.lon2;
      while (lon2 < lon1)
        lon2 += 360.0f;
      repeat = std::abs (lon2 - lon1 - 360.0f) < 1.0e-3f;
    }
  else if (d.opts.projection == "WEBMERCATOR")
    {
      repeat = (d.IX1 - d.IX0 + 1) == (1 << d.L);
    }

  d.image.texture->setWrap (repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
}

void Landscape::setup (Loader * ld, const OptionsLandscape & o, const image_t & image)
{
  d.opts = o;

  if (! o.on)
    return;

  const auto & pos = d.opts.lonlat.position;
  if ((pos.lon1 == pos.lon2) || (pos.lat1 == pos.lat2))
    throw std::runtime_error ("Landscape position : lon1 = lon2 or lat1 = lat2");

  if ((d.opts.projection == "WEBMERCATOR") && (! d.opts.uniform.on))
    {
      // File name : WebMercator_L_IY0_IX0_IY1_IX1.*
      std::string name = d.opts.path;

      size_t i = name.find_last_of ("/");
      if (i != std::string::npos)
        name = name.substr (i + 1);

      if ((sscanf (name.c_str (), "WebMercator_%d_%d_%d_%d_%d", &d.L, &d.IY0, &d.IX0, &d.IY1, &d.IX1) != 5)
       || (d.L < 0) || (d.L > 30) || (d.IX0 > d.IX1) || (d.IY0 > d.IY1))
        throw std::runtime_error (std::string ("Web Mercator image name is not ")
                                + "WebMercator_LEVEL_ROW1_COL1_ROW2_COL2.* : " + d.opts.path);
    }

  const bool relief = d.opts.geometry.height.on;
  std::string height_path = d.opts.geometry.height.path;
  std::string grid_path = d.opts.grid.path;

  if (relief && (height_path == ""))
    throw std::runtime_error ("Landscape relief needs --landscape.geometry.height.path");

  // The relief is drawn on the grid of the height field
  if (grid_path == "")
    grid_path = height_path;

  if (grid_path != "")
    grid_path = Resolve (grid_path);
  if (height_path != "")
    height_path = Resolve (height_path);

  if (grid_path == "")
    setupMesh (d.opts.grid.number_of_latitudes);
  else
    setGeometry (Geometry::load (ld, grid_path, d.opts.geometry));

  if (! d.opts.uniform.on)
    {
      const std::string path = Resolve (d.opts.path);

      if (image.texture && (image.path == path) && (image.format == d.opts.format))
        {
          d.image = image;
        }
      else
        {
          // RGB or RGBA : from the file (AUTO), or as given by landscape.format ; RGB drops
          // the alpha channel of an image, RGBA on an image without alpha draws it opaque
          GLint format = d.opts.format == "RGBA" ? GL_RGBA : d.opts.format == "RGB" ? GL_RGB : 0;
          BufferPtr<unsigned char> data;
          int w, h;

          GLint sizemax;
          glGetIntegerv (GL_MAX_TEXTURE_SIZE, &sizemax);

          if (endsWith (path, ".jpg") || endsWith (path, ".jpeg") || IsJpeg (path))
            {
              // The size is checked before decoding : a large image costs time and memory
              ReadJpeg (path, &w, &h, data, sizemax);
              format = GL_RGB;
            }
          else if (endsWith (path, ".png"))
            {
              if (format == 0)
                format = pngHasAlpha (path) ? GL_RGBA : GL_RGB;
              ReadPng (path, &w, &h, data, format);
            }
          else if (endsWith (path, ".bmp"))
            {
              Bitmap (path, data, &w, &h, &format);
            }
          else
            {
              throw std::runtime_error (std::string ("Unknown image format (JPEG, PNG or BMP expected) : ") + d.opts.path);
            }

          if ((sizemax < w) || (sizemax < h))
            throw std::runtime_error (std::string ("Image is too large to be used as a texture : ") + d.opts.path);

          d.image.path = path;
          d.image.format = d.opts.format;
          d.image.texture = OpenGLTexturePtr (w, h, data, format, format);
          d.image.texture->generateMipmap ();
        }

      setWrap ();
    }

  if (relief)
    {
      const auto & geometry = getGeometry ();

      // The grid is loaded once when it is the grid of the height field
      if (height_path != grid_path)
        {
          GeometryPtr geometry_height = Geometry::load (ld, height_path, d.opts.geometry);
          if (! geometry_height->isEqual (*geometry))
            throw std::runtime_error (std::string ("Landscape and height have different geometries"));
        }

      const int size = geometry->getNumberOfPoints ();

      BufferPtr<float> data;
      FieldMetadata meta;

      ld->load (&data, height_path, d.opts.geometry, &meta);

      d.heightbuffer = OpenGLBufferPtr<float> (size);

      auto height = d.heightbuffer->map ();

      // GP11 : height.scale is an exaggeration factor of physical heights;
      // radius = 1 + factor * h / a, h in metres (geopotential / g), sea level at 0;
      // other units : h = value - minimum (Q9)
      warnHeightUnits (meta);
      const float tometre = heightToMetre (meta);
      const float scale = d.opts.geometry.height.scale * tometre / 6371229.0f;
      const float base = heightBase (meta);

#pragma omp parallel for
      for (int jglo = 0; jglo < size; jglo++)
        height[jglo] = data[jglo] == meta.valmis ? 0.0f : scale * (data[jglo] - base);

    }

  setReady ();
}

void Landscape::render (const View & view, const OptionsLight & light) const
{
  Program * program = Program::load ("LANDSCAPE");
  program->use ();

  view.setMVP (program);
  program->set (light);
  program->set ("isflat", d.opts.flat.on);
  // GP11 : the relief is shaded, with normals from the height field (as reliefLight of the fields)
  program->set ("reliefLight", light.on && d.opts.geometry.height.on && (! d.opts.flat.on));

  if (! d.opts.uniform.on)
    {
      d.image.texture->bind (0);
      program->set ("tex", 0);
      program->set ("colored", 0);
    }
  else
    {
      program->set ("color0", d.opts.color);
      program->set ("colored", 1);
    }

  program->set ("scale0", d.opts.scale);

  if (d.opts.projection == "LONLAT")
    {
      program->set ("texproj", 0);
      program->set ("lonA", d.opts.lonlat.position.lon1 * deg2rad);
      program->set ("lonB", d.opts.lonlat.position.lon2 * deg2rad);
      program->set ("latA", d.opts.lonlat.position.lat1 * deg2rad);
      program->set ("latB", d.opts.lonlat.position.lat2 * deg2rad);
    }
  else if (d.opts.projection == "WEBMERCATOR")
    {
      // The texture coordinates are computed from angles relative to the north-west corner
      // of the tiles (lon0, lat0), not from metres : a float holds 2 pi a only within 2 m.
      // The rotations to the corner are given as cosine and sine in float ; the part of the
      // angle they lose (lon0lo, lat0lo) is computed here in double and subtracted in the shader
      const double N = std::ldexp (1.0, d.L);
      const double lon0 = 2.0 * M_PI * d.IX0 / N - M_PI;
      const double lat0 = std::atan (std::sinh (M_PI * (1.0 - 2.0 * d.IY0 / N)));
      const float clon0 = std::cos (lon0), slon0 = std::sin (lon0);
      const float clat0 = std::cos (lat0), slat0 = std::sin (lat0);
      const double IDX = d.IX1 - d.IX0 + 1, IDY = d.IY1 - d.IY0 + 1;
      program->set ("texproj", 1);
      program->set ("lon0cs", glm::vec2 (clon0, slon0));
      program->set ("lat0cs", glm::vec2 (clat0, slat0));
      program->set ("lon0lo", static_cast<float> (lon0 - std::atan2 (static_cast<double> (slon0), static_cast<double> (clon0))));
      program->set ("lat0lo", static_cast<float> (lat0 - std::atan2 (static_cast<double> (slat0), static_cast<double> (clat0))));
      program->set ("lat0", static_cast<float> (lat0));
      // Corner on the sphere (vertex shader), and its coordinates after the rotation to lon0
      const glm::vec3 corner (std::cos (lat0) * std::cos (lon0), std::cos (lat0) * std::sin (lon0), std::sin (lat0));
      const double cx = corner.x, cy = corner.y, cz = corner.z;
      const double x0 = cx * clon0 + cy * slon0, y0 = cy * clon0 - cx * slon0;
      program->set ("corner", corner);
      program->set ("corner0", glm::vec3 (x0, y0, cz));
      // With x0 as the shader has it (float), so that K0 + ... is z cos (lat0) - r sin (lat0)
      program->set ("K0", static_cast<float> (cz * clat0 - static_cast<double> (static_cast<float> (x0)) * slat0));
      program->set ("kx", static_cast<float> (N / (2.0 * M_PI * IDX)));
      program->set ("ky", static_cast<float> (N / (2.0 * M_PI * IDY)));
      program->set ("wrapx", static_cast<float> (N / IDX));
    }

  VAID.bind ();

  if (d.opts.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_LINE);

  // Pushed back as much as the speed of the winds (FieldVector), which is hidden otherwise : the
  // distance between the scales 1 and 1.001 is about the offset, in the units of the depth buffer
  glEnable (GL_POLYGON_OFFSET_FILL);
  glPolygonOffset (surfaceOffsetFactor, surfaceOffsetUnits);

  const auto & geometry = getGeometry ();
  if (geometry)
    geometry->renderTriangles ();
  else
    glDrawElements (GL_TRIANGLES, 3 * d.mesh.numberOfTriangles, GL_UNSIGNED_INT, nullptr);

  glDisable (GL_POLYGON_OFFSET_FILL);

  if (d.opts.wireframe.on)
    glPolygonMode (GL_FRONT_AND_BACK, GL_FILL);

  VAID.unbind ();

  view.delMVP (program);
}

}
