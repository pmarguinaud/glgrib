#pragma once

#include "glGrib/Options.h"
#include "glGrib/FillClasses.h"
#include "glGrib/GridPoints.h"
#include "glGrib/String.h"

#include <memory>
#include <vector>

namespace glGrib
{

// Symbols of the classes of an ISOFILL field, drawn at grid points
class GridSymbols
{
public:
  void setup (const OptionsIsofillSymbol &, const FillClasses &, const_GeometryPtr, const BufferPtr<float> &, float valmis);
  void render (const View &) const;
  void setScale (float);

private:
  void choose (const View &) const;

  FillClasses classes;
  BufferPtr<float> data;
  float scale = 1.0f;
  bool ready = false;

  mutable GridPoints points;
  mutable std::vector<std::shared_ptr<String3D<0,0>>> strings;   // One per class with points
};

}
