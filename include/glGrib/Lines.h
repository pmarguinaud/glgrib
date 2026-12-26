#pragma once

#include "glGrib/LineStrips.h"
#include "glGrib/Options.h"
#include "glGrib/LonLatDomain.h"
#include "glGrib/LonLatSelection.h"
#include <string>
#include <vector>

namespace glGrib
{

// State of --*.lines.resolution auto, chosen by the scene from the view : the resolution 
// read (c l i h f; empty : auto off) and the box of the view read (not on : the whole globe)
class LinesAuto
{
public:
  std::string resolution;
  LonLatBox box;
  float kmpp = 0.0f;  // Size of a pixel at the centre of the view (km) when chosen; for the log
  bool operator== (const LinesAuto & a) const
  {
    return (resolution == a.resolution) && (box == a.box);
  }
  bool operator!= (const LinesAuto & a) const
  {
    return ! (*this == a);
  }
};

// A line layer (coast, borders, rivers, departements); its options are kept
// by the subclass only, and reached through getLinesOptions
class Lines : public LineStrips
{
public:
  void render (const View &, const OptionsLight &) const override;
  void reSize (const View &) override {}
  // Box of the fields, used with --*.lines.fit.on; set it before setup
  void setFieldBox (const LonLatBox & box) { fieldbox = box; }
  const LonLatBox & getFieldBox () const { return fieldbox; }
  // Are the lines read in the box of the fields ? (fit on, no explicit bounds)
  bool fitsFieldBox () const
  {
    const OptionsLines & opts = getLinesOptions ();
    return opts.fit.on && (! LonLatSelection (opts).isOn ());
  }
  float getScale () const override { return getLinesOptions ().scale; }
  // --*.lines.resolution auto : state chosen by the scene; set it before setup
  void setAuto (const LinesAuto & a) { autostate = a; }
  const LinesAuto & getAuto () const { return autostate; }
  bool isAuto () const { return getLinesOptions ().resolution == "auto"; }
  // Path with the resolution letter r (c l i h f) in place of the one of path (gshhs_X.b, 
  // wdb_borders_X.b, wdb_rivers_X.b, GSHHS_X_Ln.shp); empty if path has no resolution letter
  static std::string pathOfResolution (const std::string & path, char r);
  // Options given to the readers (path of the resolution, box) : set by prepare
  const OptionsLines & getReadOptions () const { return ropts; }
protected:
  // Compute the options of the readers from getLinesOptions (), the box of the fields
  // and the state of auto; the subclasses call it first in setup
  void prepare ();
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
  LonLatBox fieldbox;
  LinesAuto autostate;
  OptionsLines ropts;
};


}
