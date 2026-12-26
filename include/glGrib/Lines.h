#pragma once

#include "glGrib/LineStrips.h"
#include "glGrib/Options.h"
#include <string>
#include <vector>

namespace glGrib
{

// A line layer (coast, borders, rivers, departements); its options are kept
// by the subclass only, and reached through getLinesOptions
class Lines : public LineStrips
{
public:
  void render (const View &, const OptionsLight &) const override;
  void reSize (const View &) override {}
  float getScale () const override { return getLinesOptions ().scale; }
protected:
  // Read the lines of getLinesOptions (); GSHHG records are kept if (flag & mask[i]) == code[i] for some i;
  // shapefiles : the shapes of the files of extra are added (same options, no selector)
  void setup (const std::vector<unsigned int> & = {0x00000000}, 
              const std::vector<unsigned int> & = {0x00000000},
              const std::vector<std::string> & extra = {});
  virtual const OptionsLines & getLinesOptions () const = 0;
  bool isShapefile () const;
private:
  const bool & getVisibleRef () const override
  {
    return getLinesOptions ().visible.on;
  }
};


}
