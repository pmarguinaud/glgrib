#pragma once

#include "glGrib/Options.h"
#include "glGrib/Geometry.h"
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
  // Grid points kept by the density or the step, without the missing ones
  void sample (int npts, int step) const;
  // Points of the sample which are in the window
  std::vector<int> cull (const View &) const;
  void choose (const View &) const;
  std::string format (float) const;

  OptionsFieldValues opts;
  const_GeometryPtr geometry;
  BufferPtr<float> data;
  float valmis = 0.0f;
  float scale = 1.0f;
  bool ready = false;

  // Sample (npts : points from pole to pole, or step) : indices, and positions on the unit sphere
  mutable struct
  {
    int npts = -1, step = -1;
    std::vector<int> index;
    std::vector<glm::vec3> xyz;
  } sampled;

  // View of the labels
  mutable struct
  {
    bool done = false;
    glm::mat4 MVP = glm::mat4 (0.0f);
    int width = -1, height = -1;
    float lon = 0.0f, lat = 0.0f;
    std::vector<int> index;
  } chosen;

  mutable bool warned = false;
  mutable std::shared_ptr<String3D<0,0>> labels, markers;
};

}
