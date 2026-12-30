#include "glGrib/GeoPoints.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"
#include "glGrib/Utf8.h"
#include "glGrib/Palette.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <vector>
#include <limits>
#include <map>
#include <set>
#include <cmath>
#include <cstring>
#include <ctime>

#include <netcdf>
#include <netcdf.h>

namespace glGrib
{

namespace
{

const float NaN = std::numeric_limits<float>::quiet_NaN ();

// The rejected observations, drawn with one colour
class RejectedPoints : public Points
{
public:
  float getScale () const override { return getOptions ().scale; }
};

std::string textAttribute (const netCDF::NcVar & var, const std::string & name)
{
  const auto atts = var.getAtts ();
  auto it = atts.find (name);
  if (it == atts.end ())
    return "";
  std::string value;
  try
    {
      it->second.getValues (value);
    }
  catch (const netCDF::exceptions::NcException &)
    {
      return "";
    }
  // Some writers count the final NUL character
  while ((! value.empty ()) && (value.back () == '\0'))
    value.pop_back ();
  return value;
}

netCDF::NcVar getVariable (const netCDF::NcFile & nc, const std::string & name)
{
  netCDF::NcVar var = nc.getVar (name);
  if (var.isNull ())
    throw std::runtime_error (std::string ("Cannot read ") + name);
  return var;
}

// The variable of a coordinate : standard_name, or axis, or units ("" if none)
std::string findCoordinate (const netCDF::NcFile & nc, const std::string & standardName,
                            const std::string & axis, const std::string & units)
{
  const auto vars = nc.getVars ();
  if (standardName != "")
    for (const auto & v : vars)
      if (textAttribute (v.second, "standard_name") == standardName)
        return v.first;
  if (axis != "")
    for (const auto & v : vars)
      if (textAttribute (v.second, "axis") == axis)
        return v.first;
  if (units != "")
    for (const auto & v : vars)
      if (textAttribute (v.second, "units") == units)
        return v.first;
  return "";
}

// Missing values become NaN, and Points::setup drops them ; packed values are unpacked
void applyAttributes (const netCDF::NcVar & var, std::vector<float> & v)
{
  const auto atts = var.getAtts ();
  for (const char * name : {"_FillValue", "missing_value"})
    {
      auto it = atts.find (name);
      if (it == atts.end ())
        continue;
      float miss;
      it->second.getValues (&miss);
      for (auto & x : v)
        if (x == miss)
          x = NaN;
    }
  // Without _FillValue, the default fill value of the type means missing too (netCDF users guide)
  if (atts.find ("_FillValue") == atts.end ())
    {
      float fill = NaN;
      switch (var.getType ().getId ())
        {
          case NC_FLOAT: fill = NC_FILL_FLOAT; break;
          case NC_DOUBLE: fill = static_cast<float> (NC_FILL_DOUBLE); break;
          case NC_INT: fill = static_cast<float> (NC_FILL_INT); break;
          case NC_SHORT: fill = static_cast<float> (NC_FILL_SHORT); break;
          default: break;
        }
      if (fill == fill)
        for (auto & x : v)
          if (x == fill)
            x = NaN;
    }
  float scale = 1.0f, offset = 0.0f;
  auto its = atts.find ("scale_factor"), ito = atts.find ("add_offset");
  if (its != atts.end ())
    its->second.getValues (&scale);
  if (ito != atts.end ())
    ito->second.getValues (&offset);
  if ((scale != 1.0f) || (offset != 0.0f))
    for (auto & x : v)
      x = x * scale + offset;
}

// A variable of one dimension
std::vector<float> readNC (const netCDF::NcFile & nc, const std::string & name)
{
  netCDF::NcVar var = getVariable (nc, name);

  auto dims = var.getDims ();

  if (dims.size () != 1)
    throw std::runtime_error (std::string ("Variable ")
                            + name + std::string (" is not a vector"));

  std::vector<float> v (dims[0].getSize ());

  if (v.size () > 0)
    var.getVar (&v[0]);

  applyAttributes (var, v);

  return v;
}

// A variable of one dimension, or of two dimensions : the column of channel (a value of
// the coordinate variable of the second dimension, or its index if there is none)
std::vector<float> readNC (const netCDF::NcFile & nc, const std::string & name, int channel, std::string * which)
{
  netCDF::NcVar var = getVariable (nc, name);
  auto dims = var.getDims ();

  if (dims.size () == 1)
    return readNC (nc, name);

  if (dims.size () != 2)
    throw std::runtime_error (std::string ("Variable ") + name + std::string (" has more than two dimensions"));

  const std::string dname = dims[1].getName ();
  const size_t n = dims[0].getSize (), m = dims[1].getSize ();

  // Channel numbers
  std::vector<int> channels (m);
  netCDF::NcVar cvar = nc.getVar (dname);
  if ((! cvar.isNull ()) && (cvar.getDimCount () == 1) && (cvar.getDim (0).getName () == dname))
    cvar.getVar (channels.data ());
  else
    for (size_t k = 0; k < m; k++)
      channels[k] = k;

  auto it = std::find (channels.begin (), channels.end (), channel);
  if (it == channels.end ())
    {
      std::string list;
      for (size_t k = 0; k < m; k++)
        list += (k ? " " : "") + std::to_string (channels[k]);
      throw std::runtime_error ("Variable " + name + " has a dimension " + dname
                              + ": choose a channel (channel option) among " + list);
    }
  const size_t k = it - channels.begin ();

  std::vector<float> v (n);
  if (n > 0)
    var.getVar ({0, k}, {n, 1}, v.data ());
  applyAttributes (var, v);

  *which = dname + " " + std::to_string (channel);
  return v;
}

// Strings of a variable of one dimension (NC_STRING or NC_CHAR (obs, length))
std::vector<std::string> readStrings (const netCDF::NcFile & nc, const std::string & name)
{
  netCDF::NcVar var = getVariable (nc, name);
  auto dims = var.getDims ();
  std::vector<std::string> s;
  if ((var.getType () == netCDF::ncString) && (dims.size () == 1))
    {
      const size_t n = dims[0].getSize ();
      std::vector<char *> p (n, nullptr);
      if (n > 0)
        var.getVar (p.data ());
      for (auto x : p)
        s.push_back (x ? x : "");
      if (n > 0)
        nc_free_string (n, p.data ());
    }
  else if ((var.getType () == netCDF::ncChar) && (dims.size () == 2))
    {
      const size_t n = dims[0].getSize (), l = dims[1].getSize ();
      std::vector<char> c (n * l);
      if (c.size () > 0)
        var.getVar (c.data ());
      for (size_t i = 0; i < n; i++)
        s.push_back (std::string (c.data () + i * l, strnlen (c.data () + i * l, l)));
    }
  else
    {
      // Numbers
      auto v = readNC (nc, name);
      for (auto x : v)
        s.push_back (std::isnan (x) ? "" : std::to_string ((long)x));
    }
  return s;
}

// Times in seconds since 1970-01-01 00:00:00 UTC, from CF units ("seconds since 1970-01-01 00:00:00")
// Heights in metres : a height or an altitude (m, km), a depth (positive down : negative
// heights), or a pressure (Pa, hPa : height of the standard atmosphere)
std::vector<float> readHeights (const netCDF::NcFile & nc, const std::string & name)
{
  netCDF::NcVar var = getVariable (nc, name);
  std::string units = textAttribute (var, "units");
  std::string positive = textAttribute (var, "positive");
  std::vector<float> z = readNC (nc, name);

  float scale = 0.0f;
  if ((units == "Pa") || (units == "hPa"))
    {
      const float k = units == "Pa" ? 1.0f : 100.0f;
      for (auto & x : z)
        x = 44330.77f * (1.0f - std::pow (k * x / 101325.0f, 0.190263f));
      return z;
    }
  else if ((units == "m") || (units == "gpm") || (units == "metre") || (units == "meter"))
    scale = 1.0f;
  else if (units == "km")
    scale = 1000.0f;
  else
    throw std::runtime_error ("Height " + name + ": units " + units + " (expected m, km, Pa or hPa)");

  if (positive == "down")
    scale = -scale;
  for (auto & x : z)
    x = scale * x;
  return z;
}

std::vector<double> readTimes (const netCDF::NcFile & nc, const std::string & name)
{
  netCDF::NcVar var = getVariable (nc, name);
  if (var.getDimCount () != 1)
    throw std::runtime_error ("Variable " + name + " is not a vector");
  std::vector<double> t (var.getDim (0).getSize ());
  if (t.size () > 0)
    var.getVar (t.data ());

  const std::string units = textAttribute (var, "units");
  char unit[32] = "";
  int year = 1970, month = 1, day = 1, hour = 0, minute = 0;
  double second = 0;
  int n = sscanf (units.c_str (), "%31s since %d-%d-%d%*[ T]%d:%d:%lf", unit, &year, &month, &day, &hour, &minute, &second);
  if (n < 4)
    throw std::runtime_error ("Variable " + name + ": units " + units + " are not \"UNIT since DATE\"");

  double factor = 1.0;
  const std::string u = unit;
  if ((u == "minutes") || (u == "minute") || (u == "min"))
    factor = 60.0;
  else if ((u == "hours") || (u == "hour") || (u == "h"))
    factor = 3600.0;
  else if ((u == "days") || (u == "day") || (u == "d"))
    factor = 86400.0;
  else if ((u != "seconds") && (u != "second") && (u != "s"))
    throw std::runtime_error ("Variable " + name + ": unknown time unit " + u);

  struct tm tm;
  memset (&tm, 0, sizeof (tm));
  tm.tm_year = year - 1900; tm.tm_mon = month - 1; tm.tm_mday = day;
  tm.tm_hour = hour; tm.tm_min = minute; tm.tm_sec = 0;
  const double origin = timegm (&tm) + second;

  // Missing times
  double miss = NC_FILL_DOUBLE;
  const auto atts = var.getAtts ();
  auto it = atts.find ("_FillValue");
  if (it != atts.end ())
    it->second.getValues (&miss);
  for (auto & x : t)
    x = x == miss ? NAN : origin + factor * x;
  return t;
}

};


// Value of a field at a position (degrees) : barycentric interpolation in the triangle of the
// grid containing the point ; NaN outside the grid or next to a missing value
std::string stationText (int, float, const std::string &, const OptionsGeoPoints &);

namespace
{
std::string symbolTable (const std::string &, int *);
std::string symbolText (const std::string &, int);
std::string formatText (const OptionsGeoPoints &, float);
}

float fieldAt (const Field * field, float lon, float lat)
{
  const auto & geometry = field->getGeometry ();
  const auto & values = field->getValues ();
  if (values.empty () || (! values[0].allocated ()))
    return NaN;
  const auto & v = values[0];
  const float valmis = field->getMeta ()[0].valmis;
  int it = geometry->getTriangle (lon, lat);
  if (it < 0)
    return NaN;
  int jglo[3], itri[3];
  glm::vec3 X[3];
  geometry->getTriangleNeighbours (it, jglo, itri, X);
  for (int k = 0; k < 3; k++)
    if ((v[jglo[k]] == valmis) || (! std::isfinite (v[jglo[k]])))
      return NaN;
  const glm::vec3 p = lonlat2xyz (deg2rad * lon, deg2rad * lat);
  const glm::vec3 nt = glm::cross (X[1] - X[0], X[2] - X[0]);
  const float n2 = glm::dot (nt, nt);
  if (n2 <= 0.0f)
    return NaN;
  float s = 0.0f, ws = 0.0f;
  for (int k = 0; k < 3; k++)
    {
      const glm::vec3 & B = X[(k+1)%3], & C = X[(k+2)%3];
      const float wk = std::max (0.0f, glm::dot (glm::cross (C - B, p - B), nt) / n2);
      s += wk * v[jglo[k]];
      ws += wk;
    }
  return ws > 0.0f ? s / ws : NaN;
}

void GeoPoints::setup (const OptionsGeoPoints & o, const std::vector<Field *> & fields)
{
  opts = o;

  if (! o.on)
    return;

  netCDF::NcFile nc (opts.path, netCDF::NcFile::read);

  if ((opts.val == "") && (! opts.wind.on) && (! opts.track.on) && (! opts.station.on)
   && (! opts.symbol.on) && (! opts.text.on))
    throw std::runtime_error (std::string ("Missing field value"));
  points = opts.val != "";

  // Coordinates : given, or found from their CF attributes
  lonName = opts.lon;
  latName = opts.lat;
  if (lonName == "")
    lonName = findCoordinate (nc, "longitude", "X", "degrees_east");
  if (latName == "")
    latName = findCoordinate (nc, "latitude", "Y", "degrees_north");
  if ((lonName == "") || (latName == ""))
    throw std::runtime_error ("No longitude or latitude in " + opts.path + " (give lon and lat)");

  std::string channel;
  std::vector<float> lon = readNC (nc, lonName),
                     lat = readNC (nc, latName);
  const size_t n = lon.size ();
  std::vector<float> val = points ? readNC (nc, opts.val, opts.channel, &channel) : std::vector<float> (n, NaN);

  if ((lat.size () != n) || (val.size () != n))
    throw std::runtime_error (std::string ("Size mismatch"));

  // Wind : direction and speed
  std::vector<float> wdir, wspeed;
  if (opts.wind.on)
    {
      wdir = readNC (nc, opts.wind.direction);
      wspeed = readNC (nc, opts.wind.speed);
      if ((wdir.size () != n) || (wspeed.size () != n))
        throw std::runtime_error ("Size mismatch: " + opts.wind.direction + ", " + opts.wind.speed);
      if (opts.wind.knots.on)
        for (auto & x : wspeed)
          x = x * 1.943844f;
    }

  // Heights (Earth radii, exaggerated)
  std::vector<float> hgt;
  if (opts.height.on)
    {
      std::string hName = opts.height.var;
      if (hName == "")
        hName = findCoordinate (nc, "", "Z", "");
      if (hName == "")
        throw std::runtime_error ("No vertical coordinate (axis Z) in " + opts.path + " (give height.var)");
      hgt = readHeights (nc, hName);
      if (hgt.size () != n)
        throw std::runtime_error ("Size mismatch: " + hName);
      for (auto & x : hgt)
        x = opts.height.scale * x / 6371229.0f;
    }

  // Observations with something to draw
  std::vector<bool> present (n);
  for (size_t i = 0; i < n; i++)
    present[i] = (val[i] == val[i]) || (opts.wind.on && (wdir[i] == wdir[i]) && (wspeed[i] == wspeed[i]))
              || opts.station.on || ((! points) && (opts.symbol.on || opts.text.on));

  // Selected observations
  std::vector<bool> keep (n, true);

  if (opts.select.level.on)
    {
      std::string zName = findCoordinate (nc, "", "Z", "");
      if (zName == "")
        throw std::runtime_error ("No vertical coordinate (axis Z) in " + opts.path);
      auto z = readNC (nc, zName);
      if (z.size () != n)
        throw std::runtime_error ("Size mismatch: " + zName);
      const float level = opts.select.level.value;
      const float tol = opts.select.level.tolerance * (level != 0.0f ? std::abs (level) : 1.0f);
      for (size_t i = 0; i < n; i++)
        keep[i] = keep[i] && (std::abs (z[i] - level) <= tol);
    }

  if (opts.select.time.on)
    {
      std::string tName = findCoordinate (nc, "time", "T", "");
      if (tName == "")
        throw std::runtime_error ("No time (standard_name time) in " + opts.path);
      auto t = readTimes (nc, tName);
      if (t.size () != n)
        throw std::runtime_error ("Size mismatch: " + tName);
      const double t0 = OptionDate::tFromDate (opts.select.time.date);
      for (size_t i = 0; i < n; i++)
        keep[i] = keep[i] && (std::abs (t[i] - t0) <= opts.select.time.window);

      // Each station : the observations closest to the date (the levels of a sounding
      // share its time, unless the time of each level is given)
      if (opts.select.time.closest.on)
        {
          netCDF::NcVar svar = nc.getVar ("station");
          if (svar.isNull ())
            throw std::runtime_error ("No variable station in " + opts.path);
          auto station = readStrings (nc, "station");
          std::map<std::string,double> best;
          for (size_t i = 0; i < n; i++)
            if (keep[i] && present[i])
              {
                auto it = best.find (station[i]);
                const double dt = std::abs (t[i] - t0);
                if ((it == best.end ()) || (dt < it->second))
                  best[station[i]] = dt;
              }
          for (size_t i = 0; i < n; i++)
            if (keep[i] && (station[i] != ""))
              {
                auto it = best.find (station[i]);
                keep[i] = (it != best.end ()) && (std::abs (t[i] - t0) == it->second);
              }
        }
    }

  // Quality control : accepted, rejected (drawn grey, or not drawn)
  std::vector<bool> rejected (n, false);
  if (opts.qc.on)
    {
      std::string qcName = opts.qc.var;
      if (qcName == "")
        {
          std::string anc = points ? textAttribute (getVariable (nc, opts.val), "ancillary_variables") : "";
          qcName = anc.substr (0, anc.find (' '));
        }
      if (qcName == "")
        throw std::runtime_error ("No quality variable for " + opts.val + " (give qc.var)");
      if (opts.qc.values.empty ())
        throw std::runtime_error ("No accepted values of " + qcName + " (give qc.values)");
      std::string which;
      auto q = readNC (nc, qcName, opts.channel, &which);
      if (q.size () != n)
        throw std::runtime_error ("Size mismatch: " + qcName);
      for (size_t i = 0; i < n; i++)
        rejected[i] = std::find (opts.qc.values.begin (), opts.qc.values.end (), q[i]) == opts.qc.values.end ();
    }

  // Observation minus model : the field at each observation, checked for its time, its level
  // and its units (warnings), observations too far in time from the field dropped
  ombModel.clear ();
  ombName = "";
  if (opts.omb.on)
    {
      if (! points)
        throw std::runtime_error ("omb.on needs val");
      const int r = opts.omb.field;
      if ((r < 0) || (r >= static_cast<int> (fields.size ())) || (fields[r] == nullptr))
        throw std::runtime_error ("omb.field " + std::to_string (r) + ": no such field");
      const Field * field = fields[r];
      const auto & meta = field->getMeta ()[0];
      // The name of an FA field, "model" otherwise (GRIB short names are not used in the legends)
      ombName = meta.CLNOMA != "" ? meta.CLNOMA : "model";

      ombModel.assign (n, NaN);
#pragma omp parallel for
      for (size_t i = 0; i < n; i++)
        if (keep[i] && std::isfinite (lon[i]) && std::isfinite (lat[i]))
          ombModel[i] = opts.omb.scale * fieldAt (field, lon[i], lat[i]) + opts.omb.offset;

      // Time : validity of the field
      std::string tName = findCoordinate (nc, "time", "T", "");
      if ((opts.omb.window > 0.0f) && (tName != ""))
        {
          auto t = readTimes (nc, tName);
          const double tf = OptionDate::tFromDate (meta.term);
          size_t nfar = 0;
          for (size_t i = 0; i < n; i++)
            if (keep[i] && (std::abs (t[i] - tf) > opts.omb.window))
              {
                keep[i] = false;
                nfar++;
              }
          if (nfar > 0)
            std::cerr << "Warning: omb: " << nfar << " observations more than " << opts.omb.window
                      << " s from the validity of " << ombName << " are not drawn" << std::endl;
        }

      // Level : a field on pressure levels and the level selected
      if (meta.typeOfLevel == "isobaricInhPa")
        {
          if (! opts.select.level.on)
            std::cerr << "Warning: omb: " << ombName << " is at " << meta.level
                      << " hPa, and no level of the observations is selected (select.level)" << std::endl;
          else if (std::abs (opts.select.level.value - 100.0 * meta.level) > 0.01 * 100.0 * meta.level)
            std::cerr << "Warning: omb: " << ombName << " is at " << meta.level
                      << " hPa, the observations at " << opts.select.level.value << std::endl;
        }
      else if (opts.select.level.on)
        std::cerr << "Warning: omb: " << ombName << " is on " << meta.typeOfLevel
                  << " levels, the observations at a level of " << opts.select.level.value << std::endl;

      // Units
      const std::string units = textAttribute (getVariable (nc, opts.val), "units");
      if ((units != "") && (meta.units != "") && (units != meta.units)
       && (opts.omb.scale == 1.0f) && (opts.omb.offset == 0.0f))
        std::cerr << "Warning: omb: " << opts.val << " in " << units << ", " << ombName
                  << " in " << meta.units << " (omb.scale, omb.offset)" << std::endl;

      for (size_t i = 0; i < n; i++)
        val[i] = opts.omb.model.on ? ombModel[i] : val[i] - ombModel[i];
    }

  std::vector<float> rval (n, NaN);
  std::vector<bool> intrack (n, false);
  size_t nrej = 0;
  for (size_t i = 0; i < n; i++)
    {
      if (keep[i] && rejected[i])
        {
          rval[i] = val[i];
          nrej += val[i] == val[i];
        }
      if (opts.track.on)
        intrack[i] = keep[i] && (! rejected[i]) && std::isfinite (lon[i]) && std::isfinite (lat[i])
                  && ((! points) || std::isfinite (val[i])) && (hgt.empty () || std::isfinite (hgt[i]));
      if ((! keep[i]) || rejected[i])
        {
          val[i] = NaN;
          // Rejected winds are not drawn
          if (opts.wind.on)
            wspeed[i] = NaN;
        }
    }

  // Observations that can be picked : those drawn (rejected ones too, when drawn in grey)
  pickObs.clear (); pickLon.clear (); pickLat.clear (); pickHgt.clear (); pickRejected.clear ();
  columns.clear ();
  picked = -1;
  pickPanel = nullptr;
  pickMarker = nullptr;
  for (size_t i = 0; i < n; i++)
    {
      if ((! keep[i]) || (! present[i]) || (! std::isfinite (lon[i])) || (! std::isfinite (lat[i])))
        continue;
      if (rejected[i] && (! (opts.qc.rejected.on && std::isfinite (rval[i]))))
        continue;
      if ((! hgt.empty ()) && (! std::isfinite (hgt[i])))
        continue;
      pickObs.push_back (i);
      pickLon.push_back (lon[i]);
      pickLat.push_back (lat[i]);
      pickHgt.push_back (hgt.empty () ? 0.0f : hgt[i]);
      pickRejected.push_back (rejected[i]);
    }

  // Name of the values : long name, units, channel, level
  if (points)
  {
    netCDF::NcVar var = getVariable (nc, opts.val);
    std::string name = textAttribute (var, "long_name");
    if (name == "")
      name = textAttribute (var, "standard_name");
    if (name == "")
      name = opts.val;
    std::string units = textAttribute (var, "units");
    if (opts.omb.on)
      name += opts.omb.model.on ? ", " + ombName + " at the observations" : " - " + ombName;
    if ((units != "") && (units != "1"))
      name += " (" + units + ")";
    if (channel != "")
      name += ", " + channel;
    if (opts.select.level.on)
      {
        char tmp[64];
        snprintf (tmp, sizeof (tmp), ", z = %g", opts.select.level.value);
        name += tmp;
      }
    title = name;
  }

  OptionsPoints po = opts.points;
  if (opts.omb.on && (! opts.omb.model.on) && opts.omb.symmetric.on
   && Palette::isDefaultMin (po.palette.min) && Palette::isDefaultMax (po.palette.max))
    {
      float m = 0.0f;
      for (size_t i = 0; i < n; i++)
        if (std::isfinite (val[i]))
          m = std::max (m, std::abs (val[i]));
      if (m > 0.0f)
        {
          po.palette.min = -m;
          po.palette.max = +m;
        }
    }
  Points::setup (po, lon, lat, val, hgt);

  if (opts.qc.on && opts.qc.rejected.on && (nrej > 0))
    {
      OptionsPoints po = opts.points;
      po.palette.name = "none";
      po.color = opts.qc.rejected.color;
      po.size.variable.on = false;
      rejectedPoints = std::make_shared<RejectedPoints> ();
      rejectedPoints->setup (po, lon, lat, rval, hgt);
    }
  else
    {
      rejectedPoints = nullptr;
    }

  // Tracks : observations of each track (track.by), ordered by track.order (the file order
  // when equal, or without this variable), joined when closer than track.gap
  if (opts.track.on)
    {
      if (getVariable (nc, opts.track.by).isNull ())
        throw std::runtime_error ("No variable " + opts.track.by + " (track.by) in " + opts.path);
      auto by = readStrings (nc, opts.track.by);
      std::vector<double> order (n, 0.0);
      if ((opts.track.order != "") && (! nc.getVar (opts.track.order).isNull ()))
        {
          if (textAttribute (nc.getVar (opts.track.order), "standard_name") == "time")
            order = readTimes (nc, opts.track.order);
          else
            {
              auto o = readNC (nc, opts.track.order);
              order.assign (o.begin (), o.end ());
            }
        }
      std::map<std::string,std::vector<int>> track;
      for (size_t i = 0; i < n; i++)
        if (intrack[i])
          track[by[i]].push_back (i);
      std::vector<float> seg;
      for (auto & t : track)
        {
          auto & ind = t.second;
          std::stable_sort (ind.begin (), ind.end (), [&order] (int a, int b)
            { return (order[a] == order[a]) && (order[b] == order[b]) && (order[a] < order[b]); });
          for (size_t k = 0; k + 1 < ind.size (); k++)
            {
              const int a = ind[k], b = ind[k+1];
              if ((opts.track.gap > 0.0f) && (! (std::abs (order[b] - order[a]) <= opts.track.gap)))
                continue;
              for (int j : {a, b})
                {
                  seg.push_back (deg2rad * lon[j]);
                  seg.push_back (deg2rad * lat[j]);
                  seg.push_back (hgt.empty () ? 0.0f : hgt[j]);
                  seg.push_back (points ? val[j] : 0.0f);
                }
            }
        }
      tracks.setup (opts, seg);
      if ((! points) && (! opts.wind.on))
        title = "tracks (" + opts.track.by + ")";
    }

  // Symbols and texts at the observations drawn
  if (opts.symbol.on || opts.text.on)
    {
      std::vector<std::string> sym (n), txt (n);

      if (opts.symbol.on)
        {
          int code = -1;
          const std::string table = symbolTable (opts.symbol.name, &code);
          std::vector<float> x;
          if (opts.symbol.var != "")
            {
              if (code >= 0)
                throw std::runtime_error ("symbol.var needs a table in symbol.name (" + table + "), not a symbol");
              x = readNC (nc, opts.symbol.var);
              if (x.size () != n)
                throw std::runtime_error ("Size mismatch: " + opts.symbol.var);
            }
          else if (code < 0)
            throw std::runtime_error ("symbol.name " + opts.symbol.name + " needs a code (" + table + "_N) or symbol.var");
          else if (symbolText (table, code) == "")
            throw std::runtime_error ("No symbol " + opts.symbol.name);
          for (size_t i = 0; i < n; i++)
            if (x.empty ())
              sym[i] = symbolText (table, code);
            else if (std::isfinite (x[i]))
              sym[i] = symbolText (table, static_cast<int> (std::round (x[i])));
        }

      if (opts.text.on)
        {
          if (opts.text.var != "")
            {
              const auto type = getVariable (nc, opts.text.var).getType ();
              if ((type == netCDF::ncString) || (type == netCDF::ncChar))
                txt = readStrings (nc, opts.text.var);
              else
                {
                  auto x = readNC (nc, opts.text.var);
                  txt.resize (x.size ());
                  for (size_t i = 0; i < x.size (); i++)
                    txt[i] = formatText (opts, x[i]);
                }
              if (txt.size () != n)
                throw std::runtime_error ("Size mismatch: " + opts.text.var);
            }
          else if (! opts.text.list.empty ())
            {
              if ((opts.text.list.size () != 1) && (opts.text.list.size () != n))
                throw std::runtime_error ("text.list has " + std::to_string (opts.text.list.size ()) + " texts for "
                                          + std::to_string (n) + " observations");
              for (size_t i = 0; i < n; i++)
                txt[i] = opts.text.list[opts.text.list.size () == 1 ? 0 : i];
            }
          else if (points)
            {
              for (size_t i = 0; i < n; i++)
                txt[i] = formatText (opts, val[i]);
            }
          else
            throw std::runtime_error ("text.on needs text.var, text.list or val");
        }

      std::vector<float> llon, llat, lhgt;
      std::vector<std::string> lsym, ltxt;
      for (size_t i = 0; i < n; i++)
        {
          if ((! keep[i]) || rejected[i] || (! std::isfinite (lon[i])) || (! std::isfinite (lat[i])))
            continue;
          if ((points && (! std::isfinite (val[i]))) || ((! hgt.empty ()) && (! std::isfinite (hgt[i]))))
            continue;
          if ((sym[i] == "") && (txt[i] == ""))
            continue;
          llon.push_back (lon[i]);
          llat.push_back (lat[i]);
          if (! hgt.empty ())
            lhgt.push_back (hgt[i]);
          lsym.push_back (sym[i]);
          ltxt.push_back (txt[i]);
        }
      labels.setup (opts, llon, llat, lhgt, lsym, ltxt);

      if (title == "")
        title = opts.symbol.on ? "symbols (" + opts.symbol.name + ")" : "texts";
    }

  // Station plots : the values written around each station, the cloud cover
  if (opts.station.on)
    {
      std::vector<std::vector<std::string>> text (GeoStations::NELEMENTS, std::vector<std::string> (n));
      const std::string var[GeoStations::NELEMENTS] =
        {opts.station.temperature.var, opts.station.dewpoint.var, opts.station.weather.var,
         opts.station.pressure.var, opts.station.tendency.var, opts.station.visibility.var,
         opts.station.weather.symbols.on ? opts.station.tendency.characteristic.var : std::string ()};
      for (int e = 0; e < GeoStations::NELEMENTS; e++)
        {
          if (var[e] == "")
            continue;
          netCDF::NcVar v = nc.getVar (var[e]);
          if (v.isNull ())
            {
              std::cerr << "Warning: station: no variable " << var[e] << " in " << opts.path << std::endl;
              continue;
            }
          auto x = readNC (nc, var[e]);
          const std::string units = textAttribute (v, "units");
          for (size_t i = 0; i < n; i++)
            text[e][i] = stationText (e, x[i], units, opts);
        }
      std::vector<float> octas (n, -1.0f);
      if (opts.station.cloud.var != "")
        {
          netCDF::NcVar v = nc.getVar (opts.station.cloud.var);
          if (v.isNull ())
            std::cerr << "Warning: station: no variable " << opts.station.cloud.var << " in " << opts.path << std::endl;
          else
            {
              auto x = readNC (nc, opts.station.cloud.var);
              std::string units = textAttribute (v, "units");
              std::transform (units.begin (), units.end (), units.begin (), ::tolower);
              const bool okta = (units.find ("okta") != std::string::npos) || (units.find ("octa") != std::string::npos);
              for (size_t i = 0; i < n; i++)
                if (std::isfinite (x[i]))
                  {
                    // Percent (BUFR 0 20 010) : 113 when the sky is obscured
                    float o = okta ? std::round (x[i]) : (x[i] > 100.0f ? 9.0f : std::round (8.0f * x[i] / 100.0f));
                    octas[i] = std::max (0.0f, std::min (9.0f, o));
                  }
            }
        }
      std::vector<char> candidate (n);
      for (size_t i = 0; i < n; i++)
        candidate[i] = keep[i] && std::isfinite (lon[i]) && std::isfinite (lat[i]);
      stations.setup (opts, lon, lat, candidate, text, octas);
      if (! points)
        {
          title = "station plots";
          if (opts.select.level.on)
            {
              char tmp[64];
              snprintf (tmp, sizeof (tmp), ", z = %g", opts.select.level.value);
              title += tmp;
            }
        }
    }

  if (opts.wind.on)
    {
      if (opts.station.on)
        {
          // Station plots : the barbs above the ground, as the circles and the values
          OptionsGeoPoints ow = opts;
          ow.points.scale = opts.points.scale * 1.002f;
          winds.setup (ow, lon, lat, wdir, wspeed, hgt);
          winds.setMask (&stations.getKept ());
        }
      else
        {
          winds.setup (opts, lon, lat, wdir, wspeed, hgt);
        }
      if ((! points) && (! opts.station.on))
        {
          char tmp[64];
          snprintf (tmp, sizeof (tmp), " (%s)", opts.wind.knots.on ? "kt" : "m/s");
          title = "wind" + std::string (tmp);
          if (opts.select.level.on)
            {
              snprintf (tmp, sizeof (tmp), ", z = %g", opts.select.level.value);
              title += tmp;
            }
        }
    }
}

// Station plots

namespace
{

// Present weather as a WMO symbol of the weather symbol font (fonts/wx-symbols, made from
// MetPy's wx_symbols.ttf ; code points as in MetPy's metpy.plots.wx_symbols, BSD-3-Clause,
// Copyright (c) 2016,2017,2019 MetPy Developers) : code table 4677 (0 to 99) and 4680
// (automatic stations, 100 to 199) ; empty when there is no symbol
std::string weatherSymbol (int ww)
{
  char32_t cp = 0;
  if ((ww >= 4) && (ww <= 92))
    cp = 0xE9A2 + (ww - 4) + (ww >= 8 ? 2 : 0);   // 7 has two variants
  else if ((ww >= 93) && (ww <= 99))
    {
      static const char32_t last[7] = {0xE9FD, 0xEA00, 0xEA03, 0xEA06, 0xEA07, 0xEA0A, 0xEA0B};
      cp = last[ww - 93];
    }
  else if ((ww >= 100) && (ww <= 199))
    {
      // Offsets from 0xE94F, -1 : no symbol
      static const signed char automatic[100] =
      {
        -1, -1, -1, -2,  0,  1, -1, -1, -1, -1,   2,  3,  4, -1, -1, -1, -1, -1,  5, -1, // 100-119
         6,  7,  8,  9, 10, 11, 12, 13, 14, 15,  16, 17, 18, 19, 20, 21, -1, -1, -1, -1, // 120-139
        22, 23, 24, 25, 26, 27, 28, 29, 30, -1,  31, 32, 33, 34, 35, 36, 37, 38, 39, -1, // 140-159
        40, 41, 42, 43, 44, 45, 46, 47, 48, -1,  49, 50, 51, 52, 53, 54, 55, 56, 57, -1, // 160-179
        58, 59, 60, 61, 62, 63, 64, 65, -1, 66,  67, 68, 69, 72, 73, 74, 77, -1, -1, 78, // 180-199
      };
      const int o = automatic[ww - 100];
      if (o == -2)
        cp = 0xEA0C;
      else if (o >= 0)
        cp = 0xE94F + o;
    }
  return cp ? utf8::encode (std::u32string (1, cp)) : std::string ();
}

// Characteristic of the pressure tendency (code table 0200, 0 10 063 : 0 to 8)
std::string tendencySymbol (int a)
{
  if ((a < 0) || (a > 8))
    return "";
  return utf8::encode (std::u32string (1, static_cast<char32_t> (0xE900 + a)));
}

// Present weather (WMO code table 4677 for manned stations, 0 20 003 values 0 to 99 ; 4680 for
// automatic stations, values 100 to 199), written as in METAR reports ; empty when nothing
// significant
std::string weatherCode (int ww)
{
  static const char * manned[100] =
  {
    "", "", "", "", "FU", "HZ", "DU", "SA", "PO", "SS",                                // 00-09
    "BR", "MIFG", "MIFG", "LTG", "VIRGA", "VCSH", "VCSH", "TS", "SQ", "FC",          // 10-19
    "REDZ", "RERA", "RESN", "RERASN", "REFZRA", "RESHRA", "RESHSN", "REGR", "REFG", "RETS", // 20-29
    "SS", "SS", "SS", "+SS", "+SS", "+SS", "DRSN", "DRSN", "BLSN", "+BLSN",          // 30-39
    "VCFG", "BCFG", "FG", "FG", "FG", "FG", "FG", "FG", "FZFG", "FZFG",              // 40-49
    "-DZ", "-DZ", "DZ", "DZ", "+DZ", "+DZ", "-FZDZ", "FZDZ", "-RADZ", "RADZ",        // 50-59
    "-RA", "-RA", "RA", "RA", "+RA", "+RA", "-FZRA", "FZRA", "-RASN", "RASN",        // 60-69
    "-SN", "-SN", "SN", "SN", "+SN", "+SN", "IC", "SG", "SN", "PL",                  // 70-79
    "-SHRA", "SHRA", "+SHRA", "-SHRASN", "SHRASN", "-SHSN", "SHSN", "-SHGS", "SHGS", "-SHGR", // 80-89
    "SHGR", "-RA", "RA", "-SN", "SN", "TSRA", "TSGR", "+TSRA", "TSSA", "+TSGR",      // 90-99
  };
  if ((ww >= 0) && (ww < 100))
    return manned[ww];
  // Automatic stations : the main values
  static const std::map<int,std::string> automatic =
  {
    {104, "HZ"}, {105, "HZ"}, {110, "BR"}, {112, "LTG"}, {118, "SQ"}, {120, "FG"},
    {121, "UP"}, {122, "DZ"}, {123, "RA"}, {124, "SN"}, {125, "FZRA"}, {126, "TS"},
    {130, "FG"}, {131, "FG"}, {132, "FG"}, {133, "FG"}, {134, "FG"}, {135, "FZFG"},
    {140, "UP"}, {141, "-UP"}, {142, "+UP"}, {143, "-RA"}, {144, "+RA"}, {145, "-SN"}, {146, "+SN"},
    {150, "DZ"}, {151, "-DZ"}, {152, "DZ"}, {153, "+DZ"}, {154, "-FZDZ"}, {155, "FZDZ"}, {156, "+FZDZ"},
    {157, "-RADZ"}, {158, "+RADZ"},
    {160, "RA"}, {161, "-RA"}, {162, "RA"}, {163, "+RA"}, {164, "-FZRA"}, {165, "FZRA"}, {166, "+FZRA"},
    {167, "-RASN"}, {168, "+RASN"},
    {170, "SN"}, {171, "-SN"}, {172, "SN"}, {173, "+SN"}, {174, "-PL"}, {175, "PL"}, {176, "+PL"},
    {177, "SG"}, {178, "IC"},
    {180, "SH"}, {181, "-SHRA"}, {182, "SHRA"}, {183, "+SHRA"}, {184, "+SHRA"}, {185, "-SHSN"},
    {186, "SHSN"}, {187, "+SHSN"}, {189, "GR"},
    {190, "TS"}, {191, "TS"}, {192, "TS"}, {193, "TSGR"}, {194, "+TS"}, {195, "+TSGR"},
  };
  auto it = automatic.find (ww);
  return it == automatic.end () ? "" : it->second;
}

}

namespace
{

// Tables of the symbols of points (symbol.name) : their names, as in Magics
const char * const symbolTables[] = {"ww", "CL", "CM", "CH", "N", "a"};

// Table of a symbol, and its code (-1 for a table alone)
std::string symbolTable (const std::string & name, int * code)
{
  const size_t i = name.find ('_');
  const std::string table = name.substr (0, i);
  *code = -1;
  bool ok = false;
  for (const auto t : symbolTables)
    ok = ok || (table == t);
  if (ok && (i != std::string::npos))
    {
      const std::string digits = name.substr (i + 1);
      ok = (digits != "") && (digits.size () <= 3) && (digits.find_first_not_of ("0123456789") == std::string::npos);
      if (ok)
        *code = std::stoi (digits);
    }
  if (! ok)
    throw std::runtime_error ("Unknown symbol " + name + " (ww_61, CL_1, CM_1, CH_1, N_4, a_2 ; or a table : ww, CL, CM, CH, N, a)");
  return table;
}

// The character of a symbol ; empty when the table has no symbol for this code
std::string symbolText (const std::string & table, int code)
{
  if (table == "ww")
    return weatherSymbol (code);
  if (table == "a")
    return tendencySymbol (code);
  char32_t cp = 0;
  if (table == "N")
    {
      // Octas ; 9 : sky obscured
      if ((code >= 0) && (code <= 9))
        cp = 0xE90A + code;
    }
  else if ((code >= 1) && (code <= 9))
    {
      if (table == "CL")
        cp = 0xE933 + (code - 1) + (code >= 8 ? 1 : 0);   // 7 has two variants
      else if (table == "CM")
        cp = 0xE93D + (code - 1);
      else if (table == "CH")
        cp = 0xE946 + (code - 1);
    }
  return cp ? utf8::encode (std::u32string (1, cp)) : std::string ();
}

// A number written at an observation ; empty when missing
std::string formatText (const OptionsGeoPoints & opts, float x)
{
  if (! std::isfinite (x))
    return "";
  x = x * opts.text.scale + opts.text.offset;
  // The format has one floating point conversion (OptionNumberFormat)
  const int len = snprintf (nullptr, 0, opts.text.format->c_str (), x);
  std::vector<char> tmp (len + 1);
  snprintf (tmp.data (), tmp.size (), opts.text.format->c_str (), x);
  std::string str = tmp.data ();
  // Negative value rounded to zero : no sign
  if ((str.size () > 1) && (str[0] == '-') && (str.find_first_of ("123456789") == std::string::npos))
    str = str.substr (1);
  return str;
}

// More labels than this in the window cannot be read
const size_t maxLabels = 20000;

}

void GeoLabels::setup (const OptionsGeoPoints & o, const std::vector<float> & lon, const std::vector<float> & lat,
                       const std::vector<float> & hgt_, const std::vector<std::string> & symbol_,
                       const std::vector<std::string> & text_)
{
  opts = o;
  hgt = hgt_;
  symbol = symbol_;
  text = text_;
  xyz.resize (lon.size ());
  for (size_t i = 0; i < lon.size (); i++)
    xyz[i] = lonlat2xyz (deg2rad * lon[i], deg2rad * lat[i]);
  chosen.done = false;
  warned = false;
  labels.clear ();
  ready = true;
}

float GeoLabels::getRadius (const View & view) const
{
  if (opts.symbol.on)
    return 0.5f * opts.symbol.font.bitmap.scale * view.getHeight ();
  if (opts.val == "")
    return 0.0f;
  if (opts.points.size.km > 0.0f)
    return 0.5f * opts.points.size.km / (6371.229f * view.pixelToDistAtNadir (1));
  return 5.0f * opts.points.size.value;
}

void GeoLabels::choose (const View & view) const
{
  if (chosen.done && (view.getMVP () == chosen.MVP) && (view.getWidth () == chosen.width) && (view.getHeight () == chosen.height))
    return;

  const float width = view.getWidth (), height = std::max (view.getHeight (), 1);
  const float radius = getRadius (view);
  const bool plane = view.isPlane ();

  // A label may be seen when its observation is just outside of the window
  const float margin = 4.0f * std::max (opts.symbol.font.bitmap.scale, opts.text.font.bitmap.scale) * height;
  std::vector<int> index;
  for (size_t i = 0; i < xyz.size (); i++)
    {
      if (! view.isOnVisibleSide (xyz[i]))
        continue;
      float x, y;
      view.getScreenCoordsFromXYZ (&x, &y, xyz[i]);
      if ((x > -margin) && (y > -margin) && (x < width + margin) && (y < height + margin))
        index.push_back (i);
    }

  if (index.size () > maxLabels)
    {
      if (! warned)
        std::cerr << "Warning: " << index.size () << " symbols or texts in the window; the first "
                  << maxLabels << " are drawn" << std::endl;
      warned = true;
      index.resize (maxLabels);
    }

  const bool same = chosen.done && (index == chosen.index) && (radius == chosen.radius)
                 && (view.getHeight () == chosen.height) && (plane == chosen.plane);

  chosen.done = true;
  chosen.MVP = view.getMVP ();
  chosen.width = view.getWidth ();
  chosen.height = view.getHeight ();
  chosen.radius = radius;
  chosen.plane = plane;
  chosen.index = index;

  if (same)
    return;

  labels.clear ();

  auto position = [&] (int i)
  {
    return xyz[i] * (((! plane) && (! hgt.empty ())) ? 1.0f + hgt[i] : 1.0f);
  };

  // Symbols : one string object for each kind, its ink centred on the observation
  if (opts.symbol.on)
    {
      const OptionsFont & f = opts.symbol.font;
      const float s = f.bitmap.scale;
      FontPtr font = getGlGribFontPtr (f);
      std::map<std::string,std::vector<int>> kind;
      for (int i : index)
        if (symbol[i] != "")
          kind[symbol[i]].push_back (i);
      for (const auto & k : kind)
        {
          std::vector<float> X, Y, Z, A (k.second.size (), 0.0f);
          for (int i : k.second)
            {
              const glm::vec3 p = position (i);
              X.push_back (p.x); Y.push_back (p.y); Z.push_back (p.z);
            }
          const Font::glyph_t & g = font->getGlyph (utf8::decode (k.first)[0]);
          const float cx = s * (0.5f * g.advance - g.bx - 0.5f * g.w);
          const float cy = s * (0.5f * (1.0f - font->getPosAbove () + font->getPosBelow ()) - g.by - 0.5f * g.h);
          auto l = std::make_shared<String3D<0,0>> ();
          l->setup (font, std::vector<std::string> (k.second.size (), k.first), X, Y, Z, A, s, StringTypes::C, cx, cy);
          l->setForegroundColor (f.color.foreground);
          l->setBackgroundColor (f.color.background);
          l->setHalo (f.halo.width);
          l->setScale (opts.points.scale);
          labels.push_back (l);
        }
    }

  if (opts.text.on)
    {
      const OptionsFont & f = opts.text.font;
      std::vector<std::string> T;
      std::vector<float> X, Y, Z;
      for (int i : index)
        if (text[i] != "")
          {
            const glm::vec3 p = position (i);
            X.push_back (p.x); Y.push_back (p.y); Z.push_back (p.z);
            T.push_back (text[i]);
          }
      if (! T.empty ())
        {
          // Beside the point or the symbol, 2 pixels away
          const float d = (radius + 2.0f) / height;
          float dx = 0.0f, dy = 0.0f;
          StringTypes::align_t align = StringTypes::C;
          if (opts.text.position == "right")
            { dx = +d; align = StringTypes::W; }
          else if (opts.text.position == "left")
            { dx = -d; align = StringTypes::E; }
          else if (opts.text.position == "top")
            { dy = +d; align = StringTypes::S; }
          else if (opts.text.position == "bottom")
            { dy = -d; align = StringTypes::N; }
          auto l = std::make_shared<String3D<0,0>> ();
          l->setup (getGlGribFontPtr (f), T, X, Y, Z, std::vector<float> (T.size (), 0.0f), f.bitmap.scale, align, dx, dy);
          l->setForegroundColor (f.color.foreground);
          l->setBackgroundColor (f.color.background);
          l->setHalo (f.halo.width);
          l->setCollision (opts.text.collision.on);
          l->setScale (opts.points.scale);
          labels.push_back (l);
        }
    }
}

void GeoLabels::render (const View & view) const
{
  choose (view);

  // As the grid values (GridValues::render) : always in front on the globe, the far side being
  // already left out ; on the maps, a label drawn by two passes is kept once, and the labels
  // are closer than the points, which the shaders put at the same depth
  GLint func;
  GLdouble range[2];
  glGetIntegerv (GL_DEPTH_FUNC, &func);
  glGetDoublev (GL_DEPTH_RANGE, range);
  if (view.isPlane ())
    {
      glDepthFunc (GL_LESS);
      glDepthRange (range[0], 0.5 * (range[0] + range[1]));
    }
  else
    {
      glDepthFunc (GL_ALWAYS);
    }

  for (const auto & l : labels)
    l->render (view, OptionsLight ());

  glDepthFunc (func);
  glDepthRange (range[0], range[1]);
}

// The text of an element of a station plot
std::string stationText (int e, float x, const std::string & units, const OptionsGeoPoints & opts)
{
  const bool coded = opts.station.pressure.coded.on;
  if (! std::isfinite (x))
    return "";
  char tmp[32];
  switch (e)
    {
      case GeoStations::TEMPERATURE: case GeoStations::DEWPOINT:
        {
          // Celsius, rounded
          float c = ((units == "K") || (units == "kelvin")) ? x - 273.15f : x;
          snprintf (tmp, sizeof (tmp), "%.0f", c);
          if (std::string (tmp) == "-0")
            return "0";
          return tmp;
        }
      case GeoStations::WEATHER:
        if (opts.station.weather.symbols.on)
          return weatherSymbol (static_cast<int> (std::round (x)));
        return weatherCode (static_cast<int> (std::round (x)));
      case GeoStations::CHARACTERISTIC:
        return tendencySymbol (static_cast<int> (std::round (x)));
      case GeoStations::PRESSURE:
        {
          // Tenths of hPa ; the last three digits when coded
          float hpa = units == "Pa" ? x / 100.0f : x;
          int t = static_cast<int> (std::round (10.0f * hpa));
          if (coded)
            snprintf (tmp, sizeof (tmp), "%03d", t % 1000);
          else
            snprintf (tmp, sizeof (tmp), "%.1f", t / 10.0f);
          return tmp;
        }
      case GeoStations::TENDENCY:
        {
          // Tenths of hPa, signed
          float hpa = units == "Pa" ? x / 100.0f : x;
          int t = static_cast<int> (std::round (10.0f * hpa));
          snprintf (tmp, sizeof (tmp), "%c%02d", t < 0 ? '-' : '+', std::abs (t));
          return tmp;
        }
      case GeoStations::VISIBILITY:
        {
          // Kilometres : one decimal below 5 km
          float km = units == "km" ? x : x / 1000.0f;
          snprintf (tmp, sizeof (tmp), km < 5.0f ? "%.1f" : "%.0f", km);
          return tmp;
        }
    }
  return "";
}

void GeoStations::setup (const OptionsGeoPoints & o, const std::vector<float> & lon_, const std::vector<float> & lat_,
                         const std::vector<char> & candidate_, const std::vector<std::vector<std::string>> & text_,
                         const std::vector<float> & octas_)
{
  opts = o;
  lon = lon_;
  lat = lat_;
  candidate = candidate_;
  text = text_;
  octas = octas_;
  kept.assign (lon.size (), 0);
  thinWidth = -1;
  nkept = 0;
  ready = true;
}

// Stations drawn : in the window, on the visible side of the Earth, and not too close to the
// stations drawn before them (in the order of the file) : a station plot is about twice as
// wide as it is high, so that two stations are too close when they are less than station.thin
// pixels apart horizontally and less than half of it vertically
const std::vector<char> & GeoStations::thin (const View & view) const
{
  if ((view.getMVP () == thinMVP) && (view.getWidth () == thinWidth) && (view.getHeight () == thinHeight))
    return kept;
  thinMVP = view.getMVP ();
  thinWidth = view.getWidth ();
  thinHeight = view.getHeight ();

  const float d = std::max (opts.station.thin, 1.0f);
  const int width = view.getWidth (), height = view.getHeight ();
  std::map<std::pair<int,int>,std::vector<glm::vec2>> grid;

  kept.assign (lon.size (), 0);
  std::vector<float> st;
  std::vector<float> X[NELEMENTS], Y[NELEMENTS], Z[NELEMENTS], A[NELEMENTS];
  std::vector<std::string> T[NELEMENTS];

  for (size_t i = 0; i < lon.size (); i++)
    {
      if (! candidate[i])
        continue;
      const glm::vec3 xyz = lonlat2xyz (deg2rad * lon[i], deg2rad * lat[i]);
      if (! view.isOnVisibleSide (xyz))
        continue;
      float x, y;
      view.getScreenCoordsFromXYZ (&x, &y, xyz);
      if ((x < 0) || (y < 0) || (x > width) || (y > height))
        continue;
      const int cx = static_cast<int> (std::floor (x / d)), cy = static_cast<int> (std::floor (y / d));
      bool close = false;
      for (int jx = cx - 1; (jx <= cx + 1) && (! close); jx++)
      for (int jy = cy - 1; (jy <= cy + 1) && (! close); jy++)
        {
          auto it = grid.find (std::make_pair (jx, jy));
          if (it != grid.end ())
            for (const auto & p : it->second)
              if ((std::abs (p.x - x) < d) && (std::abs (p.y - y) < 0.5f * d))
                close = true;
        }
      if (close)
        continue;
      grid[std::make_pair (cx, cy)].push_back (glm::vec2 (x, y));
      kept[i] = 1;

      st.push_back (deg2rad * lon[i]);
      st.push_back (deg2rad * lat[i]);
      st.push_back (octas[i]);

      // Labels above the circle (as the coastlines)
      const float s = opts.points.scale * 1.002f;
      for (int e = 0; e < NELEMENTS; e++)
        if (text[e][i] != "")
          {
            X[e].push_back (s * xyz.x);
            Y[e].push_back (s * xyz.y);
            Z[e].push_back (s * xyz.z);
            A[e].push_back (0.0f);
            T[e].push_back (text[e][i]);
          }
    }

  nkept = st.size () / 3;
  if (nkept > 0)
    buffer = OpenGLBufferPtr<float> (st);
  VAID.clear ();

  // Places of the elements (window height units) : left and right of the circle
  const float h = static_cast<float> (std::max (height, 1));
  const float r = (opts.station.radius + opts.station.width + 2.0f) / h;
  const float line = opts.station.font.bitmap.scale;
  struct { float dx, dy; StringTypes::align_t align; OptionColor color; } place[NELEMENTS] =
  {
    {-r, +0.5f * line, StringTypes::SE, opts.station.temperature.color},
    {-r, -0.5f * line, StringTypes::NE, opts.station.dewpoint.color},
    {-r,         0.0f, StringTypes::E,  opts.station.weather.color},
    {+r, +0.5f * line, StringTypes::SW, opts.station.pressure.color},
    {+r,         0.0f, StringTypes::W,  opts.station.tendency.color},
    {+r, -0.5f * line, StringTypes::NW, opts.station.visibility.color},
    {+r,         0.0f, StringTypes::W,  opts.station.tendency.color},
  };

  FontPtr font = getGlGribFontPtr (opts.station.font);
  // The characteristic of the tendency : right of the tendency (three characters)
  place[CHARACTERISTIC].dx = r + (3.0f * font->getAspect () + 0.2f) * line;
  const bool symbols = opts.station.weather.symbols.on;
  FontPtr wfont = symbols ? getGlGribFontPtr (opts.station.weather.font) : font;
  labels.clear ();
  for (int e = 0; e < NELEMENTS; e++)
    {
      if (T[e].empty ())
        continue;
      // Weather symbols : their own font
      const bool sym = symbols && ((e == WEATHER) || (e == CHARACTERISTIC));
      const OptionsFont & f = sym ? opts.station.weather.font : opts.station.font;
      auto l = std::make_shared<String3D<0,0>> ();
      l->setup (sym ? wfont : font, T[e], X[e], Y[e], Z[e], A[e], f.bitmap.scale,
                place[e].align, place[e].dx, place[e].dy);
      l->setForegroundColor (place[e].color);
      l->setBackgroundColor (f.color.background);
      l->setHalo (f.halo.width);
      labels.push_back (l);
    }

  return kept;
}

void GeoStations::setupVertexAttributes () const
{
  Program * program = Program::load ("STATION");
  buffer->bind (GL_ARRAY_BUFFER);
  auto attr = program->getAttributeLocation ("aStation");
  glEnableVertexAttribArray (attr);
  glVertexAttribPointer (attr, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (attr, 1);
  elements.bind ();
}

void GeoStations::render (const View & view, const OptionsLight & light) const
{
  thin (view);

  if ((nkept > 0) && (opts.station.cloud.var != ""))
    {
      Program * program = Program::load ("STATION");
      program->use ();
      view.setMVP (program);
      program->set ("scale0", opts.points.scale);
      program->set ("radius", opts.station.radius);
      program->set ("width", opts.station.width);
      program->set ("pixel", 2.0f / std::max (view.getHeight (), 1));
      program->set ("ratio", view.getRatio ());
      program->set ("color0", opts.station.color);
      program->set (light);
      VAID.bind ();
      elements.drawInstanced (GL_TRIANGLES, nkept);
      VAID.unbind ();
      view.delMVP (program);
    }

  for (const auto & l : labels)
    l->render (view, OptionsLight ());
}

// Tracks

void GeoTracks::setup (const OptionsGeoPoints & o, const std::vector<float> & seg)
{
  opts = o;
  nseg = seg.size () / 8;
  buffer = OpenGLBufferPtr<float> ();
  VAID.clear ();
  if (nseg > 0)
    buffer = OpenGLBufferPtr<float> (seg);
}

void GeoTracks::setupVertexAttributes () const
{
  Program * program = Program::load ("TRACK");
  buffer->bind (GL_ARRAY_BUFFER);
  auto a0 = program->getAttributeLocation ("aP0");
  auto a1 = program->getAttributeLocation ("aP1");
  glEnableVertexAttribArray (a0);
  glVertexAttribPointer (a0, 4, GL_FLOAT, GL_FALSE, 8 * sizeof (float), nullptr);
  glVertexAttribDivisor (a0, 1);
  glEnableVertexAttribArray (a1);
  glVertexAttribPointer (a1, 4, GL_FLOAT, GL_FALSE, 8 * sizeof (float), reinterpret_cast<const void *> (4 * sizeof (float)));
  glVertexAttribDivisor (a1, 1);
  elements.bind ();
}

void GeoTracks::render (const View & view, const OptionsLight & light, const Palette & palette, bool lcolor0) const
{
  if (nseg == 0)
    return;

  Program * program = Program::load ("TRACK");
  program->use ();

  view.setMVP (program);

  program->set ("scale0", opts.points.scale);
  program->set ("width", opts.track.width);
  program->set ("pixel", 2.0f / std::max (view.getHeight (), 1));
  program->set ("ratio", view.getRatio ());
  program->set ("lcolor0", lcolor0);
  program->set ("color0", opts.track.color);
  program->set (light);
  program->set ("palmin", palette.getMin ());
  program->set ("palmax", palette.getMax ());
  if (! lcolor0)
    palette.set (program);

  VAID.bind ();
  elements.drawInstanced (GL_TRIANGLES, nseg);
  VAID.unbind ();

  view.delMVP (program);
}

// Winds

void GeoWinds::setup (const OptionsGeoPoints & o, const std::vector<float> & lon_, const std::vector<float> & lat_,
                      const std::vector<float> & dir, const std::vector<float> & speed,
                      const std::vector<float> & hgt)
{
  opts = o;
  lon.clear (); lat.clear (); n.clear (); d.clear (); h.clear (); idx.clear ();
  nmax = 0.0f;
  for (size_t i = 0; i < lon_.size (); i++)
    if (std::isfinite (lon_[i]) && std::isfinite (lat_[i]) && std::isfinite (dir[i]) && std::isfinite (speed[i]))
      {
        idx.push_back (i);
        lon.push_back (lon_[i]);
        lat.push_back (lat_[i]);
        h.push_back (hgt.empty () ? 0.0f : hgt[i]);
        n.push_back (speed[i]);
        // Meteorological direction (where the wind comes from, clockwise from north) : the
        // direction where the wind goes, counterclockwise from east
        float a = 270.0f - dir[i];
        a = a - 360.0f * std::floor (a / 360.0f);
        d.push_back (a);
        nmax = std::max (nmax, speed[i]);
      }
  nkept = 0;
  thinWidth = -1;
  ready = true;
}

// Thinning : one wind per cell of thin x thin pixels, the first in the file
void GeoWinds::thin (const View & view) const
{
  const float thin = opts.wind.thin;
  const int width = view.getWidth (), height = view.getHeight ();
  std::vector<float> ll, pn, pd, ph;
  std::set<std::pair<int,int>> used;

  // Packed as FieldVector packs (see unpack.h) : 1 + 254 (x - min) / (max - min), over 255
  const float nmax_ = std::max (nmax, 1.0e-6f);
  auto pack = [] (float x, float max) { return (1.0f + 254.0f * x / max) / 255.0f; };

  for (size_t i = 0; i < n.size (); i++)
    {
      // Station plots : the winds of the stations drawn
      if (mask != nullptr)
        {
          if (! (*mask)[idx[i]])
            continue;
        }
      else
        {
          glm::vec3 xyz = lonlat2xyz (deg2rad * lon[i], deg2rad * lat[i]);
          if (! view.isOnVisibleSide (xyz))
            continue;
          float x, y;
          view.getScreenCoordsFromXYZ (&x, &y, xyz);
          if ((x < 0) || (y < 0) || (x > width) || (y > height))
            continue;
          if (thin > 0.0f)
            {
              std::pair<int,int> cell (static_cast<int> (std::floor (x / thin)), static_cast<int> (std::floor (y / thin)));
              if (! used.insert (cell).second)
                continue;
            }
        }
      ll.push_back (deg2rad * lon[i]);
      ll.push_back (deg2rad * lat[i]);
      pn.push_back (pack (n[i], nmax_));
      pd.push_back (pack (d[i], 360.0f));
      ph.push_back (h[i]);
    }

  nkept = pn.size ();
  if (nkept == 0)
    {
      ll.assign (2, 0.0f);
      pn.assign (1, 0.0f);
      pd.assign (1, 0.0f);
      ph.assign (1, 0.0f);
    }
  buffer_ll = OpenGLBufferPtr<float> (ll);
  buffer_n = OpenGLBufferPtr<float> (pn);
  buffer_d = OpenGLBufferPtr<float> (pd);
  buffer_h = OpenGLBufferPtr<float> (ph);
  VAID.clear ();
}

void GeoWinds::setupVertexAttributes () const
{
  Program * program = Program::load ("VECTOR");

  // Position of each wind (no geometry : geometry_type is geometry_none)
  buffer_ll->bind (GL_ARRAY_BUFFER);
  auto pattr = program->getAttributeLocation ("vertexLonLat");
  glEnableVertexAttribArray (pattr);
  glVertexAttribPointer (pattr, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (pattr, 1);

  buffer_n->bind (GL_ARRAY_BUFFER);
  auto nattr = program->getAttributeLocation ("vertexVal_n");
  glEnableVertexAttribArray (nattr);
  glVertexAttribPointer (nattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (nattr, 1);

  buffer_d->bind (GL_ARRAY_BUFFER);
  auto dattr = program->getAttributeLocation ("vertexVal_d");
  glEnableVertexAttribArray (dattr);
  glVertexAttribPointer (dattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (dattr, 1);

  auto kattr = program->getAttributeLocation ("vertexIndex");
  glDisableVertexAttribArray (kattr);
  glVertexAttribI1ui (kattr, 0);

  // Height in Earth radii (height_scale = 1)
  buffer_h->bind (GL_ARRAY_BUFFER);
  auto hattr = program->getAttributeLocation ("vertexHeight");
  glEnableVertexAttribArray (hattr);
  glVertexAttribPointer (hattr, 1, GL_FLOAT, GL_FALSE, 0, nullptr);
  glVertexAttribDivisor (hattr, 1);
  elements.bind ();
}

void GeoWinds::render (const View & view, const OptionsLight & light) const
{
  if (! ready)
    return;

  if ((view.getMVP () != thinMVP) || (view.getWidth () != thinWidth) || (view.getHeight () != thinHeight))
    {
      thin (view);
      thinMVP = view.getMVP ();
      thinWidth = view.getWidth ();
      thinHeight = view.getHeight ();
    }

  if (nkept == 0)
    return;

  const auto & vec = opts.wind.vector;

  Program * program = Program::load ("VECTOR");
  program->use ();

  view.setMVP (program);
  program->set (light);

  program->set ("geometry_type", 0);
  program->set ("Nmax", 255.0f);
  program->set ("scale0", opts.points.scale);
  program->set ("valmin_n", 0.0f);
  program->set ("valmax_n", std::max (nmax, 1.0e-6f));
  program->set ("valmin_d", 0.0f);
  program->set ("valmax_d", 360.0f);
  program->set ("height_scale", 1.0f);

  // Length on the sphere of wind.length pixels at the centre of the view
  const float vscale = view.pixelToDistAtNadir (opts.wind.length);

  int numPoints = 0;
  GLenum mode = GL_LINE_STRIP;

  if (vec.barb.on)
    {
      const auto & barb = vec.barb;
      program->set ("arrow_fixed", true);
      program->set ("arrow_min", 0.0f);
      program->set ("color0", barb.color);
      program->set ("vscale", vscale);
      program->set ("barbxleng", barb.length * std::cos (barb.angle * deg2rad));
      program->set ("barbyleng", barb.length * std::sin (barb.angle * deg2rad));
      program->set ("barbdleng", barb.dleng);
      program->set ("circthres", barb.circle.level);
      float step = std::max (barb.step, 1.0e-3f);
      float pstep = std::max (barb.pennant.step, step);
      int npmax = std::min (20, 1 + static_cast<int> (nmax / pstep));
      int nbmax = std::min (20, 1 + static_cast<int> (pstep / step));
      program->set ("barb_step", step);
      program->set ("barb_pstep", pstep);
      program->set ("barb_npmax", npmax);
      program->set ("barb_nbmax", nbmax);
      program->set ("arrow_kind", 3);
      numPoints = 2 * std::max (16, 1 + 3 * npmax + nbmax);
      mode = GL_LINES;
    }
  else
    {
      const auto & arrow = vec.arrow;
      program->set ("color0", arrow.color);
      program->set ("vscale", vscale);
      program->set ("arrow_fixed", arrow.fixed.on);
      program->set ("arrow_min", arrow.min);
      program->set ("arrow_ref", arrow.ref > 0.0f ? arrow.ref : nmax);
      program->set ("head", arrow.head_size);
      program->set ("head_min", view.pixelToDistAtNadir (arrow.head_min));
      // Arrow shapes of FieldVector : points, and triangles when filled (list of elements)
      static const std::vector<std::pair<int,int>> arrows =
      {
        {5, -1},
        {8,  0},
        {8,  1},
      };
      int kind = std::min (int (arrows.size () - 1), std::max (arrow.kind, 0));
      program->set ("arrow_kind", kind);
      numPoints = arrows[kind].first;
      if (arrow.fill.on && (arrows[kind].second >= 0))
        {
          VAID.bind ();
          elements.drawInstanced (GL_TRIANGLES, nkept, arrows[kind].second);
          VAID.unbind ();
          view.delMVP (program);
          return;
        }
    }

  VAID.bind ();
  glDrawArraysInstanced (mode, 0, numPoints, nkept);
  VAID.unbind ();

  view.delMVP (program);
}

// Picking

int GeoPoints::pick (const View & view, float x, float y) const
{
  const bool plane = view.isPlane ();
  int best = -1;
  float dbest = opts.pick.distance * opts.pick.distance;
  for (size_t k = 0; k < pickObs.size (); k++)
    {
      glm::vec3 xyz = lonlat2xyz (deg2rad * pickLon[k], deg2rad * pickLat[k]);
      if (! view.isOnVisibleSide (xyz))
        continue;
      if (! plane)
        xyz = xyz * (opts.points.scale * (1.0f + pickHgt[k]));
      float px, py;
      view.getScreenCoordsFromXYZ (&px, &py, xyz);
      const float d = (px - x) * (px - x) + (py - y) * (py - y);
      if (d < dbest)
        {
          dbest = d;
          best = k;
        }
    }
  return best;
}

namespace
{

std::string formatValue (float v)
{
  if (! std::isfinite (v))
    return "missing";
  char tmp[32];
  snprintf (tmp, sizeof (tmp), "%g", v);
  return tmp;
}

std::string formatTime (double t)
{
  if (! std::isfinite (t))
    return "missing";
  time_t tt = static_cast<time_t> (std::floor (t));
  struct tm tm;
  gmtime_r (&tt, &tm);
  char tmp[32];
  strftime (tmp, sizeof (tmp), "%Y-%m-%d %H:%M:%S", &tm);
  return tmp;
}

}

// Report of an observation : every variable of the dimension of the observations, in the
// order of the file
std::vector<std::string> GeoPoints::report (int k) const
{
  std::vector<std::string> lines;
  if ((k < 0) || (k >= static_cast<int> (pickObs.size ())))
    return lines;
  const int i = pickObs[k];

  {
    std::string file = opts.path;
    auto slash = file.rfind ('/');
    if (slash != std::string::npos)
      file = file.substr (slash + 1);
    lines.push_back (file + ", observation " + std::to_string (i));
  }

  if (columns.empty ())
    {
      netCDF::NcFile nc (opts.path, netCDF::NcFile::read);
      netCDF::NcVar lonVar = getVariable (nc, lonName);
      const std::string obsDim = lonVar.getDim (0).getName ();
      const size_t n = lonVar.getDim (0).getSize ();
      std::vector<netCDF::NcVar> vars;
      for (const auto & it : nc.getVars ())
        vars.push_back (it.second);
      std::sort (vars.begin (), vars.end (), [] (const netCDF::NcVar & a, const netCDF::NcVar & b)
                 { return a.getId () < b.getId (); });
      for (const auto & var : vars)
        {
          const auto dims = var.getDims ();
          if (dims.empty () || (dims[0].getName () != obsDim) || (dims.size () > 2))
            continue;
          column_t c;
          c.name = var.getName ();
          c.units = textAttribute (var, "units");
          const bool chars = (var.getType () == netCDF::NcType::nc_CHAR);
          if ((var.getType () == netCDF::NcType::nc_STRING) || chars)
            {
              c.kind = 1;
              c.s = readStrings (nc, c.name);
            }
          else if (dims.size () == 1)
            {
              if (textAttribute (var, "standard_name") == "time")
                {
                  c.kind = 2;
                  c.t = readTimes (nc, c.name);
                }
              else
                {
                  c.v = readNC (nc, c.name);
                }
            }
          else
            {
              c.m = dims[1].getSize ();
              c.dim = dims[1].getName ();
              c.v.resize (n * c.m);
              var.getVar (c.v.data ());
              applyAttributes (var, c.v);
              netCDF::NcVar cvar = nc.getVar (dims[1].getName ());
              std::vector<float> lab (c.m, NaN);
              if ((! cvar.isNull ()) && (cvar.getDimCount () == 1))
                lab = readNC (nc, dims[1].getName ());
              for (int j = 0; j < c.m; j++)
                c.labels.push_back (std::isfinite (lab[j]) ? formatValue (lab[j]) : std::to_string (j + 1));
            }
          columns.push_back (c);
        }
    }

  for (const auto & c : columns)
    {
      std::string line = (c.name == opts.val ? "* " : "  ") + c.name + " = ";
      if (c.kind == 1)
        line += c.s[i];
      else if (c.kind == 2)
        line += formatTime (c.t[i]);
      else if (c.m == 1)
        line += formatValue (c.v[i]);
      else if ((c.m > 6) && (opts.channel >= 0))
        {
          // The channel shown only
          for (int j = 0; j < c.m; j++)
            if (c.labels[j] == formatValue (opts.channel))
              line += formatValue (c.v[i * c.m + j]) + " (" + c.labels[j] + ")";
        }
      else if (c.m > 6)
        line += std::to_string (c.m) + " values";
      else
        for (int j = 0; j < c.m; j++)
          line += (j > 0 ? " " : "") + formatValue (c.v[i * c.m + j]);
      if ((c.kind == 0) && (c.units != "") && (c.units != "1"))
        line += " " + c.units;
      if ((c.m > 1) && (c.m <= 6))
        {
          line += " (" + c.dim;
          for (const auto & l : c.labels)
            line += " " + l;
          line += ")";
        }
      lines.push_back (line);
    }

  // Observation minus model
  if (opts.omb.on)
    {
      float o = NaN;
      for (const auto & c : columns)
        if ((c.name == opts.val) && (c.kind == 0))
          o = c.m == 1 ? c.v[i] : NaN;
      if ((! std::isfinite (o)) && (opts.channel >= 0))
        for (const auto & c : columns)
          if (c.name == opts.val)
            for (int j = 0; j < c.m; j++)
              if (c.labels[j] == formatValue (opts.channel))
                o = c.v[i * c.m + j];
      lines.push_back ("  " + ombName + (ombName == "model" ? "" : " (model)") + " = " + formatValue (ombModel[i]));
      lines.push_back ("  O - B = " + formatValue (o - ombModel[i]));
    }

  // Height drawn (height.on), in metres
  if (opts.height.on)
    lines.push_back ("  height = " + formatValue (std::round (pickHgt[k] / opts.height.scale * 6371229.0f)) + " m");

  if (opts.qc.on)
    lines.push_back (std::string ("  quality control: ") + (pickRejected[k] ? "rejected" : "accepted"));

  return lines;
}

void GeoPoints::clearPick () const
{
  picked = -1;
  pickPanel = nullptr;
  pickMarker = nullptr;
}

// Report on the screen, mark at the observation
void GeoPoints::setPicked (int k) const
{
  if (k == picked)
    return;
  clearPick ();
  if (k < 0)
    return;
  picked = k;

  auto lines = report (k);

  // Panel : top right, one line per variable (fixed width font)
  const auto & font = opts.pick.font;
  FontPtr ff = getGlGribFontPtr (font);
  size_t len = 0;
  for (const auto & l : lines)
    len = std::max (len, l.size ());
  const float s = font.bitmap.scale;
  const float adv = ff->getFixedAdvance () > 0.0f ? ff->getFixedAdvance () : 0.6f;
  const float x = 0.99f - (len + 1) * adv * s;
  std::vector<float> xx, yy;
  for (size_t j = 0; j < lines.size (); j++)
    {
      xx.push_back (x);
      yy.push_back (0.98f - 1.25f * s * (j + 1));
    }
  pickPanel = std::make_shared<String2D<0,0>> ();
  pickPanel->setup (ff, lines, xx, yy, s, StringTypes::SW);
  pickPanel->setForegroundColor (font.color.foreground);
  pickPanel->setBackgroundColor (font.color.background);
  pickPanel->setHalo (font.halo.width);
  pickPanel->setSide (Object2D::RIGHT);

  // Mark : a larger point under the observation
  OptionsPoints po = opts.points;
  po.palette.name = "none";
  po.color = opts.pick.color;
  po.size.variable.on = false;
  po.size.km = 0.0f;
  po.size.value = std::max (1.0f, 2.0f * opts.points.size.value);
  pickMarker = std::make_shared<RejectedPoints> ();
  pickMarker->setup (po, {pickLon[k]}, {pickLat[k]}, {0.0f}, {pickHgt[k]});
}

std::string GeoPoints::pickAt (const View & view, float x, float y) const
{
  int k = pick (view, x, y);
  setPicked (k);
  if (k < 0)
    return "";
  // Short line : the identifier, the time and the value
  std::string line;
  for (const auto & l : report (k))
    {
      auto eq = l.find (" = ");
      if (eq == std::string::npos)
        continue;
      std::string name = l.substr (2, eq - 2);
      if ((name == "station") || (name == "flight") || (name == opts.track.by) || (name == "time") || (l[0] == '*'))
        line += (line == "" ? "" : ", ") + l.substr (2);
    }
  return line;
}

std::string GeoPoints::pickLatLon (const View & view, float lat, float lon) const
{
  float x, y;
  view.getScreenCoordsFromLatLon (&x, &y, lat, lon);
  return pickAt (view, x, y);
}

void GeoPoints::render (const View & view, const OptionsLight & light) const
{
  // pick.on : the report of the observation nearest to pick.lat, pick.lon, computed again
  // when the view changes
  if (opts.pick.on && (view.getMVP () != pickMVP))
    {
      pickMVP = view.getMVP ();
      const int k0 = picked;
      pickLatLon (view, opts.pick.lat, opts.pick.lon);
      if ((picked >= 0) && (picked != k0))
        for (const auto & l : report (picked))
          std::cout << l << std::endl;
    }
  if (pickMarker)
    pickMarker->render (view, light);

  if (rejectedPoints)
    rejectedPoints->render (view, light);
  if (tracks.isReady ())
    tracks.render (view, light, getPalette (), (! points) || (opts.points.palette.name == "none"));
  // Station plots : the stations drawn in this view, before the winds that follow them
  if (stations.isReady ())
    stations.thin (view);
  if ((! points) || opts.station.on || opts.symbol.on || (opts.track.on && (! opts.track.points.on)))
    ;
  else if (opts.time.on)
    {
      Points::render (view, light, 0, opts.time.rate * time);
    }
  else
    {
      Points::render (view, light);
    }
  if (winds.isReady ())
    winds.render (view, light);
  if (stations.isReady ())
    stations.render (view, light);
  if (labels.isReady ())
    labels.render (view);
}

void GeoPoints::update ()
{
  time = time + 1;
}

}
