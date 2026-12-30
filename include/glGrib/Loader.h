#pragma once

#include <string>
#include <list>
#include <memory>

#include <eccodes.h>
#include "glGrib/FieldMetadata.h"
#include "glGrib/Buffer.h"
#include "glGrib/Handle.h"
#include "glGrib/Geometry.h"
#include "glGrib/Options.h"
#include "glGrib/Container.h"

namespace glGrib
{

class Loader 
{
public:
  static void uv2nd (const_GeometryPtr,
                     const BufferPtr<float>, 
                     const BufferPtr<float>,
                     BufferPtr<float> &, 
                     BufferPtr<float> &,
                     const FieldMetadata &, 
                     const FieldMetadata &,
                     FieldMetadata &, 
                     FieldMetadata &);

  // What load reads : the paths of a field and its slot (a fraction interpolates two
  // slots); the paths hold ncomp components per slot (2 for vector fields, u then v),
  // comp is the one read; diff gives slot + 1 - slot; missing values (in the units of the file);
  // units of the values returned
  class Request
  {
  public:
    Request (const std::vector<OptionFieldRef> & _path, float _slot) : path (_path), slot (_slot) {}
    Request & setComponent (int _comp, int _ncomp) { comp = _comp; ncomp = _ncomp; return *this; }
    Request & setDiff (bool _diff) { diff = _diff; return *this; }
    Request & setMissing (const OptionsMissing & _missing) { missing = _missing; return *this; }
    Request & setUnits (const OptionsUnits & _units) { units = _units; return *this; }
    const std::vector<OptionFieldRef> & path;
    float slot = 0.0f;
    int ncomp = 1, comp = 0;
    bool diff = false;
    OptionsMissing missing;
    OptionsUnits units;
  };

  HandlePtr handleFromFile (const std::string &);
  void load (BufferPtr<float> *, const Request &, const OptionsGeometry &, FieldMetadata *);
  void load (BufferPtr<float> *, const OptionFieldRef &, const OptionsGeometry &, FieldMetadata *, const OptionsMissing & = OptionsMissing ());
  // Geometry of the u component of a slot, checked against the geometry of v
  GeometryPtr loadVectorGeometry (const std::vector<OptionFieldRef> &, const OptionsGeometry &, float);
  void setSize (size_t _size) { size = _size; }
private:
  // Values in the units of the file
  void loadFile (BufferPtr<float> *, const Request &, const OptionsGeometry &, FieldMetadata *);

  size_t size = 0;

  class entry_t
  {
  public:
    // Field reference, its file and the stamp of the file when the handle was read
    std::string file, path;
    FileStamp stamp;
    HandlePtr ghp;
  };

  typedef std::list<entry_t> cache_t;
  cache_t cache;
};

}
