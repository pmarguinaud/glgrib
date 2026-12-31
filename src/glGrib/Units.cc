#include "glGrib/Units.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <vector>

namespace glGrib
{

namespace
{

// Units which can be converted into each other have the same kind ; value in the first unit of
// the kind : v * factor + offset
struct unit_t
{
  std::string name;                    // As written in the options
  std::string kind;
  double factor, offset;
  std::vector<std::string> aliases;    // Other names ; those of ecCodes, without **
};

const double g = 9.80665;

const std::vector<unit_t> units =
{
  {"K",       "temperature",   1.0,          0.0,                    {"kelvin", "Kelvin", "degK"}},
  {"degC",    "temperature",   1.0,          273.15,                 {"C", "celsius", "°C", "degree_C", "degrees_C", "degree_Celsius", "degrees_Celsius"}},
  {"degF",    "temperature",   5.0 / 9.0,    459.67 * 5.0 / 9.0,     {"F", "°F"}},
  {"Pa",      "pressure",      1.0,          0.0,                    {}},
  {"hPa",     "pressure",      100.0,        0.0,                    {"mbar", "mb", "millibar", "millibars"}},
  {"kPa",     "pressure",      1000.0,       0.0,                    {}},
  // Heights (also of geopotential), water : kg m-2 is one millimetre
  {"m",       "length",        1.0,          0.0,                    {"gpm", "metre", "metres", "meter", "meters", "m of water equivalent", "m of water"}},
  {"dam",     "length",        10.0,         0.0,                    {"gpdm", "dagpm"}},
  {"km",      "length",        1000.0,       0.0,                    {}},
  {"cm",      "length",        0.01,         0.0,                    {}},
  {"mm",      "length",        0.001,        0.0,                    {"kg m-2"}},
  {"ft",      "length",        0.3048,       0.0,                    {}},
  {"m2/s2",   "length",        1.0 / g,      0.0,                    {"m2 s-2"}},
  {"m/s",     "speed",         1.0,          0.0,                    {"m s-1"}},
  {"km/h",    "speed",         1.0 / 3.6,    0.0,                    {"km h-1"}},
  {"kt",      "speed",         1852.0 / 3600, 0.0,                   {"knot", "knots"}},
  {"mph",     "speed",         0.44704,      0.0,                    {}},
  {"mm/s",    "water flux",    1.0,          0.0,                    {"kg m-2 s-1"}},
  {"mm/h",    "water flux",    1.0 / 3600.0, 0.0,                    {"kg m-2 h-1"}},
  {"mm/day",  "water flux",    1.0 / 86400.0, 0.0,                   {"kg m-2 day-1"}},
  {"kg/kg",   "mixing ratio",  1.0,          0.0,                    {"kg kg-1"}},
  {"g/kg",    "mixing ratio",  0.001,        0.0,                    {"g kg-1"}},
  {"1",       "fraction",      1.0,          0.0,                    {"(0 - 1)", "0-1", "proportion"}},
  {"%",       "fraction",      0.01,         0.0,                    {"percent"}},
  {"1/s",     "vorticity",     1.0,          0.0,                    {"s-1"}},
  {"1e-5/s",  "vorticity",     1.0e-5,       0.0,                    {"10-5 s-1"}},
  {"K m2/kg/s", "potential vorticity", 1.0,  0.0,                    {"K m2 kg-1 s-1"}},
  {"PVU",     "potential vorticity", 1.0e-6, 0.0,                    {"pvu"}},
};

const unit_t * findUnit (std::string name)
{
  // ecCodes : m**2 s**-2
  for (size_t i; (i = name.find ("**")) != std::string::npos; )
    name.erase (i, 2);
  for (const auto & u : units)
    if ((u.name == name) || (std::find (u.aliases.begin (), u.aliases.end (), name) != u.aliases.end ()))
      return &u;
  return nullptr;
}

bool contains (const std::string & s, const std::string & t)
{
  return s.find (t) != std::string::npos;
}

// Units of the file ; those of the usual FA fields when the file does not give them
std::string fileUnits (const FieldMetadata & meta)
{
  // Geopotential of a level (P50000GEOPOTENTI) : m2 s-2 in the FA files, even with the GRIB2
  // parameter of a height (gpm)
  if ((meta.CLNOMA.find ("GEOPOTENTI") == meta.CLNOMA.find_first_not_of ("0123456789", 1)) && contains (meta.CLNOMA, "GEOPOTENTI"))
    return "m2/s2";
  if ((meta.units != "") && (meta.units != "unknown") && (meta.units != "~"))
    return meta.units;
  if (contains (meta.CLNOMA, "GEOPOTENTIEL"))
    return "m2/s2";
  if (contains (meta.CLNOMA, "TEMPERATURE"))
    return "K";
  if (contains (meta.CLNOMA, "WIND"))
    return "m/s";
  return "";
}

// units.name auto : units generally used on the charts ; empty : those of the file
std::string usualUnits (const FieldMetadata & meta, const std::string & from)
{
  const unit_t * u = findUnit (from);
  if (u == nullptr)
    return "";
  if (u->name == "K")
    return "degC";
  if (u->name == "Pa")
    return "hPa";
  if (u->name == "kg/kg")
    return "g/kg";
  if (u->name == "1/s")
    return "1e-5/s";
  if (u->name == "K m2/kg/s")
    return "PVU";
  // Geopotential and its height, but neither the energies (m2 s-2) nor the other lengths
  if ((meta.shortName == "z") || (meta.shortName == "gh") || contains (meta.CLNOMA, "GEOPOTENTI"))
    return "dam";
  // Precipitation, evaporation and snow
  static const std::set<std::string> water = {"tp", "cp", "lsp", "sf", "csf", "lsf", "e", "ro", "sd", "smlt"};
  if ((u->name == "m") && (contains (from, "water") || (water.count (meta.shortName) > 0)))
    return "mm";
  return "";
}

}

bool sameUnits (const std::string & a, const std::string & b)
{
  const unit_t * u = findUnit (a);
  return (a == b) || ((u != nullptr) && (u == findUnit (b)));
}

UnitConversion::UnitConversion (const OptionsUnits & o, const FieldMetadata & meta, bool diff)
{
  if ((o.scale != 1.0f) || (o.offset != 0.0f))
    {
      // Given : the name is only a name
      if (! (o.scale > 0.0f))
        throw std::runtime_error ("units.scale must be greater than 0");
      if (o.name == "auto")
        throw std::runtime_error ("units.name auto cannot be used with units.scale or units.offset");
      scale = o.scale;
      offset = o.offset;
      units = o.name;
    }
  else if ((o.name != "") && (o.name != "file"))
    {
      const std::string from = fileUnits (meta);
      const std::string to = o.name == "auto" ? usualUnits (meta, from) : o.name;
      if (to == "")
        return;
      const unit_t * u1 = findUnit (from), * u2 = findUnit (to);
      if (u2 == nullptr)
        {
          std::string list;
          for (const auto & u : glGrib::units)
            list += " " + u.name;
          throw std::runtime_error ("Unknown units " + to + "; known units :" + list 
                                  + ", auto or file; for others, give units.scale and units.offset");
        }
      if ((u1 == nullptr) || (u1->kind != u2->kind))
        throw std::runtime_error ("Cannot convert " + meta.getName () + " from '" + from + "' to " + to 
                                + "; give units.scale and units.offset");
      scale = u1->factor / u2->factor;
      offset = (u1->offset - u2->offset) / u2->factor;
      units = u2->name;
    }

  if (diff)
    offset = 0.0;
}

void UnitConversion::apply (FieldMetadata * meta) const
{
  if (units != "")
    meta->units = units;
  if (identity ())
    return;
  meta->valmin = apply (meta->valmin);
  meta->valmax = apply (meta->valmax);
  meta->unitsScale = scale;
  meta->unitsOffset = offset;
}

}
