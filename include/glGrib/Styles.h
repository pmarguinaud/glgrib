#pragma once

#include "glGrib/FieldMetadata.h"
#include "glGrib/Options.h"

#include <string>
#include <vector>

namespace glGrib
{

// Ready-made styles by parameter : styles.json of the user (~/.glGribrc), then the installed one.
// The format is described in the manual (user, chapter 9)

class Styles
{
public:
  class style_t
  {
  public:
    std::string name;
    std::string units;             // Units of the values below ; empty : those of the file
    std::string file_units;        // Units of the file when it does not give them
    std::vector<float> levels;     // Limits of the classes
    std::vector<std::string> colors;
    std::string palette;           // Options of the palette, without colors
    std::string options;           // Other options of the field, for the whole style
  };

  // Throws std::runtime_error when a file is not valid
  Styles ();

  // Style of a parameter whose units can be converted to those of the style, or nullptr
  // vector : speed of a wind given by its components
  const style_t * find (const FieldMetadata &, bool vector) const;
  const style_t * find (const std::string &) const;
  std::vector<std::string> getNames () const;

  // Options of the palette (--palette.*), and of the whole style
  static std::string getPalette (const style_t &);
  static std::string getOptions (const style_t &);
  // Metadata with the units of the file : file_units when it does not give them, or when the field 
  // is known by its FA name (the GRIB2 parameter of some FA fields is that of another quantity)
  FieldMetadata withUnits (const style_t &, const FieldMetadata &) const;

private:
  // Conditions : a parameter in one of the lists, and all the others
  class rule_t
  {
  public:
    std::string style;
    std::vector<std::string> fa, shortName, grib2;   // grib2 : discipline/category/number
    std::vector<long> paramId;
    std::vector<std::string> typeOfLevel;
    bool haslevel = false, hasperiod = false, hasstep = false, vector = false;
    double level[2] = {0.0, 0.0}, period[2] = {0.0, 0.0}, step[2] = {0.0, 0.0};
    bool match (const FieldMetadata &, bool) const;
    bool matchName (const std::string &) const;   // FA name
  };

  void read (const std::string &);

  std::vector<style_t> styles;
  std::vector<rule_t> rules;
};

}
