#include "glGrib/Field.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Program.h"
#include "glGrib/Palette.h"
#include "glGrib/Units.h"
#include "glGrib/Shell.h"

#include "glGrib/FieldScalar.h"
#include "glGrib/FieldVector.h"
#include "glGrib/FieldContour.h"
#include "glGrib/FieldIsoFill.h"
#include "glGrib/FieldStream.h"
#include "glGrib/FieldParticle.h"
#include "glGrib/FieldVertical.h"

#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"

#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#include <limits>

namespace
{

// Number of rings of neighbours of jglo0 (up to radius) without a value greater (lo = false)
// or smaller (lo = true) than the value of jglo0; on a plateau, an equal value at a point of
// smaller index counts as greater (smaller), so that one point of the plateau only can be a
// high (low). Missing points are crossed but not compared.
int hiloCount (glGrib::const_GeometryPtr geometry, glGrib::BufferPtr<float> data,
               int jglo0, int radius, bool lo, float valmis)
{
  std::vector<int> neigh;
  std::set<int> seen;
  
  seen.insert (jglo0);

  std::set<int> seen1, * s2 = &seen1, seen2, * s1 = &seen2;

  // s1 : last inserted values
  // s2 : values being inserted
  s1->insert (jglo0);

  const float v0 = data[jglo0];

  for (int j = 1; j <= radius; j++)
    {

      s2->clear ();

      for (std::set<int>::iterator it = s1->begin (); it != s1->end (); ++it)
        {
          int jglo1 = *it;
          geometry->getPointNeighbours (jglo1, &neigh);
          for (size_t i = 0; i < neigh.size (); i++)
            {
              int jglo2 = neigh[i];
              if (seen.find (jglo2) != seen.end ())
                continue;
              const float v2 = data[jglo2];
              if (v2 != valmis)
                {
                  if ((v2 == v0) && (jglo2 < jglo0))
                    return j-1;
                  if (lo ? (v2 < v0) : (v2 > v0))
                    return j-1;
                }
              s2->insert (jglo2);
            }
        }


      for (std::set<int>::iterator it = s2->begin (); it != s2->end (); ++it)
        seen.insert (*it);

      std::swap (s1, s2);
    }

  return radius;
}

}

void glGrib::Field::setupLabels (glGrib::BufferPtr<float> data)
{
  if (opts.hilo.on)
    setupHilo (data);

  if (opts.values.on)
    {
      const float valmis = meta.size () > 0 ? meta[0].valmis : std::numeric_limits<float>::quiet_NaN ();
      gridValues.setup (opts.values, getGeometry (), data, valmis);
      gridValues.setScale (opts.scale);
    }
}

void glGrib::Field::setupHilo (glGrib::BufferPtr<float> data)
{
  class hilo_t
  {
  public:
    std::vector<float> X, Y, Z, A;
    std::vector<std::string> L;
    void push (const std::string & l, float x, float y, float z, float a = 0.0f)
    {
      L.push_back (l);
      X.push_back (x); Y.push_back (y);
      Z.push_back (z); A.push_back (a);
    }
  };

  hilo_t lhilo;

  const auto & geometry = getGeometry ();
  const int np = geometry->getNumberOfPoints ();

  const float radius = deg2rad * opts.hilo.radius;
  const float valmis = meta.size () > 0 ? meta[0].valmis : std::numeric_limits<float>::quiet_NaN ();

  // Label of each point (0, 'H', 'L'): the labels are then pushed in the order of the grid,
  // whatever the order of the threads (collisions hide the later of two labels)
  std::vector<char> label (np, 0);

#pragma omp parallel for
  for (int jglo = 0; jglo < np; jglo++)
    {
      if (data[jglo] == valmis)
        continue;

      float mesh = geometry->getLocalMeshSize (jglo);

      int r = std::max (1, static_cast<int> (radius / mesh));
      int chi = hiloCount (geometry, data, jglo, r, false, valmis);
      bool lhi = chi >= r;
      bool llo = lhi ? false : hiloCount (geometry, data, jglo, r, true, valmis) >= r;

      if (lhi || llo)
        label[jglo] = lhi ? 'H' : 'L';
    }

  for (int jglo = 0; jglo < np; jglo++)
    if (label[jglo])
      {
        float lon, lat;
        geometry->index2latlon (jglo, &lat, &lon);
        float x, y, z;
        lonlat2xyz (lon, lat, &x, &y, &z);
        lhilo.push (std::string (1, label[jglo]), x, y, z);
      }

  glGrib::FontPtr font = getGlGribFontPtr (opts.hilo.font);

  hilo.setup (font, lhilo.L, lhilo.X, lhilo.Y, lhilo.Z, lhilo.A, 
              opts.hilo.font.bitmap.scale, glGrib::StringTypes::C);
  hilo.setForegroundColor (opts.hilo.font.color.foreground);
  hilo.setCollision (opts.hilo.collision.on);
  hilo.setScale (opts.scale);

}

namespace
{

bool hasParamIdTable (glGrib::SQLite & db)
{
  int count = 0;
  glGrib::SQLite::stmt st = db.prepare ("SELECT COUNT (*) FROM sqlite_master WHERE type = 'table' "
                                       "AND name = 'PARAMID2OPTIONS';");
  st.fetchRow (&count);
  return count > 0;
}

}

void glGrib::Field::getUserPref (glGrib::OptionsField * opts, glGrib::Loader * ld, int slot)
{
  // Colours or values given (a colour table of the user) : the preference is not applied, it
  // would mix its name and range with them
  if ((opts->seen.count ("--palette.colors") > 0) || (opts->seen.count ("--palette.values") > 0))
    return;

  glGrib::OptionsField opts_sql = *opts;
  glGrib::OptionsField opts_ref;
  
  glGrib::FieldMetadata meta;

  // Vector fields have two files per slot : read u
  std::string type = opts->type;
  std::transform (type.begin (), type.end (), type.begin (), ::toupper);
  const int mult = ((type == "VECTOR") || (type == "STREAM") || (type == "PARTICLE")) ? 2 : 1;

  ld->load (nullptr, glGrib::Loader::Request (opts_sql.path, slot).setComponent (0, mult), opts->geometry, &meta);

  const glGrib::UnitConversion units (opts->units, meta, opts->diff.on);

  glGrib::SQLite db (glGrib::Resolve ("glGrib.db"));
  
  std::string options;

  if (meta.CLNOMA != "")
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM CLNOMA2OPTIONS WHERE CLNOMA = ?;");
      st.bindall (&meta.CLNOMA);
      if (st.fetchRow (&options))
        goto found;
    }

  if ((meta.discipline != 255) && (meta.parameterCategory != 255) && (meta.parameterNumber != 255))
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM GRIB2OPTIONS WHERE discipline = ? "
		                           "AND parameterCategory = ? AND parameterNumber = ?;");
      st.bindall (&meta.discipline, &meta.parameterCategory, &meta.parameterNumber);
      if (st.fetchRow (&options))
        goto found;
    }

  // paramId of ecCodes (GRIB1 and GRIB2); a user database made by an older glgrib may not
  // have the table
  if ((meta.paramId != 0) && hasParamIdTable (db))
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM PARAMID2OPTIONS WHERE paramId = ?;");
      st.bindall (&meta.paramId);
      if (st.fetchRow (&options))
        goto found;
    }

  return;

found:
  // Only the palette is applied (decision X1) : the other options of old entries are ignored
  opts_sql.parseUnseen (options.c_str ());

  // The values of the preferences are in the units of the file
  if (! units.identity ())
    {
      auto & p = opts_sql.palette;
      auto read = [&] (const std::string & name)
      {
        return (options.find (name + " ") != std::string::npos) && (opts->seen.count (name) == 0);
      };
      if (read ("--palette.min") && (! glGrib::Palette::isDefaultMin (p.min)))
        p.min = units.apply (p.min);
      if (read ("--palette.max") && (! glGrib::Palette::isDefaultMax (p.max)))
        p.max = units.apply (p.max);
      if (read ("--palette.values"))
        for (auto & v : p.values)
          v = units.apply (v);
      // Figures of the colour bar : in the units asked
      if (read ("--palette.scale"))
        p.scale = 1.0f;
      if (read ("--palette.offset"))
        p.offset = 0.0f;
    }

  opts->palette = opts_sql.palette;
}

glGrib::Field * glGrib::Field::create (const glGrib::OptionsField & opts, glGrib::Loader * ld)
{
  glGrib::Field * fld = nullptr;

  if (opts.path.size () == 0)
    return nullptr;

  try
    {

      glGrib::OptionsField opts1 = opts;

      std::string type = opts1.type;

      std::transform (type.begin (), type.end (), type.begin (), ::toupper);

      // The particles move with the speeds of the file
      const bool units = ((opts.units.name != "") && (opts.units.name != "file")) || (opts.units.scale != 1.0f) || (opts.units.offset != 0.0f);
      if (type == "PARTICLE")
        opts1.units = glGrib::OptionsUnits ();
     
      // No preferences for a difference : they are those of the parameter, not of a difference
      if (opts.user_pref.on && (! opts.diff.on))
        getUserPref (&opts1, ld, opts.slot);
     
     
      // Shared options that some types do not support (decision FP10) : a warning, not an
      // error, so that one set of options can be applied to several types
      struct unsupported_t
      {
        std::string option;
        bool on;
        std::vector<std::string> types;
      };
      const std::vector<unsupported_t> unsupported =
      {
        {"geometry.height.on", opts1.geometry.height.on, {"ISOFILL", "STREAM", "PARTICLE"}},
        {"mpiview.on",         opts1.mpiview.on,         {"VECTOR", "STREAM", "PARTICLE", "CONTOUR", "ISOFILL", "VERTICAL"}},
        {"hilo.on",            opts1.hilo.on,            {"VERTICAL"}},
        {"values.on",          opts1.values.on,          {"VERTICAL"}},
        {"diff.on",            opts1.diff.on,            {"VERTICAL"}},
        {"units",              units,                         {"PARTICLE"}},
      };

      for (const auto & u : unsupported)
        if (u.on && (std::find (u.types.begin (), u.types.end (), type) != u.types.end ()))
          std::cerr << "Warning: " << u.option << " is not supported by " << type
                    << " fields; ignored" << std::endl;

      const Field::Privatizer priv;

      if (type == "VECTOR")
        fld = new glGrib::FieldVector (priv);
      else if (type == "STREAM")
        fld = new glGrib::FieldStream (priv);
      else if (type == "PARTICLE")
        fld = new glGrib::FieldParticle (priv);
      else if (type == "CONTOUR")
        fld = new glGrib::FieldContour (priv);
      else if (type == "SCALAR")
        {
          switch (opts1.scalar.pack.bits)
            {
              case  8: fld = new glGrib::FieldScalar< 8> (priv); break;
              case 16: fld = new glGrib::FieldScalar<16> (priv); break;
              case 32: fld = new glGrib::FieldScalar<32> (priv); break;
              default:
                throw std::runtime_error (std::string ("Wrong number of bits for packing field: ") +
                                          std::to_string (opts1.scalar.pack.bits));
            }
        }
      else if (type == "ISOFILL")
        fld = new glGrib::FieldIsoFill (priv);
      else if (type == "VERTICAL")
        fld = new glGrib::FieldVertical (priv);
      else
        throw std::runtime_error (std::string ("Unknown field type : ") + type);
     
      fld->setup (priv, ld, opts1);
    }
  catch (const std::runtime_error & e)
    {

      if (opts.fatal.on)
        throw e;

      std::cout << "Cannot load field : " << e.what () << std::endl;
      // The rest is drawn, but glgrib exits with status 1
      glGrib::setExitFailure ();

      if (fld != nullptr)
        {
          delete fld;
	  fld = nullptr;
	}
    }

  return fld;
}

void glGrib::Field::saveOptions () const
{
  // The palette only (decision X1), into the database of the user
  glGrib::OptionsField opts1, opts2;
  opts1.palette = opts.palette;

  // Values in the units of the file ; the figures of the colour bar do not change
  if ((! meta.empty ()) && ((meta[0].unitsScale != 1.0) || (meta[0].unitsOffset != 0.0)))
    {
      glGrib::UnitConversion units;
      units.scale = meta[0].unitsScale;
      units.offset = meta[0].unitsOffset;
      auto & p = opts1.palette;
      if (! glGrib::Palette::isDefaultMin (p.min))
        p.min = units.revert (p.min);
      if (! glGrib::Palette::isDefaultMax (p.max))
        p.max = units.revert (p.max);
      for (auto & v : p.values)
        v = units.revert (v);
      p.offset = p.offset + p.scale * units.offset;
      p.scale = p.scale * units.scale;
    }

  const std::string options = opts1.asOption (opts2);

  const std::string dir = glGrib::userDir ();
  const std::string file = dir + "/glGrib.db";

  try
    {
      if (dir == "")
        throw std::runtime_error ("no home directory");

      // A difference has no preferences : its palette is not that of the parameter
      if (opts.diff.on)
        throw std::runtime_error ("the palette of a difference is not saved");

      // Keys : CLNOMA, GRIB2 parameter, and paramId when there is no CLNOMA (the GRIB2 entry,
      // read before the paramId, is written too, so that the palette saved comes back)
      const bool lclnoma = meta[0].CLNOMA != "";
      const bool lgrib2 = (meta[0].discipline != 255) && (meta[0].parameterCategory != 255) && (meta[0].parameterNumber != 255);
      const bool lparamid = (! lclnoma) && (meta[0].paramId != 0);

      std::string key;
      if (lclnoma)
        key = meta[0].CLNOMA;
      else if (lgrib2)
        key = "GRIB2 " + std::to_string (meta[0].discipline) + "/" + std::to_string (meta[0].parameterCategory)
            + "/" + std::to_string (meta[0].parameterNumber);
      if (lparamid)
        key = key + (key == "" ? "" : " and ") + "paramId " + std::to_string (meta[0].paramId);
      if (key == "")
        throw std::runtime_error ("the field has neither a CLNOMA, a GRIB2 parameter nor a paramId");

      struct stat st;
      if (stat (file.c_str (), &st) != 0)
        {
          // First save : copy of the installed database
          const std::string inst = glGrib::Resolve ("glGrib.db");
          if (stat (inst.c_str (), &st) != 0)
            throw std::runtime_error ("glGrib.db not found");
          if ((stat (dir.c_str (), &st) != 0) && (mkdir (dir.c_str (), 0755) != 0))
            throw std::runtime_error ("cannot create " + dir + ": " + strerror (errno));
          std::ifstream in (inst, std::ios::binary);
          std::ofstream out (file, std::ios::binary);
          out << in.rdbuf ();
          out.close ();
          if ((! in) || (! out))
            throw std::runtime_error ("cannot copy " + inst + " to " + file);
          std::cout << "Created " << file << " from " << inst << std::endl;
        }

      glGrib::SQLite db (file);

      if (lclnoma)
        {
          glGrib::SQLite::stmt st = db.prepare ("INSERT OR REPLACE INTO CLNOMA2OPTIONS (CLNOMA, options) VALUES (?, ?);");
          st.bindall (&meta[0].CLNOMA, &options);
          st.execute ();
        }
      if (lgrib2)
        {
          glGrib::SQLite::stmt st = db.prepare ("INSERT OR REPLACE INTO GRIB2OPTIONS (discipline, "
                                               "parameterCategory, parameterNumber, options) VALUES (?, ?, ?, ?);");
          st.bindall (&meta[0].discipline, &meta[0].parameterCategory, &meta[0].parameterNumber, &options);
          st.execute ();
        }
      if (lparamid)
        {
          // A user database made by an older glgrib has no table PARAMID2OPTIONS
          db.execute ("CREATE TABLE IF NOT EXISTS PARAMID2OPTIONS (paramId INTEGER PRIMARY KEY, OPTIONS VARCHAR (500));");
          glGrib::SQLite::stmt st = db.prepare ("INSERT OR REPLACE INTO PARAMID2OPTIONS (paramId, options) VALUES (?, ?);");
          st.bindall (&meta[0].paramId, &options);
          st.execute ();
        }

      std::cout << "Saved the palette of " << key << " into " << file << " : " << (options == "" ? "(default palette)" : options) << std::endl;
    }
  catch (const std::exception & e)
    {
      std::cout << "Cannot save the palette into " << file << " : " << e.what () << std::endl;
    }

}

template <int N>
void glGrib::FieldPacked<N>::setHeightScale (const glGrib::FieldMetadata & meta)
{
  // GP11 : height.scale is an exaggeration factor of heights in metres (geopotential / g);
  // other units : heights above the minimum of the field (Q9)
  const float a = 6371229.0f;
  glGrib::warnHeightUnits (meta);
  const float tometre = glGrib::heightToMetre (meta);
  const float f = opts.geometry.height.scale * tometre / a;
  height_offset = f * (meta.valmin - glGrib::heightBase (meta));
  height_scale  = f * (meta.valmax - meta.valmin);
}

template <int N>
void glGrib::FieldPacked<N>::loadHeight (glGrib::OpenGLBufferPtr<T> buf, glGrib::Loader * ld, const glGrib::FieldMetadata & self)
{
  if (! opts.geometry.height.on)
    return;
  
  if (opts.geometry.height.path == "")
    {
      heightbuffer = buf;
      setHeightScale (self);
    }
  else
    {
      const auto & geometry = getGeometry ();
 
      glGrib::GeometryPtr geometry_height = glGrib::Geometry::load (ld, opts.geometry.height.path, opts.geometry);

      if (! geometry_height->isEqual (*geometry))
        throw std::runtime_error (std::string ("Field and height have different geometries"));

      const int size = geometry->getNumberOfPoints ();

      glGrib::BufferPtr<float> data;
      glGrib::FieldMetadata meta;

      ld->load (&data, opts.geometry.height.path, opts.geometry, &meta);

      heightbuffer = glGrib::OpenGLBufferPtr<T> (size);

      pack (data, size, meta.valmin, meta.valmax, 
            meta.valmis, heightbuffer);

      setHeightScale (meta);

    }

}

template <int N>
void glGrib::FieldPacked<N>::createMask (glGrib::Loader * ld)
{
  if (! opts.scalar.mask.on)
    return;

  if (opts.scalar.mask.path != "")
    {
      const auto & geometry = getGeometry ();

      glGrib::GeometryPtr geometry_height = glGrib::Geometry::load (ld, opts.scalar.mask.path, opts.geometry);
      if (! geometry_height->isEqual (*geometry))
        throw std::runtime_error (std::string ("Field and mask have different geometries"));

      const int size = geometry->getNumberOfPoints ();
      glGrib::FieldMetadata meta;
      BufferPtr<float> data;

      ld->load (&data, opts.scalar.mask.path, opts.geometry, &meta);
      maskbuffer = glGrib::OpenGLBufferPtr<float> (size);

      auto maskbuffer_ = maskbuffer->map ();
     
      for (int i = 0; i < size; i++)
        maskbuffer_[i] = data[i];
    }
  else
    {
      const auto & geometry = getGeometry ();
      const int size = geometry->getNumberOfPoints ();
     
      std::vector<float> mask (size);
     
      const std::vector<float> & X = opts.scalar.mask.x;
      const std::vector<float> & Y = opts.scalar.mask.y;
     
      if ((X.size () < 2) || (X.size () != Y.size ()))
        throw std::runtime_error ("mask.x and mask.y must have the same size, at least 2");

      for (size_t j = 0; j + 1 < X.size (); j++)
        if (! (X[j] < X[j+1]))
          throw std::runtime_error ("mask.x must be strictly increasing");

      // Piecewise-linear interpolation; x increases with i, so the segment
      // index only moves forward. Outside [X.front (), X.back ()], the first
      // or last segment is extended.
      size_t j = 0;
      for (int i = 0; i < size; i++)
        {
          float x = ((float)i)/((float)size);
          while ((j + 2 < X.size ()) && (X[j+1] < x))
            j++;
          mask[i] = Y[j] + (x - X[j]) * (Y[j+1] - Y[j]) / (X[j+1] - X[j]);
        }
     
      for (int i = 0; i < size; i++)
        mask[i] = ((float)opts.scalar.mask.frames) * mask[i];
     
      maskbuffer = glGrib::OpenGLBufferPtr<float> (size);
      auto maskbuffer_ = maskbuffer->map ();
     
      if (opts.scalar.mask.rand.on)
        {
          for (int i = 0; i < size; i++)
            {
              int s = size - i;
              int j = rand () % s;
              int k = s - 1;
              maskbuffer_[i] = mask[j];
              mask[j] = mask[k];
            }
        }
      else
        {
          for (int i = 0; i < size; i++)
            maskbuffer_[i] = mask[i];
        }
    }
}

template <int N>
void glGrib::FieldPacked<N>::bindMask (int attr) const
{
  if (maskbuffer)
    {
      maskbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
    }
  else
    {
      glDisableVertexAttribArray (attr);
      glVertexAttrib1f (attr, 0.0f);
    }
}

template <int N>
void glGrib::FieldPacked<N>::bindHeight (int attr) const
{
  if (heightbuffer)
    {
      heightbuffer->bind (GL_ARRAY_BUFFER);
      glEnableVertexAttribArray (attr);
      glVertexAttribPointer (attr, 1, getOpenGLType<T> (), GL_TRUE, 0, nullptr);
    }
  else
    {
      glDisableVertexAttribArray (attr);
      glVertexAttrib1f (attr, 0.0f);
    }
}

void glGrib::Field::renderLabels (const glGrib::View & view) const
{
  if (opts.values.on)
    gridValues.render (view);
  if (opts.hilo.on)
    hilo.render (view, glGrib::OptionsLight ());
}

template <int N>
void glGrib::FieldPacked<N>::pack 
  (const glGrib::BufferPtr<float> & f, const int n, const float valmin, 
   const float valmax, const float valmis, glGrib::OpenGLBufferPtr<T> & bp)
{
  const T nmax = std::numeric_limits<T>::max () - 1;
  // Constant field: middle level (unpacked as valmin whatever the level)
  const bool constant = ! (valmax > valmin);
  auto b = bp->map ();
#pragma omp parallel for
  for (int i = 0; i < n; i++)
    if (f[i] == valmis)
      b[i] = 0;
    else if (constant)
      b[i] = 1 + nmax / 2;
    else
      b[i] = 1 + (T)std::round (static_cast<double> (nmax) * (f[i] - valmin) / (valmax - valmin));
}

template <int N>
void glGrib::FieldPacked<N>::unpack 
  (glGrib::BufferPtr<float> & f, const int n, const float valmin, 
   const float valmax, const float valmis, const glGrib::OpenGLBufferPtr<T> & bp)
{
  const T nmax = std::numeric_limits<T>::max () - 1;
  auto b = bp->map ();
#pragma omp parallel for
  for (int i = 0; i < n; i++)
    if (b[i] == 0)
      f[i] = valmis;
    else
      f[i] = valmin + (valmax - valmin) * (b[i] - 1) / nmax;
}

void glGrib::Field::frame_t::render (const glGrib::View & view) const
{
  const auto & opts = field->opts;
  const auto & geom = field->getGeometry ();

  glGrib::Program * program = glGrib::Program::load ("FRAME"); 

  program->use ();
  view.setMVP (program);
  
  program->set ("scale0", opts.scale * 1.001f);
  program->set ("colorb", opts.geometry.frame.color1);
  program->set ("colorw", opts.geometry.frame.color2);
  program->set ("dlon", opts.geometry.frame.dlon);
  program->set ("dlat", opts.geometry.frame.dlat);

  if (opts.geometry.frame.width > 0.0f)
    {
      float width = view.pixelToDistAtNadir (opts.geometry.frame.width);
      program->set ("width", width);
      elements.drawInstanced (GL_TRIANGLES, geom->getFrameNumberOfPoints ());
    }
  else
    {
      glDrawArraysInstanced (GL_LINE_STRIP, 0, 2, geom->getFrameNumberOfPoints ());
    }

}

void glGrib::Field::update ()
{
  frameNumber++;
}


template class glGrib::FieldPacked< 8>;
template class glGrib::FieldPacked<16>;
template class glGrib::FieldPacked<32>;



