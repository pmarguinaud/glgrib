#include "glGrib/ContainerNetCDF.h"
#include "glGrib/Options.h"
#include "glGrib/Units.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include <netcdf.h>

namespace glGrib
{

namespace
{

void check (int status, const std::string & what)
{
  if (status != NC_NOERR)
    throw std::runtime_error (what + ": " + nc_strerror (status));
}

void checkGrib (int status, const std::string & what)
{
  if (status != 0)
    throw std::runtime_error ("Cannot set " + what + ": " + codes_get_error_message (status));
}

std::string number (double x)
{
  char tmp[64];
  snprintf (tmp, sizeof (tmp), "%.7g", x);
  return tmp;
}

// An open file, closed when it goes out of scope
class dataset_t
{
public:
  explicit dataset_t (const std::string & _file) : file (_file)
  {
    check (nc_open (file.c_str (), NC_NOWRITE, &id), file);
  }
  ~dataset_t ()
  {
    nc_close (id);
  }
  dataset_t (const dataset_t &) = delete;
  dataset_t & operator= (const dataset_t &) = delete;

  // Text attribute, "" when there is none
  std::string text (int var, const char * name) const
  {
    nc_type type;
    size_t len = 0;
    if (nc_inq_att (id, var, name, &type, &len) != NC_NOERR)
      return "";
    std::string s;
    if (type == NC_CHAR)
      {
        s.resize (len);
        if ((len > 0) && (nc_get_att_text (id, var, name, &s[0]) != NC_NOERR))
          return "";
      }
    else if ((type == NC_STRING) && (len == 1))
      {
        char * p = nullptr;
        if (nc_get_att_string (id, var, name, &p) != NC_NOERR)
          return "";
        s = p ? p : "";
        nc_free_string (1, &p);
      }
    // Some writers count the final NUL character
    while ((! s.empty ()) && (s.back () == '\0'))
      s.pop_back ();
    return s;
  }
  // Numbers of an attribute, none when it is missing or is a text
  std::vector<double> numbers (int var, const char * name, nc_type * type = nullptr) const
  {
    nc_type t;
    size_t len = 0;
    if ((nc_inq_att (id, var, name, &t, &len) != NC_NOERR) || (t == NC_CHAR) || (t == NC_STRING))
      return {};
    std::vector<double> v (len);
    if ((len > 0) && (nc_get_att_double (id, var, name, v.data ()) != NC_NOERR))
      return {};
    if (type != nullptr)
      *type = t;
    return v;
  }
  // Values of a variable of one dimension
  std::vector<double> vector (int var, size_t n) const
  {
    std::vector<double> v (n);
    if (n > 0)
      check (nc_get_var_double (id, var, v.data ()), file);
    return v;
  }

  std::string file;
  int id = -1;
};

enum class role_t
{
  OTHER, LAT, LON, LEVEL, TIME
};

struct dim_t
{
  std::string name;
  size_t size = 0;
  int var = -1;                   // Its coordinate variable
  role_t role = role_t::OTHER;
  std::string units, standard, positive;
  std::vector<double> values;     // Levels
  std::vector<time_t> dates;      // Times; empty when the calendar or the units have no usual date
};

struct var_t
{
  int id = -1;
  std::string name;
  std::vector<int> dims;
  std::string refused;            // Why it cannot be drawn
};

// Rows from north to south and columns from west to east, as in the geometries
struct grid_t
{
  size_t Ni = 0, Nj = 0;          // Ni : columns kept
  double lat1 = 0, lat2 = 0, lon1 = 0, lon2 = 0;
  bool northward = false, westward = false;
};

struct entry_t
{
  int var = 0;                    // Rank in vars
  std::vector<size_t> pos;        // Position in each dimension, from 0 (0 for lat and lon)
  std::string ext;
};

bool among (const std::string & s, const std::vector<std::string> & list)
{
  return std::find (list.begin (), list.end (), s) != list.end ();
}

std::string lower (std::string s)
{
  for (auto & c : s)
    c = std::tolower (static_cast<unsigned char> (c));
  return s;
}

// Factor to Pa, 0 if the units are not those of a pressure
double pressureFactor (const std::string & units)
{
  if (among (units, {"Pa", "pascal", "pascals"}))
    return 1.0;
  if (among (units, {"hPa", "mbar", "mb", "millibar", "millibars", "hectopascal", "hectopascals"}))
    return 100.0;
  return 0.0;
}

// Role of a coordinate variable, by the CF attributes, then by the usual names
role_t findRole (const std::string & name, const std::string & units, const std::string & standard,
                 const std::string & axis, const std::string & positive)
{
  const std::string u = lower (units), n = lower (name);
  if (among (u, {"degrees_north", "degree_north", "degree_n", "degrees_n", "degreen", "degreesn"}))
    return role_t::LAT;
  if (among (u, {"degrees_east", "degree_east", "degree_e", "degrees_e", "degreee", "degreese"}))
    return role_t::LON;
  if (units.find (" since ") != std::string::npos)
    return role_t::TIME;
  if (standard == "latitude")
    return role_t::LAT;
  if (standard == "longitude")
    return role_t::LON;
  if (standard == "time")
    return role_t::TIME;
  if ((pressureFactor (units) > 0.0) || (positive != "") || (axis == "Z"))
    return role_t::LEVEL;
  if (axis == "T")
    return role_t::TIME;
  // The axes X and Y are also those of projected and rotated grids, which have a standard_name
  const bool degrees = among (u, {"", "degrees", "degree"});
  if ((standard == "") && degrees)
    {
      if (((axis == "Y") && (u != "")) || among (n, {"lat", "latitude", "lats"}))
        return role_t::LAT;
      if (((axis == "X") && (u != "")) || among (n, {"lon", "longitude", "lons", "long"}))
        return role_t::LON;
    }
  if (among (n, {"level", "lev", "plev", "pressure", "pressure_level", "isobaricinhpa", "depth", "height", "altitude"}))
    return role_t::LEVEL;
  if (among (n, {"time", "valid_time"}))
    return role_t::TIME;
  return role_t::OTHER;
}

// Dates of the times "UNIT since DATE" of the usual calendars; none for the others (360_day,
// noleap, months, ...), whose dates would be wrong
std::vector<time_t> readDates (const std::vector<double> & t, const std::string & units, const std::string & calendar)
{
  if (! among (lower (calendar), {"", "standard", "gregorian", "proleptic_gregorian"}))
    return {};
  char unit[32] = "";
  int year = 1970, month = 1, day = 1, hour = 0, minute = 0;
  double second = 0.0;
  if (sscanf (units.c_str (), "%31s since %d-%d-%d%*[ T]%d:%d:%lf", 
              unit, &year, &month, &day, &hour, &minute, &second) < 4)
    return {};
  // The usual calendar is not the one of timegm before 1582
  if ((year < 1583) && (lower (calendar) != "proleptic_gregorian"))
    return {};
  const std::string u = lower (unit);
  double factor = 0.0;
  if (among (u, {"seconds", "second", "sec", "s"}))
    factor = 1.0;
  else if (among (u, {"minutes", "minute", "min"}))
    factor = 60.0;
  else if (among (u, {"hours", "hour", "hr", "h"}))
    factor = 3600.0;
  else if (among (u, {"days", "day", "d"}))
    factor = 86400.0;
  else
    return {};

  struct tm tm;
  memset (&tm, 0, sizeof (tm));
  tm.tm_year = year - 1900; tm.tm_mon = month - 1; tm.tm_mday = day;
  tm.tm_hour = hour; tm.tm_min = minute;
  const double origin = timegm (&tm) + second;

  // To the minute, as in dataTime
  std::vector<time_t> d;
  for (double x : t)
    {
      const double s = origin + factor * x;
      if (! (std::abs (s) < 1e11))
        return {};
      d.push_back (60 * static_cast<time_t> (std::floor (s / 60.0 + 0.5)));
    }
  return d;
}

std::string dateString (time_t t)
{
  struct tm tm;
  gmtime_r (&t, &tm);
  char tmp[64];
  strftime (tmp, sizeof (tmp), "%Y/%m/%d_%H:%M:%S", &tm);
  return tmp;
}

// Greatest distance to a regular axis, in steps, over the values i1 to i2; the rank of the value
// is returned in worst
double irregularity (const std::vector<double> & v, size_t i1, size_t i2, size_t * worst)
{
  const double step = (v[i2] - v[i1]) / (i2 - i1);
  double dmax = 0.0;
  *worst = i1;
  for (size_t i = i1; i <= i2; i++)
    {
      const double d = step == 0.0 ? 1.0 : std::abs ((v[i] - v[i1]) / step - double (i - i1));
      if (! (d <= dmax))
        {
          dmax = std::isnan (d) ? std::numeric_limits<double>::infinity () : d;
          *worst = i;
        }
    }
  return dmax;
}

// The coordinates are often rounded to 32 bits
const double tolerance = 0.01;

void refuseAxis (const std::string & name, const std::vector<double> & v, const std::vector<double> & file)
{
  // The first value out of place, on the steps of the majority
  std::vector<double> steps;
  for (size_t i = 0; i + 1 < v.size (); i++)
    steps.push_back (v[i+1] - v[i]);
  std::nth_element (steps.begin (), steps.begin () + steps.size () / 2, steps.end ());
  const double step = steps[steps.size () / 2];
  for (size_t i = 0; i + 1 < v.size (); i++)
    if (! (std::abs (v[i+1] - v[i] - step) <= tolerance * std::abs (step)))
      throw std::runtime_error ("the values of " + name + " are not regular: number " + std::to_string (i + 2) 
                              + " is " + number (file[i+1]) + " after " + number (file[i]) + ", the usual step is " 
                              + number (step) + "; only regular lat/lon grids are read");
  throw std::runtime_error ("the values of " + name + " are not regular; only regular lat/lon grids are read");
}

// To the precision of GRIB2
double micro (double x)
{
  return std::round (x * 1e6) / 1e6;
}

grid_t makeGrid (const std::string & file, const dim_t & lat, const std::vector<double> & vlat, 
                 const dim_t & lon, const std::vector<double> & vlon, bool warn)
{
  grid_t g;
  size_t k;

  if ((vlat.size () < 2) || (vlon.size () < 2))
    throw std::runtime_error ("the grid has " + std::to_string (vlon.size ()) + " x " 
                            + std::to_string (vlat.size ()) + " points; two at least are needed each way");

  // Latitudes
  g.Nj = vlat.size ();
  g.lat1 = vlat.front ();
  g.lat2 = vlat.back ();
  if (irregularity (vlat, 0, g.Nj - 1, &k) > tolerance)
    {
      // Models with half cells at the poles : regular rows, but the first and the last
      bool poles = (g.Nj >= 5) && (irregularity (vlat, 1, g.Nj - 2, &k) <= tolerance);
      if (poles)
        {
          const double step = (vlat[g.Nj-2] - vlat[1]) / (g.Nj - 3);
          auto end = [&] (double v, double * e)
          {
            if (std::abs (v - *e) <= tolerance * std::abs (step))
              return true;
            if ((std::abs (std::abs (*e) - 90.0) > tolerance * std::abs (step)) || (std::abs (v) > 90.0)
             || (std::abs (v - *e) > 0.5 * std::abs (step)))
              return false;
            *e = *e > 0.0 ? 90.0 : -90.0;
            return true;
          };
          g.lat1 = vlat[1] - step;
          g.lat2 = vlat[g.Nj-2] + step;
          poles = end (vlat.front (), &g.lat1) && end (vlat.back (), &g.lat2);
        }
      if (! poles)
        refuseAxis (lat.name, vlat, vlat);
      if (warn)
        std::cerr << "Warning: " << file << ": the first and last rows, at latitudes " << number (vlat.front ()) 
                  << " and " << number (vlat.back ()) << ", are drawn at " << number (g.lat1) << " and " 
                  << number (g.lat2) << std::endl;
    }
  if (std::max (std::abs (g.lat1), std::abs (g.lat2)) > 90.0 + 1e-4)
    throw std::runtime_error ("the values of " + lat.name + " exceed 90 degrees");
  g.lat1 = std::max (-90.0, std::min (90.0, g.lat1));
  g.lat2 = std::max (-90.0, std::min (90.0, g.lat2));
  g.northward = g.lat1 < g.lat2;
  if (g.northward)
    std::swap (g.lat1, g.lat2);

  // Longitudes : 179, 180, -179 is a regular sequence
  std::vector<double> u = vlon;
  for (size_t i = 1; i < u.size (); i++)
    u[i] = u[i-1] + std::remainder (vlon[i] - vlon[i-1], 360.0);
  if (irregularity (u, 0, u.size () - 1, &k) > tolerance)
    refuseAxis (lon.name, u, vlon);
  g.westward = u.back () < u.front ();
  g.Ni = u.size ();
  const double step = std::abs (u.back () - u.front ()) / (g.Ni - 1);
  double west = std::min (u.front (), u.back ()), east = std::max (u.front (), u.back ());
  // The first meridian given twice : the last column is dropped
  if (std::abs (east - west - 360.0) <= tolerance * step)
    {
      g.Ni--;
      east = west + 360.0 - step;
    }
  if ((g.Ni < 2) || (east - west > 360.0))
    throw std::runtime_error ("the values of " + lon.name + " cover more than 360 degrees");
  g.lat1 = micro (g.lat1); g.lat2 = micro (g.lat2);
  g.lon1 = micro (west);   g.lon2 = micro (east);
  return g;
}

// shortName of ecCodes, from the name of the variable or from the CF standard_name
std::vector<std::string> gribNames (const std::string & name, const std::string & standard)
{
  static const std::map<std::string,std::string> byName =
  {
    {"t2m", "2t"}, {"2t", "2t"}, {"d2m", "2d"}, {"2d", "2d"}, {"u10", "10u"}, {"10u", "10u"}, 
    {"v10", "10v"}, {"10v", "10v"}, {"msl", "msl"}, {"sp", "sp"}, {"skt", "skt"}, {"t", "t"}, 
    {"z", "z"}, {"gh", "gh"}, {"u", "u"}, {"v", "v"}, {"w", "w"}, {"q", "q"}, {"r", "r"}, 
    {"d", "d"}, {"vo", "vo"}, {"tcc", "tcc"}, {"sd", "sd"}, {"swh", "swh"},
  };
  static const std::map<std::string,std::string> byStandard =
  {
    {"air_temperature", "t"}, {"geopotential", "z"}, {"geopotential_height", "gh"}, 
    {"eastward_wind", "u"}, {"northward_wind", "v"}, {"specific_humidity", "q"}, 
    {"relative_humidity", "r"}, {"lagrangian_tendency_of_air_pressure", "w"}, 
    {"air_pressure_at_sea_level", "msl"}, {"air_pressure_at_mean_sea_level", "msl"}, 
    {"surface_air_pressure", "sp"}, {"atmosphere_relative_vorticity", "vo"}, 
    {"divergence_of_wind", "d"},
  };
  std::vector<std::string> list;
  auto it = byName.find (lower (name));
  if (it != byName.end ())
    list.push_back (it->second);
  it = byStandard.find (standard);
  if ((it != byStandard.end ()) && (! among (it->second, list)))
    list.push_back (it->second);
  return list;
}

std::string gribString (codes_handle * h, const char * key)
{
  char tmp[256] = "";
  size_t len = sizeof (tmp);
  return codes_get_string (h, key, tmp, &len) == 0 ? tmp : "";
}

class containerNetCDF : public Container
{
public:
  explicit containerNetCDF (const std::string & file) : Container (file) {}
  HandlePtr getHandleByExt (const std::string &) override;
  size_t size () const override 
  { 
    return index.size (); 
  }
  const std::string & getExt (size_t rank) const override 
  { 
    return index.at (rank).ext; 
  }
  bool hasExt (const std::string & ext) const override
  {
    return std::any_of (index.cbegin (), index.cend (), [&ext] (const entry_t & e) { return e.ext == ext; });
  }
  iterator begin () override
  {
    buildIndex ();
    _iteratorNetCDF * it = new _iteratorNetCDF ();
    it->cont = this;
    return iterator (it);
  }
  iterator end () override 
  { 
    return iterator (); 
  }
  void buildIndex () override;
  std::string diffExt (const Container &, const std::string &) const override;
  std::string noField () const override
  {
    return "No field in " + getFile () + available ();
  }
private:
  class _iteratorNetCDF : public _iterator
  {
  public:
    void incr () override { rank++; }
    const std::string & str () override { return cont->index[rank].ext; }
    bool last () const override { return rank == cont->index.size (); }
    bool isEqual (const _iterator * _other) const override
    {
      const _iteratorNetCDF * other = dynamic_cast<const _iteratorNetCDF *> (_other);
      return (other != nullptr) && (cont == other->cont) && (rank == other->rank);
    }
    containerNetCDF * cont = nullptr;
    size_t rank = 0;
  };
  void reset () override
  {
    const bool rebuild = complete;
    clearIndex ();
    if (rebuild)
      buildIndex ();
  }
  void clearIndex ()
  {
    dims.clear ();
    vars.clear ();
    index.clear ();
    complete = warned = false;
  }
  void readHeader (const dataset_t &);
  std::string refusal (const dataset_t &, const var_t &) const;
  const entry_t & select (const std::string &) const;
  bool match (const entry_t &, const std::string &, const std::string &) const;
  std::string describe (const var_t &) const;
  std::string available (const std::string & = "") const;
  int findDim (const var_t &, const dim_t &) const;
  HandlePtr read (const entry_t &);

  std::vector<dim_t> dims;
  std::vector<var_t> vars;        // Numeric variables with a horizontal grid, those refused too
  std::vector<entry_t> index;
  bool complete = false, warned = false;
};

// Reason not to draw a variable, "" if its grid may be a regular lat/lon grid
std::string containerNetCDF::refusal (const dataset_t & nc, const var_t & v) const
{
  // Projection or rotation declared
  std::string mapping = nc.text (v.id, "grid_mapping");
  if (mapping != "")
    {
      // Extended form : "crs: x y"
      mapping = mapping.substr (0, mapping.find_first_of (": "));
      int id;
      std::string name;
      if (nc_inq_varid (nc.id, mapping.c_str (), &id) == NC_NOERR)
        name = nc.text (id, "grid_mapping_name");
      if ((name != "") && (name != "latitude_longitude"))
        return "it is on a " + name + " grid";
    }

  int nlat = 0, nlon = 0;
  for (int d : v.dims)
    {
      nlat += dims[d].role == role_t::LAT;
      nlon += dims[d].role == role_t::LON;
    }
  if ((nlat == 1) && (nlon == 1))
    return "";

  // Latitudes and longitudes in variables of their own
  std::string names = nc.text (v.id, "coordinates") + " ";
  for (size_t i; (i = names.find (' ')) != std::string::npos; names = names.substr (i + 1))
    {
      int id, n = 0;
      if ((i == 0) || (nc_inq_varid (nc.id, names.substr (0, i).c_str (), &id) != NC_NOERR))
        continue;
      nc_inq_varndims (nc.id, id, &n);
      const role_t role = findRole ("", nc.text (id, "units"), nc.text (id, "standard_name"), "", "");
      if ((role != role_t::LAT) && (role != role_t::LON))
        continue;
      return n >= 2 ? "its latitudes and longitudes are arrays of two dimensions (curvilinear grid)"
                    : "it holds separate points, not a grid (see --geopoints[N].path)";
    }
  return "no latitude and longitude among its dimensions";
}

void containerNetCDF::readHeader (const dataset_t & nc)
{
  int ndims = 0, nvars = 0;
  check (nc_inq (nc.id, &ndims, &nvars, nullptr, nullptr), nc.file);

  // Files of groups may number their dimensions otherwise; only those of the root group are read
  dims.resize (ndims);
  for (int d = 0; d < ndims; d++)
    {
      char name[NC_MAX_NAME + 1] = "";
      check (nc_inq_dim (nc.id, d, name, &dims[d].size), nc.file);
      dims[d].name = name;
    }

  std::set<std::string> bounds;
  for (int i = 0; i < nvars; i++)
    {
      var_t v;
      v.id = i;
      char name[NC_MAX_NAME + 1] = "";
      nc_type type;
      int n = 0;
      check (nc_inq_var (nc.id, i, name, &type, &n, nullptr, nullptr), nc.file);
      v.name = name;
      v.dims.resize (n);
      if (n > 0)
        check (nc_inq_vardimid (nc.id, i, v.dims.data ()), nc.file);
      if ((type == NC_CHAR) || (type > NC_UINT64) || (type == NC_STRING))
        continue;

      for (const char * a : {"bounds", "climatology"})
        bounds.insert (nc.text (i, a));

      if (n == 1)
        {
          // Coordinate of its dimension; the variable with the name of the dimension comes first
          dim_t & d = dims[v.dims[0]];
          const std::string units = nc.text (i, "units"), standard = nc.text (i, "standard_name"), 
                            positive = nc.text (i, "positive");
          const role_t role = findRole (v.name, units, standard, nc.text (i, "axis"), positive);
          if ((v.name == d.name) || ((d.var < 0) && ((role == role_t::LAT) || (role == role_t::LON))))
            {
              d.var = i;
              d.role = role;
              d.units = units;
              d.standard = standard;
              d.positive = positive;
            }
        }
      else if (n >= 2)
        {
          vars.push_back (v);
        }
    }

  for (auto & d : dims)
    if ((d.var >= 0) && ((d.role == role_t::LEVEL) || (d.role == role_t::TIME)))
      {
        d.values = nc.vector (d.var, d.size);
        if (d.role == role_t::TIME)
          d.dates = readDates (d.values, d.units, nc.text (d.var, "calendar"));
      }

  // Bounds of the cells and coordinates of two dimensions are not fields
  std::vector<var_t> list;
  for (auto & v : vars)
    {
      const role_t role = findRole ("", nc.text (v.id, "units"), nc.text (v.id, "standard_name"), "", "");
      if ((bounds.count (v.name) > 0) || (role != role_t::OTHER && role != role_t::LEVEL))
        continue;
      v.refused = refusal (nc, v);
      list.push_back (v);
    }
  vars = list;
}

void containerNetCDF::buildIndex ()
{
  if (complete)
    return;

  clearIndex ();
  readHeader (dataset_t (getFile ()));

  for (size_t i = 0; i < vars.size (); i++)
    {
      const var_t & v = vars[i];
      if (v.refused != "")
        continue;
      entry_t e;
      e.var = i;
      e.pos.assign (v.dims.size (), 0);
      bool more = true;
      for (int d : v.dims)
        more = more && (dims[d].size > 0);
      while (more)
        {
          e.ext = "shortName=\"" + v.name + "\"";
          for (size_t k = 0; k < v.dims.size (); k++)
            {
              const dim_t & d = dims[v.dims[k]];
              if (d.role == role_t::LEVEL)
                e.ext += ",level=" + (d.values.empty () ? std::to_string (e.pos[k] + 1) : number (d.values[e.pos[k]]));
              else if (d.role == role_t::TIME)
                e.ext += ",time=" + std::to_string (e.pos[k] + 1);
              else if (d.role == role_t::OTHER)
                e.ext += "," + d.name + "=" + std::to_string (e.pos[k] + 1);
            }
          index.push_back (e);
          // Next slice, the last dimension first
          more = false;
          for (size_t k = v.dims.size (); (k-- > 0) && (! more); )
            {
              const dim_t & d = dims[v.dims[k]];
              if ((d.role == role_t::LAT) || (d.role == role_t::LON))
                continue;
              more = ++e.pos[k] < d.size;
              if (! more)
                e.pos[k] = 0;
            }
        }
    }

  complete = true;
}

// A variable and the choices of its other dimensions
std::string containerNetCDF::describe (const var_t & v) const
{
  std::string s;
  for (int i : v.dims)
    {
      const dim_t & d = dims[i];
      if ((d.role == role_t::LAT) || (d.role == role_t::LON))
        continue;
      s += s == "" ? "" : ", ";
      if (d.size == 0)
        s += d.name + " is empty";
      else if ((d.role == role_t::LEVEL) && (! d.values.empty ()))
        {
          s += "level=";
          for (size_t k = 0; (k < d.size) && (k < 10); k++)
            s += (k > 0 ? "|" : "") + number (d.values[k]);
          s += d.size > 10 ? "|..." : "";
          s += d.units == "" ? "" : " " + d.units;
        }
      else
        {
          s += (d.role == role_t::LEVEL ? "level" : d.role == role_t::TIME ? "time" : d.name) + "=1";
          s += d.size > 1 ? ".." + std::to_string (d.size) : "";
          if (! d.dates.empty ())
            s += " (" + dateString (d.dates.front ()) + (d.size > 1 ? " to " + dateString (d.dates.back ()) : "") + ")";
        }
    }
  return v.name + (s == "" ? "" : ": " + s);
}

// The fields which can be chosen, or those of one variable
std::string containerNetCDF::available (const std::string & name) const
{
  std::string s;
  int n = 0;
  for (const auto & v : vars)
    if ((v.refused == "") && ((name == "") || (name == v.name)) && (++n <= 20))
      s += "\n  " + describe (v);
  if (n > 20)
    s += "\n  ...";
  if (n > 0)
    return (name == "" ? "; fields of the file:" : ":") + s;
  if (name != "")
    return available ();
  for (const auto & v : vars)
    if (++n <= 5)
      s += "\n  " + v.name + ": " + v.refused;
  return s == "" ? "; the file has no field (observations are read by --geopoints[N].path)" : "; the file has no field on a regular lat/lon grid:" + s;
}

// Does the slice e match a term of a selector ? Throws on a wrong key or value
bool containerNetCDF::match (const entry_t & e, const std::string & key, const std::string & val) const
{
  const var_t & v = vars[e.var];

  if ((key == "shortName") || (key == "name"))
    return v.name == val;

  auto position = [&] ()
  {
    size_t pos = 0;
    long k = 0;
    try
      {
        k = std::stol (val, &pos);
      }
    catch (...)
      {
        pos = std::string::npos;
      }
    if ((pos != val.length ()) || (k < 1))
      throw std::runtime_error ("Wrong value in the selector " + key + "=" + val + ": a position from 1 is expected");
    return static_cast<size_t> (k);
  };

  for (size_t i = 0; i < v.dims.size (); i++)
    {
      const dim_t & d = dims[v.dims[i]];
      if ((d.role == role_t::LAT) || (d.role == role_t::LON))
        continue;
      if ((key != d.name) && (! ((key == "level") && (d.role == role_t::LEVEL))) 
       && (! ((key == "time") && (d.role == role_t::TIME))))
        continue;
      if ((d.role == role_t::LEVEL) && (! d.values.empty ()))
        {
          size_t pos = 0;
          double x = 0.0;
          try
            {
              x = std::stod (val, &pos);
            }
          catch (...)
            {
              pos = std::string::npos;
            }
          if (pos != val.length ())
            throw std::runtime_error ("Wrong value in the selector " + key + "=" + val + ": a number is expected");
          const double y = d.values[e.pos[i]];
          return std::abs (x - y) <= 1e-6 * std::max (std::abs (x), std::abs (y));
        }
      if ((d.role == role_t::TIME) && (val.find ('/') != std::string::npos))
        {
          OptionDate date;
          OptionDate::parse (&date, val);
          const time_t t = OptionDate::tFromDate (date);
          return (! d.dates.empty ()) && (std::abs (difftime (t, d.dates[e.pos[i]])) < 60.0);
        }
      return e.pos[i] + 1 == position ();
    }
  return false;
}

// Position in the dimensions of the variable v of the one which plays the part of d, a dimension
// of another file; -1 if there is none
int containerNetCDF::findDim (const var_t & v, const dim_t & d) const
{
  for (size_t i = 0; i < v.dims.size (); i++)
    {
      const dim_t & e = dims[v.dims[i]];
      if ((e.role == d.role) && ((d.role != role_t::OTHER) || (e.name == d.name)))
        return i;
    }
  return -1;
}

// Same variable, same level and same positions in the other dimensions. The times are those of the
// same date when the two files have dates in common, otherwise those of the same position : two
// forecasts can be compared
std::string containerNetCDF::diffExt (const Container & _other, const std::string & ext) const
{
  const containerNetCDF * other = dynamic_cast<const containerNetCDF *> (&_other);
  if (other == nullptr)
    return "";

  auto it = std::find_if (other->index.begin (), other->index.end (), [&ext] (const entry_t & e) { return e.ext == ext; });
  if (it == other->index.end ())
    return "";
  const entry_t & e1 = *it;
  const var_t & v1 = other->vars[e1.var];

  auto same = [&] (const entry_t & e2)
  {
    const var_t & v2 = vars[e2.var];
    if (v1.name != v2.name)
      return false;
    // A dimension which the other file does not have must have a single value
    for (int d : v2.dims)
      if ((dims[d].size > 1) && (other->findDim (v1, dims[d]) < 0))
        return false;
    for (size_t i = 0; i < v1.dims.size (); i++)
      {
        const dim_t & d1 = other->dims[v1.dims[i]];
        if ((d1.role == role_t::LAT) || (d1.role == role_t::LON))
          continue;
        const int k = findDim (v2, d1);
        if (k < 0)
          {
            if (d1.size > 1)
              return false;
            continue;
          }
        const dim_t & d2 = dims[v2.dims[k]];
        const size_t p1 = e1.pos[i], p2 = e2.pos[k];
        if ((d1.role == role_t::LEVEL) && (! d1.values.empty ()) && (! d2.values.empty ()))
          {
            double x1 = d1.values[p1], x2 = d2.values[p2];
            const double f1 = pressureFactor (d1.units), f2 = pressureFactor (d2.units);
            if ((f1 > 0.0) && (f2 > 0.0))
              {
                x1 *= f1;
                x2 *= f2;
              }
            else if (d1.units != d2.units)
              {
                return false;
              }
            if (std::abs (x1 - x2) > 1e-6 * std::max (std::abs (x1), std::abs (x2)))
              return false;
            continue;
          }
        if (d1.role == role_t::TIME)
          {
            const bool common = std::find_first_of (d1.dates.begin (), d1.dates.end (), 
                                                    d2.dates.begin (), d2.dates.end ()) != d1.dates.end ();
            if (common)
              {
                if (d1.dates[p1] != d2.dates[p2])
                  return false;
                continue;
              }
          }
        if (p1 != p2)
          return false;
      }
    return true;
  };

  for (const auto & e2 : index)
    if (same (e2))
      return e2.ext;
  return "";
}

// The slice of a selector; it must be the only one
const entry_t & containerNetCDF::select (const std::string & ext) const
{
  for (const auto & e : index)
    if (e.ext == ext)
      return e;

  // Terms key=value, or the name of a variable alone
  std::vector<std::pair<std::string,std::string>> terms;
  for (size_t i = 0; i < ext.length (); )
    {
      const size_t j = std::min (ext.find (',', i), ext.length ());
      const std::string t = ext.substr (i, j - i);
      const size_t p = t.find ('=');
      std::string key = p == std::string::npos ? "shortName" : t.substr (0, p),
                  val = p == std::string::npos ? t : t.substr (p + 1);
      if ((val.length () >= 2) && (val.front () == '"') && (val.back () == '"'))
        val = val.substr (1, val.length () - 2);
      if ((key == "") || (val == ""))
        throw std::runtime_error ("Malformed selector " + ext + " for " + getFile ());
      terms.push_back ({key, val});
      i = j + 1;
    }

  // A variable which exists, but cannot be drawn
  std::string name;
  for (const auto & t : terms)
    if ((t.first == "shortName") || (t.first == "name"))
      name = t.second;
  for (const auto & v : vars)
    if ((name == v.name) && (v.refused != ""))
      throw std::runtime_error ("Cannot draw " + v.name + " of " + getFile () + ": " + v.refused 
                              + "; only regular lat/lon grids are read");

  const entry_t * found = nullptr;
  int n = 0;
  for (const auto & e : index)
    if (std::all_of (terms.begin (), terms.end (), [&] (const std::pair<std::string,std::string> & t) 
                     { return match (e, t.first, t.second); }))
      {
        found = &e;
        n++;
      }

  if (n == 0)
    throw std::runtime_error ((ext == "" ? "No field" : "No match for " + ext) + " in file " + getFile () + available (name));
  if (n > 1)
    throw std::runtime_error (std::to_string (n) + " fields match " + getFile () + (ext == "" ? "" : "%" + ext)
                            + ", choose one with %NAME,KEY=VALUE,..." + available (name));
  return *found;
}

HandlePtr containerNetCDF::getHandleByExt (const std::string & ext)
{
  buildIndex ();
  const entry_t & e = select (ext);
  try
    {
      return read (e);
    }
  catch (const std::runtime_error & err)
    {
      throw std::runtime_error ("Cannot read " + vars[e.var].name + " of " + getFile () + ": " + err.what ());
    }
}

HandlePtr containerNetCDF::read (const entry_t & e)
{
  const dataset_t nc (getFile ());
  const var_t & v = vars[e.var];

  // Grid
  size_t ilat = 0, ilon = 0;
  std::vector<size_t> count (v.dims.size (), 1);
  for (size_t i = 0; i < v.dims.size (); i++)
    {
      const dim_t & d = dims[v.dims[i]];
      if (d.role == role_t::LAT)
        ilat = i;
      else if (d.role == role_t::LON)
        ilon = i;
      else 
        continue;
      count[i] = d.size;
    }
  const dim_t & lat = dims[v.dims[ilat]], & lon = dims[v.dims[ilon]];
  const grid_t g = makeGrid (getFile (), lat, nc.vector (lat.var, lat.size), 
                             lon, nc.vector (lon.var, lon.size), ! warned);
  warned = true;

  // Values
  std::vector<double> raw (lat.size * lon.size);
  check (nc_get_vara_double (nc.id, v.id, e.pos.data (), count.data (), raw.data ()), "values");

  // Missing values : in the units of the packed values
  nc_type type;
  check (nc_inq_vartype (nc.id, v.id, &type), "type");
  std::vector<double> missing = nc.numbers (v.id, "_FillValue");
  if (missing.empty ())
    switch (type)
      {
        case NC_SHORT:  missing.push_back (NC_FILL_SHORT);  break;
        case NC_INT:    missing.push_back (NC_FILL_INT);    break;
        case NC_FLOAT:  missing.push_back (NC_FILL_FLOAT);  break;
        case NC_DOUBLE: missing.push_back (NC_FILL_DOUBLE); break;
        default: break;
      }
  for (double x : nc.numbers (v.id, "missing_value"))
    missing.push_back (x);

  // Valid range : used when it has the type of the variable, otherwise its units are not certain
  double vmin = -std::numeric_limits<double>::infinity (), vmax = +std::numeric_limits<double>::infinity ();
  nc_type t = NC_NAT;
  std::vector<double> r = nc.numbers (v.id, "valid_range", &t);
  if ((r.size () == 2) && (t == type))
    {
      vmin = r[0];
      vmax = r[1];
    }
  r = nc.numbers (v.id, "valid_min", &t);
  if ((r.size () == 1) && (t == type))
    vmin = r[0];
  r = nc.numbers (v.id, "valid_max", &t);
  if ((r.size () == 1) && (t == type))
    vmax = r[0];

  const std::vector<double> s = nc.numbers (v.id, "scale_factor"), o = nc.numbers (v.id, "add_offset");
  const double scale = s.size () == 1 ? s[0] : 1.0, offset = o.size () == 1 ? o[0] : 0.0;

  const float NaN = std::numeric_limits<float>::quiet_NaN ();
  std::vector<double> val (g.Ni * g.Nj);
  float valmin = +std::numeric_limits<float>::max (), valmax = -std::numeric_limits<float>::max ();
#pragma omp parallel for reduction (min: valmin) reduction (max: valmax)
  for (size_t j = 0; j < g.Nj; j++)
    for (size_t i = 0; i < g.Ni; i++)
      {
        const size_t jf = g.northward ? g.Nj - 1 - j : j;
        const size_t in = g.westward ? lon.size - 1 - i : i;
        const double x = raw[ilat < ilon ? jf * lon.size + in : in * lat.size + jf];
        float y = static_cast<float> (x * scale + offset);
        if ((std::find (missing.begin (), missing.end (), x) != missing.end ()) || (x < vmin) || (x > vmax) 
         || (! std::isfinite (y)))
          {
            y = NaN;
          }
        else
          {
            valmin = std::min (valmin, y);
            valmax = std::max (valmax, y);
          }
        val[j*g.Ni+i] = y;
      }
  if (valmin > valmax)
    valmin = valmax = 0.0f;

  // A missing value out of the range
  float valmis = valmax + 1.0f + (valmax - valmin);
  if (! ((valmis > valmax) && std::isfinite (valmis)))
    valmis = valmax < 1e38f ? 3e38f : -3e38f;
  for (auto & x : val)
    if (std::isnan (x))
      x = valmis;

  // Message
  codes_handle * h = codes_grib_handle_new_from_samples (nullptr, "regular_ll_sfc_grib2");
  if (h == nullptr)
    throw std::runtime_error ("the sample regular_ll_sfc_grib2 of ecCodes is not available");
  HandlePtr ghp = std::make_shared<Handle> (h);

  auto setLong = [h] (const char * key, long x) { checkGrib (codes_set_long (h, key, x), key); };
  auto setDouble = [h] (const char * key, double x) { checkGrib (codes_set_double (h, key, x), key); };
  auto setString = [h] (const char * key, const std::string & x) 
  { 
    size_t len = x.length ();
    return codes_set_string (h, key, x.c_str (), &len);
  };

  setLong ("Ni", g.Ni);
  setLong ("Nj", g.Nj);
  setDouble ("latitudeOfFirstGridPointInDegrees",  g.lat1);
  setDouble ("latitudeOfLastGridPointInDegrees",   g.lat2);
  setDouble ("longitudeOfFirstGridPointInDegrees", g.lon1);
  setDouble ("longitudeOfLastGridPointInDegrees",  g.lon2);
  setDouble ("iDirectionIncrementInDegrees", (g.lon2 - g.lon1) / (g.Ni - 1));
  setDouble ("jDirectionIncrementInDegrees", (g.lat1 - g.lat2) / (g.Nj - 1));
  setLong ("uvRelativeToGrid", 0);

  // Level and date
  Handle::extra_t extra;
  extra.on = true;
  for (size_t i = 0; i < v.dims.size (); i++)
    {
      const dim_t & d = dims[v.dims[i]];
      if ((d.role == role_t::LEVEL) && (! d.values.empty ()))
        {
          const double x = d.values[e.pos[i]], p = x * pressureFactor (d.units);
          extra.level = x;
          extra.typeOfLevel = d.name;
          if (p > 0.0)
            {
              const bool hpa = std::abs (p / 100.0 - std::round (p / 100.0)) < 1e-6;
              extra.typeOfLevel = hpa ? "isobaricInhPa" : "isobaricInPa";
              extra.level = hpa ? std::round (p / 100.0) : p;
              checkGrib (setString ("typeOfLevel", extra.typeOfLevel), "typeOfLevel");
              setLong ("level", std::lround (extra.level));
            }
          else if (among (d.units, {"m", "metre", "meter", "metres", "meters"}) && (d.positive != "down"))
            {
              if (d.standard == "height")
                extra.typeOfLevel = "heightAboveGround";
              else if (d.standard == "altitude")
                extra.typeOfLevel = "heightAboveSea";
            }
        }
      if ((d.role == role_t::TIME) && (! d.dates.empty ()))
        {
          struct tm tm;
          gmtime_r (&d.dates[e.pos[i]], &tm);
          setLong ("dataDate", (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday);
          setLong ("dataTime", tm.tm_hour * 100 + tm.tm_min);
          extra.date = true;
        }
    }

  // Parameter : known only when its units are those of the file, since the palettes depend on it
  extra.name = v.name;
  extra.units = nc.text (v.id, "units");
  bool known = false;
  for (const auto & name : gribNames (v.name, nc.text (v.id, "standard_name")))
    {
      if (setString ("shortName", name) != 0)
        continue;
      const std::string units = gribString (h, "units");
      known = (gribString (h, "shortName") == name) && sameUnits (units, extra.units);
      if (known)
        {
          extra.name = name;
          extra.units = units;
          break;
        }
    }
  if (! known)
    for (const char * key : {"discipline", "parameterCategory", "parameterNumber"})
      setLong (key, 255);
  // Height of the parameter (2 m, 10 m), unless the file has levels
  if (extra.typeOfLevel == "")
    {
      extra.typeOfLevel = known ? gribString (h, "typeOfLevel") : "";
      long level = 0;
      if (known && (codes_get_long (h, "level", &level) == 0))
        extra.level = level;
    }

  checkGrib (setString ("packingType", "grid_ieee"), "packingType");
  checkGrib (codes_set_double_array (h, "values", val.data (), val.size ()), "values");
  setDouble ("missingValue", valmis);

  ghp->setExtra (extra);
  return ghp;
}

}

Container * createContainerNetCDF (const std::string & file)
{
  return new containerNetCDF (file);
}

}
