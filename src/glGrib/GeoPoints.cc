#include "glGrib/GeoPoints.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/Resolve.h"
#include "glGrib/SQLite.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <vector>
#include <limits>
#include <map>
#include <cmath>
#include <cstring>
#include <ctime>

#include <netcdf>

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


void GeoPoints::setup (const OptionsGeoPoints & o)
{
  if (! o.on)
    return;

  opts = o;

  netCDF::NcFile nc (opts.path, netCDF::NcFile::read);

  if (opts.val == "")
    throw std::runtime_error (std::string ("Missing field value"));

  // Coordinates : given, or found from their CF attributes
  std::string lonName = opts.lon, latName = opts.lat;
  if (lonName == "")
    lonName = findCoordinate (nc, "longitude", "X", "degrees_east");
  if (latName == "")
    latName = findCoordinate (nc, "latitude", "Y", "degrees_north");
  if ((lonName == "") || (latName == ""))
    throw std::runtime_error ("No longitude or latitude in " + opts.path + " (give lon and lat)");

  std::string channel;
  std::vector<float> lon = readNC (nc, lonName),
                     lat = readNC (nc, latName),
                     val = readNC (nc, opts.val, opts.channel, &channel);

  if ((lon.size () != lat.size ()) || (lon.size () != val.size ()))
    throw std::runtime_error (std::string ("Size mismatch"));

  const size_t n = val.size ();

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
            if (keep[i] && (val[i] == val[i]))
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
          std::string anc = textAttribute (getVariable (nc, opts.val), "ancillary_variables");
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

  std::vector<float> rval (n, NaN);
  size_t nrej = 0;
  for (size_t i = 0; i < n; i++)
    {
      if (keep[i] && rejected[i])
        {
          rval[i] = val[i];
          nrej += val[i] == val[i];
        }
      if ((! keep[i]) || rejected[i])
        val[i] = NaN;
    }

  // Name of the values : long name, units, channel, level
  {
    netCDF::NcVar var = getVariable (nc, opts.val);
    std::string name = textAttribute (var, "long_name");
    if (name == "")
      name = textAttribute (var, "standard_name");
    if (name == "")
      name = opts.val;
    std::string units = textAttribute (var, "units");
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

  Points::setup (opts.points, lon, lat, val);

  if (opts.qc.on && opts.qc.rejected.on && (nrej > 0))
    {
      OptionsPoints po = opts.points;
      po.palette.name = "none";
      po.color = opts.qc.rejected.color;
      po.size.variable.on = false;
      rejectedPoints = std::make_shared<RejectedPoints> ();
      rejectedPoints->setup (po, lon, lat, rval);
    }
  else
    {
      rejectedPoints = nullptr;
    }
}

void GeoPoints::render (const View & view, const OptionsLight & light) const
{
  if (rejectedPoints)
    rejectedPoints->render (view, light);
  if (opts.time.on)
    {
      Points::render (view, light, 0, opts.time.rate * time);
    }
  else
    {
      Points::render (view, light);
    }
}

void GeoPoints::update ()
{
  time = time + 1;
}

}
