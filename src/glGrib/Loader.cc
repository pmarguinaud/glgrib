#include "glGrib/Loader.h"
#include "glGrib/Units.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Geometry.h"
#include "glGrib/Palette.h"
#include "glGrib/Container.h"
#include "glGrib/Grok.h"
#include "glGrib/Scanning.h"

#include <map>
#include <eccodes.h>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <string>
#include <sstream>
#include <limits>
#include <errno.h>
#include <time.h>

namespace glGrib
{

HandlePtr Loader::handleFromFile (const std::string & f)
{
  std::string file, ext;

  splitFieldRef (f, &file, &ext);

  // One stat of the file at each lookup : the handles of a file changed on disk are dropped
  const FileStamp stamp (file);

  // Search cache
  for (cache_t::iterator it = cache.begin (); it != cache.end (); it++)
    if ((it->file == f) && (it->stamp == stamp))
      {
        entry_t e = *it;
        cache.erase (it);
	cache.push_front (e);
	return e.ghp;
      }

  cache.remove_if ([&file, &stamp] (const entry_t & e) { return (e.path == file) && (e.stamp != stamp); });

  HandlePtr ghp;

  // The container of the review and diff modes is shared : its index gives the
  // offset of their messages
  Container * cont = Container::create (file, true);

  try
    {
      ghp = cont->getHandleByExt (ext);
    }
  catch (...)
    {
      Container::remove (cont);
      throw;
    }

  Container::remove (cont);

  if (this->size > 0)
    {
      entry_t e;
      e.file = f;
      e.path = file;
      e.stamp = stamp;
      e.ghp = ghp;
      cache.push_front (e);
      // Reduce cache size
      while (cache.size () > this->size)
        cache.pop_back ();
    }

  return ghp;
}

namespace
{

// Date of the fields which have none
const OptionDate nodate (255, 255, 255, 255, 255, 255);

std::string slotString (float fslot)
{
  std::ostringstream ss;
  ss << fslot;
  return ss.str ();
}

// A missing value outside the range valmin .. valmax
float missingAbove (float valmin, float valmax)
{
  float valmis = valmax + 1.0f + (valmax - valmin);
  if (! (valmis > valmax))
    valmis = 2.0f * std::abs (valmax) + 1.0f;
  return valmis;
}

}

void Loader::load (BufferPtr<float> * ptr, const Request & req, const OptionsGeometry & opts_geom,
                   FieldMetadata * meta)
{
  loadFile (ptr, req, opts_geom, meta);

  const UnitConversion u (req.units, *meta, req.diff);

  if ((req.ncomp == 2) && (u.offset != 0.0))
    throw std::runtime_error ("The units of a wind cannot have an offset");

  u.apply (meta);

  if (u.identity () || (ptr == nullptr))
    return;

  // The values are those of this request only : they are converted in place. The missing value
  // is chosen again, outside of the new range
  BufferPtr<float> & val = *ptr;
  const float valmis1 = meta->valmis, valmis2 = missingAbove (meta->valmin, meta->valmax);
  const size_t size = val->size ();

#pragma omp parallel for
  for (size_t i = 0; i < size; i++)
    val[i] = val[i] == valmis1 ? valmis2 : u.apply (val[i]);

  meta->valmis = valmis2;
}

void Loader::loadFile (BufferPtr<float> * ptr, const Request & req, const OptionsGeometry & opts_geom,
                       FieldMetadata * meta)
{
  const std::vector<OptionFieldRef> & file = req.path;
  const float fslot = req.slot;
  const int mult = req.ncomp, base = req.comp;
  const bool diff = req.diff;
  const OptionsMissing & opts_missing = req.missing;

  if (! (fslot >= 0.0f))
    throw std::runtime_error (std::string ("Slot ") + slotString (fslot) + " is negative");

  int islot = static_cast<int> (fslot);
  float a, b;

  // Number of files read : one slot, or two for a diff or an interpolation
  const bool two = diff || (fslot != static_cast<float> (islot));
  const size_t need = mult * (islot + (two ? 2 : 1));
  if (file.size () < need)
    throw std::runtime_error (std::string ("Slot ") + slotString (fslot) + (diff ? " with diff.on" : "")
                            + " needs " + std::to_string (need) + " files, " 
                            + std::to_string (file.size ()) + " given");

  if (diff)
    {
      a = +1.0f; 
      b = -1.0f;
    }
  else
    {
      b = fslot - static_cast<float> (islot);
      a = 1.0f  - b;
      if (fslot == static_cast<float> (islot))
        return load (ptr, file[mult*islot+base], opts_geom, meta, opts_missing);
    }


  const std::string file1 = file[mult*(islot+0)+base];
  const std::string file2 = file[mult*(islot+1)+base];

  const_GeometryPtr geom1 = Geometry::load (this, file1, opts_geom);
  const_GeometryPtr geom2 = Geometry::load (this, file2, opts_geom);

  if (! geom1->isEqual (*geom2))
    {
      if (diff)
        throw std::runtime_error (std::string ("The two fields of the diff have different grids : ") 
                                  + file1 + ", " + file2);
      throw std::runtime_error (std::string ("Slots ") + std::to_string (islot) + " and " 
                                + std::to_string (islot + 1) + " have different grids : " 
                                + file1 + ", " + file2);
    }

  FieldMetadata meta1, meta2;

  if (ptr == nullptr)
    {
      load (nullptr, file1, opts_geom, &meta1, opts_missing);
      *meta = meta1;
    }
  else
    {
      BufferPtr<float> val1, val2;

      load (&val1, file1, opts_geom, &meta1, opts_missing);
      load (&val2, file2, opts_geom, &meta2, opts_missing);
    
      int size = geom1->size ();
      BufferPtr<float> val = BufferPtr<float> (size);
    
      float valmin = +std::numeric_limits<float>::max (), 
            valmax = -std::numeric_limits<float>::max ();
    
      auto missing = [&] (int i) 
      { 
        return (val1[i] == meta1.valmis) || (val2[i] == meta2.valmis); 
      };

      for (int i = 0; i < size; i++)
        if (! missing (i))
          {
            float v = a * val1[i] + b * val2[i];
            val[i] = v;
            valmin = std::min (v, valmin);
            valmax = std::max (v, valmax);
          }

      // No valid point
      if (valmin > valmax)
        valmin = valmax = 0.0f;

      if (diff)
        {
          float valm = std::max (std::abs (valmin), std::abs (valmax));
          valmin = - valm;
          valmax = + valm;
        }

      // The missing value is chosen once the range is known, outside of it
      const float valmis = missingAbove (valmin, valmax);

      for (int i = 0; i < size; i++)
        if (missing (i))
          val[i] = valmis;
    
      *meta = meta1;
    
      if ((! diff) && (! (meta1.term == nodate)) && (! (meta2.term == nodate)))
        meta->term = OptionDate::interpolate (meta1.term, meta2.term, a);

      meta->valmin = valmin;
      meta->valmax = valmax;
      meta->valmis = valmis;
    
      *ptr = val;
    }
}

GeometryPtr Loader::loadVectorGeometry (const std::vector<OptionFieldRef> & path, 
                                              const OptionsGeometry & opts_geom, float fslot)
{
  const int islot = static_cast<int> (fslot);
  GeometryPtr geom_u = Geometry::load (this, path[2*islot+0], opts_geom);
  const_GeometryPtr geom_v = Geometry::load (this, path[2*islot+1], opts_geom);
  if (! geom_u->isEqual (*geom_v))
    throw std::runtime_error (std::string ("Components u and v have different grids : ") 
                              + path[2*islot+0] + ", " + path[2*islot+1]);
  return geom_u;
}

void Loader::load (BufferPtr<float> * ptr, const OptionFieldRef & file, 
		   const OptionsGeometry & opts_geom,  
                   FieldMetadata * meta, const OptionsMissing & opts_missing)
{
  HandlePtr ghp = handleFromFile (file);
  codes_handle * h = ghp->getCodesHandle ();

  double vmis = 0.0;
  if (codes_get_double (h, "missingValue", &vmis) != 0)
    throw std::runtime_error (std::string ("Cannot read missingValue in `") + file + "'");

  // Metadata-only loads do not decode the values
  float vmin = 0.0f, vmax = 0.0f;

  if (ptr != nullptr)
    {
      size_t v_len = 0;
      if (codes_get_size (h, "values", &v_len) != 0)
        throw std::runtime_error (std::string ("Cannot read values in `") + file + "'");

      BufferPtr<float> val = BufferPtr<float> (v_len);

      // Decode into float directly (ecCodes 2.30 or later) for the packings that support it;
      // codes_get_float_array fails on others (IEEE, ...) : decode as double, convert in parallel
      bool decoded = v_len == 0;
#if ECCODES_VERSION >= 23000
      if (! decoded)
        {
          char packingType[128] = "";
          size_t len = sizeof (packingType);
          if (codes_get_string (h, "packingType", packingType, &len) != 0)
            packingType[0] = '\0';
          const std::string pt = packingType;
          if ((pt == "grid_simple") || (pt == "grid_second_order"))
            {
              size_t f_len = v_len;
              decoded = (codes_get_float_array (h, "values", &val[0], &f_len) == 0) && (f_len == v_len);
            }
        }
#endif
      if (! decoded)
        {
          Buffer<double> v (v_len);
          if (codes_get_double_array (h, "values", &v[0], &v_len) != 0)
            throw std::runtime_error (std::string ("Cannot decode values of `") + file + "'");
#pragma omp parallel for
          for (size_t i = 0; i < v_len; i++)
            val[i] = v[i];
        }

      // Order of the points of the geometry : rows from north to south, from west to east
      val = Scanning (h).reorder (val);

      const float fmis = static_cast<float> (vmis);

      // Range of the values that are not missing
      float valmin = +std::numeric_limits<float>::max (), 
            valmax = -std::numeric_limits<float>::max ();
      const bool mon = opts_missing.on;
      const float mval = opts_missing.value, meps = opts_missing.epsilon;

#pragma omp parallel for reduction (min: valmin) reduction (max: valmax)
      for (size_t i = 0; i < v_len; i++)
        {
          if (val[i] == fmis)
            {
              if (mon)
                val[i] = mval;
            }
          else if (mon && (std::abs (val[i] - mval) <= meps))
            {
              val[i] = mval;
            }
          else
            {
              valmax = std::max (valmax, val[i]);
              valmin = std::min (valmin, val[i]);
            }
        }
 
      // No valid point
      if (valmin > valmax)
        valmin = valmax = 0.0f;

      vmin = valmin;
      vmax = valmax;

      *ptr = val;
    }

  meta->valmis = opts_missing.on ? opts_missing.value : vmis;
  meta->valmin = vmin;
  meta->valmax = vmax;

  meta->CLNOMA = "";
  if (codes_is_defined (h, "CLNOMA"))
    {
      size_t len = 0;
      codes_get_length (h, "CLNOMA", &len);
      std::vector<char> CLNOMA (len + 1, '\0');
      if (codes_get_string (h, "CLNOMA", CLNOMA.data (), &len) == 0)
        meta->CLNOMA = std::string (CLNOMA.data ());
    }

  // Name of a GRIB field ("unknown" when ecCodes does not know the parameter)
  meta->shortName = "";
  if (codes_is_defined (h, "shortName"))
    {
      size_t len = 0;
      codes_get_length (h, "shortName", &len);
      std::vector<char> shortName (len + 1, '\0');
      if (codes_get_string (h, "shortName", shortName.data (), &len) == 0)
        meta->shortName = std::string (shortName.data ());
      if (meta->shortName == "unknown")
        meta->shortName = "";
    }

  // Vertical level
  meta->typeOfLevel = "";
  meta->level = 0;
  if (codes_is_defined (h, "typeOfLevel"))
    {
      char typeOfLevel[128];
      size_t len = sizeof (typeOfLevel);
      if (codes_get_string (h, "typeOfLevel", typeOfLevel, &len) == 0)
        meta->typeOfLevel = std::string (typeOfLevel);
    }
  if (codes_is_defined (h, "level"))
    codes_get_double (h, "level", &meta->level);
  meta->units = "";
  meta->unitsScale = 1.0;
  meta->unitsOffset = 0.0;
  if (codes_is_defined (h, "units"))
    {
      char units[128];
      size_t len = sizeof (units);
      if (codes_get_string (h, "units", units, &len) == 0)
        meta->units = std::string (units);
    }

  // Coefficients of the hybrid levels
  meta->pv.clear ();
  long PVPresent = 0;
  if (codes_is_defined (h, "PVPresent"))
    codes_get_long (h, "PVPresent", &PVPresent);
  if (PVPresent)
    {
      size_t pv_len = 0;
      codes_get_size (h, "pv", &pv_len);
      meta->pv.resize (pv_len);
      if ((pv_len == 0) || (codes_get_double_array (h, "pv", &meta->pv[0], &pv_len) != 0))
        meta->pv.clear ();
    }

#define CODES_GET(attr) \
  do {                                             \
    meta->attr = 255;                              \
    if (codes_is_defined (h, #attr))               \
      if (codes_get_long (h, #attr, &meta->attr))  \
        meta->attr = 255;                          \
  } while (0)

  CODES_GET (discipline);
  CODES_GET (parameterCategory);
  CODES_GET (parameterNumber);
#undef CODES_GET

  meta->fileUnits = meta->units;

  meta->paramId = 0;
  if (codes_is_defined (h, "paramId"))
    codes_get_long (h, "paramId", &meta->paramId);

  meta->uvRelativeToGrid = 1;
  if (codes_is_defined (h, "uvRelativeToGrid"))
    codes_get_long (h, "uvRelativeToGrid", &meta->uvRelativeToGrid);
  else if (codes_is_defined (h, "resolutionAndComponentFlags"))
    {
      // Some templates have the flags only (code table 3.3, bit 5)
      long int flags = 0;
      if (codes_get_long (h, "resolutionAndComponentFlags", &flags) == 0)
        meta->uvRelativeToGrid = (flags & 8) != 0;
    }

  // Dates : reference time (dataDate, dataTime) and validity (validityDate, validityTime),
  // computed by ecCodes for GRIB1 and GRIB2, all time units and statistical processing
  auto getDate = [h] (const char * kdate, const char * ktime, OptionDate * date)
  {
    long d = 0, t = 0;
    if ((! codes_is_defined (h, kdate)) || (! codes_is_defined (h, ktime)))
      return false;
    if ((codes_get_long (h, kdate, &d) != 0) || (codes_get_long (h, ktime, &t) != 0))
      return false;
    *date = OptionDate (d / 10000, (d / 100) % 100, d % 100, t / 100, t % 100, 0);
    return true;
  };

  meta->base = OptionDate (255, 255, 255, 255, 255, 255);
  if (getDate ("dataDate", "dataTime", &meta->base))
    if (codes_is_defined (h, "second"))
      codes_get_long (h, "second", &meta->base.second);

  if (! getDate ("validityDate", "validityTime", &meta->term))
    meta->term = meta->base;

  // Length of the time interval (accumulation, mean, extreme)
  meta->period = 0.0;
  long length = 0, unit = 255;
  if (codes_is_defined (h, "lengthOfTimeRange") && codes_is_defined (h, "indicatorOfUnitForTimeRange")
   && (codes_get_long (h, "lengthOfTimeRange", &length) == 0)
   && (codes_get_long (h, "indicatorOfUnitForTimeRange", &unit) == 0))
    {
      // Code table 4.4
      static const std::map<long,double> hours = {{0, 1.0 / 60.0}, {1, 1.0}, {2, 24.0}, {10, 3.0}, 
                                                  {11, 6.0}, {12, 12.0}, {13, 1.0 / 3600.0}};
      const auto it = hours.find (unit);
      if (it != hours.end ())
        meta->period = length * it->second;
    }
  meta->step = 0.0;
  long start = 0, end = 0;
  if (codes_is_defined (h, "startStep") && codes_is_defined (h, "endStep")
   && (codes_get_long (h, "startStep", &start) == 0) && (codes_get_long (h, "endStep", &end) == 0))
    {
      meta->step = end;
      if (meta->period == 0.0)
        meta->period = end - start;
    }

  // Fields which do not come from GRIB
  const auto & extra = ghp->getExtra ();
  if (extra.on)
    {
      meta->shortName = extra.name;
      meta->units = meta->fileUnits = extra.units;
      meta->typeOfLevel = extra.typeOfLevel;
      meta->level = extra.level;
      meta->period = meta->step = 0.0;
      if (! extra.date)
        meta->base = meta->term = nodate;
    }

}

void Loader::uv2nd 
  (const_GeometryPtr geometry,
   const BufferPtr<float> data_u, const BufferPtr<float> data_v,
   BufferPtr<float> & data_n,     BufferPtr<float> & data_d,
   const FieldMetadata & meta_u,  const FieldMetadata & meta_v,
   FieldMetadata & meta_n,        FieldMetadata & meta_d)
{
  data_n = BufferPtr<float> (geometry->getNumberOfPoints ());
  data_d = BufferPtr<float> (geometry->getNumberOfPoints ());

  meta_n = meta_u; // TODO : handle this differently
  meta_d = meta_u;
  
  meta_n.valmin = Palette::defaultMin ();
  meta_n.valmax = 0.0f;
  meta_d.valmin = -180.0f;
  meta_d.valmax = +180.0f;

  // A point is missing when u or v is missing; each component is compared
  // with its own missing value
  auto missing = [&] (int i) 
  { 
    return (data_u[i] == meta_u.valmis) || (data_v[i] == meta_v.valmis); 
  };

#pragma omp parallel for
  for (int i = 0; i < geometry->getNumberOfPoints (); i++)
    if (missing (i))
      {
        data_n[i] = meta_n.valmis;
        data_d[i] = meta_d.valmis;
      }
    else
      {
        data_n[i] = std::sqrt (data_u[i] * data_u[i] + data_v[i] * data_v[i]);
        data_d[i] = rad2deg * atan2 (data_v[i], data_u[i]);
      }

  geometry->applyNormScale (data_n);

  for (int i = 0; i < geometry->getNumberOfPoints (); i++)
    if (! missing (i))
      {
        if (data_n[i] < meta_n.valmin)
          meta_n.valmin = data_n[i];
        if (data_n[i] > meta_n.valmax)
          meta_n.valmax = data_n[i];
      }
    else
      {
        data_n[i] = meta_n.valmis;
      }

  // Direction from the East : the components may be along East and North already
  if ((meta_u.uvRelativeToGrid != 0) || (! geometry->followsUVRelativeToGrid ()))
    geometry->applyUVangle (data_d);

  // applyUVangle turns every value, the missing ones too
#pragma omp parallel for
  for (int i = 0; i < geometry->getNumberOfPoints (); i++)
    if (missing (i))
      data_d[i] = meta_d.valmis;

}

}

