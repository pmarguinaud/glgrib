#pragma once

#include "glGrib/Geometry.h"
#include "glGrib/Buffer.h"
#include "glGrib/View.h"

#include <functional>
#include <string>
#include <vector>

namespace glGrib
{

// Grid points where something is drawn (values, symbols) : an even density on the screen, or one
// row and one point in step. Only those in the window are kept; they are chosen again when the
// view changes
class GridPoints
{
public:
  struct options
  {
    float density = 15.0f;             // Points over the height of the window
    int step = 0;                      // 0 : from the density
    float margin = 0.0f;               // Points outside of the window still kept (fraction of its height)
    std::string what;                  // For the warning : "grid values", "values.step"
    std::string name;
    std::function<bool (float)> keep;  // Values kept
  };
  void setup (const options &, const_GeometryPtr, const BufferPtr<float> &, float valmis);
  // True when the points are not those of the previous call
  bool choose (const View &);
  // The next choose returns true
  void reset () { chosen.done = false; }
  size_t size () const { return chosen.index.size (); }
  int index (size_t k) const { return chosen.index[k]; }
  // On the unit sphere
  const glm::vec3 & xyz (size_t k) const { return sampled.xyz[chosen.in[k]]; }

private:
  // Grid points kept by the density or the step, without the missing ones
  void sample (int npts, int step);
  // Points of the sample which are in the window
  std::vector<int> cull (const View &) const;

  options opts;
  const_GeometryPtr geometry;
  BufferPtr<float> data;
  float valmis = 0.0f;
  bool warned = false;

  // Sample (npts : points from pole to pole, or step) : indices, and positions on the unit sphere
  struct
  {
    int npts = -1, step = -1;
    std::vector<int> index;
    std::vector<glm::vec3> xyz;
  } sampled;

  // View of the points
  struct
  {
    bool done = false;
    glm::mat4 MVP = glm::mat4 (0.0f);
    int width = -1, height = -1;
    float lon = 0.0f, lat = 0.0f;
    std::vector<int> in;       // Rank in the sample
    std::vector<int> index;    // Grid point
  } chosen;
};

}
