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
#include "glGrib/Styles.h"

#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#include <limits>

void glGrib::Field::setupLabels (glGrib::BufferPtr<float> data)
{
  const float valmis = meta.size () > 0 ? meta[0].valmis : std::numeric_limits<float>::quiet_NaN ();

  if (opts.hilo.on)
    {
      hilo.setup (opts.hilo, getGeometry (), data, valmis);
      hilo.setScale (opts.scale);
    }

  if (opts.values.on)
    {
      gridValues.setup (opts.values, getGeometry (), data, valmis);
      gridValues.setScale (opts.scale);
    }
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

namespace
{

// Options of the palette saved for a parameter in a database, in the units of the file

bool findPref (const std::string & file, const glGrib::FieldMetadata & meta, std::string * options)
{
  glGrib::SQLite db (file);
  
  if (meta.CLNOMA != "")
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM CLNOMA2OPTIONS WHERE CLNOMA = ?;");
      st.bindall (&meta.CLNOMA);
      if (st.fetchRow (options))
        return true;
    }

  if ((meta.discipline != 255) && (meta.parameterCategory != 255) && (meta.parameterNumber != 255))
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM GRIB2OPTIONS WHERE discipline = ? "
		                           "AND parameterCategory = ? AND parameterNumber = ?;");
      st.bindall (&meta.discipline, &meta.parameterCategory, &meta.parameterNumber);
      if (st.fetchRow (options))
        return true;
    }

  // paramId of ecCodes (GRIB1 and GRIB2); a user database made by an older glgrib may not
  // have the table
  if ((meta.paramId != 0) && hasParamIdTable (db))
    {
      glGrib::SQLite::stmt st = db.prepare ("SELECT options FROM PARAMID2OPTIONS WHERE paramId = ?;");
      st.bindall (&meta.paramId);
      if (st.fetchRow (options))
        return true;
    }

  return false;
}

// Values of the options read from a string, from their units (from) to those of the field (to)

class Converter
{
public:
  Converter (const std::string & _options, const std::set<std::string> & _seen,
             const glGrib::UnitConversion & _from, const glGrib::UnitConversion & _to)
    : options (" " + _options + " "), seen (_seen), from (_from), to (_to) {}
  bool read (const std::string & name) const
  {
    return (options.find (" " + name + " ") != std::string::npos) && (seen.count (name) == 0);
  }
  void value (const std::string & name, float * v) const
  {
    if (read (name))
      *v = apply (*v);
  }
  void values (const std::string & name, std::vector<float> * list) const
  {
    if (read (name))
      for (auto & v : *list)
        v = apply (v);
  }
  void interval (const std::string & name, float * v) const
  {
    if (read (name))
      *v = static_cast<float> (*v * to.scale / from.scale);
  }
private:
  // No arithmetic on the values when the units are the same
  float apply (float v) const
  {
    return (from.scale == to.scale) && (from.offset == to.offset) ? v : to.apply (from.revert (v));
  }
  const std::string options;
  const std::set<std::string> & seen;
  const glGrib::UnitConversion & from, & to;
};

// The palette of the options given is not completed by the palette of a style, which has its own 
// colours and values

bool paletteGiven (const std::set<std::string> & seen)
{
  static const std::vector<std::string> list = 
    {"name", "min", "max", "values", "colors", "rainbow.on", "generate.on", "fixed.on"};
  return std::any_of (list.begin (), list.end (), [&seen] (const std::string & o) 
                      { return seen.count ("--palette." + o) > 0; });
}

}

// Options of a field from its parameter : 
//  - style.name : the style of this name
//  - the palette saved by the user (Ctrl-S)
//  - the style of the parameter (styles.json)
//  - the palette of the parameter in the installed glGrib.db
// Only the palette is applied (decision X1), unless style.on; the options given are kept

void glGrib::Field::getUserPref (glGrib::OptionsField * opts, glGrib::Loader * ld, int slot)
{
  // Colours or values given (a colour table of the user) : the preference is not applied, it
  // would mix its name and range with them
  const bool own = (opts->seen.count ("--palette.colors") > 0) || (opts->seen.count ("--palette.values") > 0);
  if (own && (! opts->style.on))
    return;

  glGrib::FieldMetadata meta;

  // Vector fields have two files per slot : read u
  std::string type = opts->type;
  std::transform (type.begin (), type.end (), type.begin (), ::toupper);
  const int mult = ((type == "VECTOR") || (type == "STREAM") || (type == "PARTICLE")) ? 2 : 1;

  ld->load (nullptr, glGrib::Loader::Request (opts->path, slot).setComponent (0, mult), opts->geometry, &meta);

  // Style

  const glGrib::Styles styles;
  const glGrib::Styles::style_t * style = nullptr;

  if (opts->style.name != "")
    {
      style = styles.find (opts->style.name);
      if (style == nullptr)
        {
          std::string list;
          for (const auto & n : styles.getNames ())
            list += " " + n;
          throw std::runtime_error ("Unknown style " + opts->style.name + "; known styles :" + list);
        }
    }
  else
    {
      style = styles.find (meta, mult == 2);
      if (opts->style.on && (style == nullptr))
        std::cerr << "Warning: no style for " << meta.getName () << "; see style.name" << std::endl;
    }

  // Palette saved by the user : different from the installed one, of which the database of the user 
  // is a copy

  std::string pref;
  bool haspref = false;
  
  if (opts->user_pref.on && (opts->style.name == ""))
    {
      std::string inst;
      const std::vector<std::string> files = glGrib::ResolveAll ("glGrib.db");
      const bool hasinst = findPref (files.back (), meta, &inst);
      if (files.size () > 1)
        haspref = findPref (files.front (), meta, &pref) && ((! hasinst) || (pref != inst));
      if ((! haspref) && hasinst && ((style == nullptr) || paletteGiven (opts->seen)))
        {
          haspref = true;
          pref = inst;
        }
    }

  const bool whole = (style != nullptr) && opts->style.on;
  const glGrib::UnitConversion file;          // Values in the units of the file
  glGrib::UnitConversion from;                // Values in the units of the style
  
  if (style != nullptr)
    {
      glGrib::OptionsUnits o;
      o.name = style->units;
      const glGrib::FieldMetadata m = styles.withUnits (*style, meta);
      from = glGrib::UnitConversion (o, m, false);
      bool same = glGrib::sameUnits (m.units, meta.units);
      // Some fields in % are between 0 and 1 (SURFNEBUL.HAUTE, CLOUD_FRACTI) : the values tell
      if ((style->units == "%") && from.identity ())
        {
          glGrib::BufferPtr<float> values;
          glGrib::FieldMetadata v;
          ld->load (&values, glGrib::Loader::Request (opts->path, slot).setComponent (0, mult), opts->geometry, &v);
          if ((v.valmax > 0.0f) && (v.valmax <= 1.01f))
            {
              from.scale = 100.0;
              same = false;
            }
        }
      // Units of the field : those of the style, unless they are given
      const bool given = (opts->seen.count ("--units.name") > 0) || (opts->seen.count ("--units.scale") > 0) 
                      || (opts->seen.count ("--units.offset") > 0);
      if (whole && (! given) && (style->units != "") && (type != "PARTICLE"))
        {
          // The units of the file, if they are assumed, are not those of the field
          if (same)
            opts->units.name = style->units;
          else if (! from.identity ())
            {
              opts->units.scale = from.scale;
              opts->units.offset = from.offset;
              opts->units.name = style->units;
            }
        }
    }

  const glGrib::UnitConversion units (opts->units, meta, opts->diff.on);

  // The palette

  if ((! own) && (haspref || ((style != nullptr) && (! paletteGiven (opts->seen)))))
    {
      const std::string options = haspref ? pref : glGrib::Styles::getPalette (*style);

      glGrib::OptionsField opts_sql = *opts;
      // Only the palette is applied : the other options of old entries are ignored
      opts_sql.parseUnseen (options.c_str ());

      const Converter c (options, opts->seen, haspref ? file : from, units);
      auto & p = opts_sql.palette;
      if (! glGrib::Palette::isDefaultMin (p.min))
        c.value ("--palette.min", &p.min);
      if (! glGrib::Palette::isDefaultMax (p.max))
        c.value ("--palette.max", &p.max);
      c.values ("--palette.values", &p.values);
      // Figures of the colour bar : in the units asked
      if (! units.identity ())
        {
          if (c.read ("--palette.scale"))
            p.scale = 1.0f;
          if (c.read ("--palette.offset"))
            p.offset = 0.0f;
        }
      // Lines : the weak winds are drawn too
      if ((! haspref) && ((type == "STREAM") || (type == "PARTICLE")))
        for (auto & col : p.colors)
          if (col.a == 0)
            col = glGrib::OptionColor (192, 192, 192);
      opts->palette = opts_sql.palette;
    }

  // The rest of the style

  if (whole)
    {
      const std::string options = glGrib::Styles::getOptions (*style);
      glGrib::OptionsField o = *opts;
      o.parseUnseen (options.c_str ());
      o.palette = opts->palette;
      const Converter c (options, opts->seen, from, units);
      c.values ("--contour.levels", &o.contour.levels);
      c.value ("--contour.min", &o.contour.min);
      c.value ("--contour.max", &o.contour.max);
      c.value ("--contour.reference", &o.contour.reference);
      c.interval ("--contour.interval", &o.contour.interval);
      c.values ("--isofill.levels", &o.isofill.levels);
      c.value ("--isofill.min", &o.isofill.min);
      c.value ("--isofill.max", &o.isofill.max);
      c.value ("--isofill.reference", &o.isofill.reference);
      c.interval ("--isofill.interval", &o.isofill.interval);
      // The type is kept when it needs other files
      if (mult == 2)
        o.type = opts->type;
      *opts = o;
    }
}

glGrib::Field * glGrib::Field::create (const glGrib::OptionsField & opts, glGrib::Loader * ld)
{
  glGrib::Field * fld = nullptr;

  if (opts.path.size () == 0)
    return nullptr;

  try
    {

      glGrib::OptionsField opts1 = opts;

      auto upper = [] (std::string t)
      {
        std::transform (t.begin (), t.end (), t.begin (), ::toupper);
        return t;
      };

      std::string type = upper (opts1.type);

      // The particles move with the speeds of the file
      const bool units = ((opts.units.name != "") && (opts.units.name != "file")) || (opts.units.scale != 1.0f) || (opts.units.offset != 0.0f);
      if (type == "PARTICLE")
        opts1.units = glGrib::OptionsUnits ();
     
      // No preferences for a difference : they are those of the parameter, not of a difference
      if ((opts.user_pref.on || opts.style.on || (opts.style.name != "")) && (! opts.diff.on))
        getUserPref (&opts1, ld, opts.slot);

      // The style may choose it
      type = upper (opts1.type);
     
     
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
    hilo.render (view);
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



