#pragma once

#include "glGrib/Polygon.h"
#include "glGrib/Options.h"
#include "glGrib/LonLatDomain.h"
#include <string>
#include <vector>

namespace glGrib
{

class Lines : public Polygon
{
public:
  void setup (const OptionsLines &, const std::vector<unsigned int> & = {0x00000000}, 
             const std::vector<unsigned int> & = {0x00000000});
  void render (const View &, const OptionsLight &) const override;
  void reSize (const View &) override {}
  const OptionsLines & getOptions () const { return opts; }
  // Box of the fields, used with --*.lines.fit.on; set it before setup
  void setFieldBox (const LonLatBox & box) { fieldbox = box; }
  const LonLatBox & getFieldBox () const { return fieldbox; }
  // Are the lines read in the box of the fields ? (fit on, no explicit bounds)
  bool fitsFieldBox () const
  {
    return opts.fit.on && (! LonLatDomain (opts).isOn ());
  }
private:
  const bool & getVisibleRef () const override
  {
    return opts.visible.on;
  }
  OptionsLines opts;
  LonLatBox fieldbox;
};


}
