#pragma once

#include "glGrib/View.h"

#include <glm/glm.hpp>
#include <vector>

namespace glGrib
{

// Labels of points of the sphere which would overlap on the screen : the ones of higher priority
// (larger value; by default, the first ones) are kept
class LabelCollision
{
public:
  struct labels_t
  {
    void resize (size_t n)
    {
      X.assign (n, 0.0f); Y.assign (n, 0.0f); Z.assign (n, 0.0f); A.assign (n, 0.0f);
      box.assign (4 * n, 0.0f);
      empty.assign (n, true);
    }
    size_t size () const { return empty.size (); }
    std::vector<float> X, Y, Z, A;    // Anchors and angles (degrees)
    std::vector<float> box;           // Relative to the anchor (window height) : x0, y0, x1, y1
    std::vector<bool> empty;          // No text : never shown
    std::vector<float> priority;
  };

  // The result is not copied : the strings of a copy are all visible
  LabelCollision () = default;
  LabelCollision (const LabelCollision &) {}
  LabelCollision & operator= (const LabelCollision &) { reset (); return *this; }
  void reset () { visible.clear (); }

  // The view did not change since the last update
  bool isUpToDate (const View &) const;
  // Choose the labels to show ; the anchors are multiplied by scale ; margin : pixels kept free 
  // around each label
  void update (const View &, const labels_t &, float scale, float margin);
  const std::vector<bool> & getVisible () const { return visible; }

private:
  std::vector<bool> visible;   // Result for the last view
  glm::mat4 MVP = glm::mat4 (0.0f);
  int width = 0, height = 0;   // Last view
};

}
