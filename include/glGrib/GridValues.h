#pragma once

#include "glGrib/Options.h"
#include "glGrib/GridPoints.h"
#include "glGrib/Buffer.h"
#include "glGrib/String.h"
#include "glGrib/View.h"

#include <memory>
#include <string>
#include <vector>

namespace glGrib
{

// Values of a field written at grid points, with or without a marker. The points are chosen
// again when the view changes : only those in the window have a label
class GridValues
{
public:
  void setup (const OptionsFieldValues &, const_GeometryPtr, const BufferPtr<float> &, float valmis);
  void render (const View &) const;
  void setScale (float);
  bool isReady () const { return ready; }

private:
  void choose (const View &) const;
  std::string format (float) const;

  OptionsFieldValues opts;
  BufferPtr<float> data;
  float scale = 1.0f;
  bool ready = false;

  mutable GridPoints points;
  mutable std::shared_ptr<String3D<0,0>> labels, markers;
};

}
