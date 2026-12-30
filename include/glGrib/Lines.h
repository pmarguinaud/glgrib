#pragma once

#include "glGrib/LineStrips.h"
#include "glGrib/Options.h"
#include "glGrib/LonLatDomain.h"
#include "glGrib/LonLatSelection.h"
#include <future>
#include <string>
#include <utility>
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

// A line layer (coast, borders, rivers, departements, lines of a file); its options are kept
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
  // Reads in the background (NP14 E) : with setAsync (true), setup starts the read on another
  // thread and returns at once; the current lines are drawn until collect swaps the new ones in
  void setAsync (bool a) { async = a; }
  // Main thread (OpenGL context current) : upload the lines of the latest read if it has 
  // finished (wait : wait for the reads running first); the results of older reads are dropped.
  // Returns true if new lines were uploaded
  bool collect (bool wait = false);
  // A read has finished and waits for collect
  bool hasReadDone () const;
  // No read running, and the lines drawn are not those of the state of auto (a copy of
  // the layer made while a read was running : the copy does not get its result)
  bool isStale () const { return pending.list.empty () && (drawnstate != autostate); }
  // A read for the state of auto could not start : do not try again for this state
  void dropState () { drawnstate = autostate; }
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
  // Format of the file : gshhg, shapeline, geojson or text
  std::string getFormat () const;
  bool isShapefile () const;
private:
  const bool & getVisibleRef () const override
  {
    return getLinesOptions ().visible.on;
  }
  LonLatBox fieldbox;
  LinesAuto autostate;
  LinesAuto drawnstate;  // State of auto of the lines drawn (or of the last read that failed)
  OptionsLines ropts;

  // What a reader needs, copied : the thread does not touch the layer
  class request_t
  {
  public:
    OptionsLines ropts;
    std::string path, selector, format;
    std::vector<unsigned int> mask, code;
    std::vector<std::string> extra;
  };
  class read_t
  {
  public:
    std::vector<float> lonlat;
    std::vector<unsigned int> ind;
    double read_ms = 0.0;
  };
  static read_t read (const request_t &);
  void upload (const read_t &, bool background);

  // Reads running, with their number; a copy of the layer starts without any (a std::future 
  // is not copyable, and the destruction of a future of std::async waits for its thread)
  class pending_t
  {
  public:
    pending_t () = default;
    pending_t (const pending_t &) {}
    pending_t & operator= (const pending_t &) { list.clear (); return *this; }
    std::vector<std::pair<int,std::future<read_t>>> list;
  };
  pending_t pending;
  int generation = 0;  // Number of the latest read started
  bool async = false;
};


}
