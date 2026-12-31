#pragma once

#include "glGrib/FieldMetadata.h"
#include "glGrib/Options.h"

#include <string>

namespace glGrib
{

// The same units under two names (m2 s-2, m**2 s**-2)
bool sameUnits (const std::string &, const std::string &);

// Conversion of the values of a field from the units of the file : v * scale + offset
class UnitConversion
{
public:
  UnitConversion () = default;
  // Conversion asked by the options (units.*) for this field ; the difference of two fields has
  // no offset. Throws std::runtime_error when the units are unknown, or do not match
  UnitConversion (const OptionsUnits &, const FieldMetadata &, bool diff);

  bool identity () const { return (scale == 1.0) && (offset == 0.0); }
  float apply (float v) const { return static_cast<float> (v * scale + offset); }
  float revert (float v) const { return static_cast<float> ((v - offset) / scale); }

  // Units, range and conversion of the metadata ; the missing value is left
  void apply (FieldMetadata *) const;

  double scale = 1.0, offset = 0.0;
  std::string units;       // New units ; empty : those of the file
};

}
