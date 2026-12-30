#pragma once

#include "glGrib/Options.h"
#include "glGrib/Geometry.h"
#include "glGrib/Buffer.h"
#include "glGrib/String.h"
#include "glGrib/View.h"

#include <vector>

namespace glGrib
{

// Highs and lows of a field : a letter, the value, or both (the value under the letter)
class HiLo
{
public:
  void setup (const OptionsFieldHiLo &, const_GeometryPtr, const BufferPtr<float> &, float valmis);
  void render (const View &) const;
  void setScale (float);

private:
  // Highs or lows
  struct side_t
  {
    std::vector<int> points;       // In the order of the grid
    String3D<0,1> letters, values;
  };

  void setupSide (side_t *, const OptionsFieldHiLo &, const OptionsHiLoSide &, const_GeometryPtr, 
                  const BufferPtr<float> &);
  void collide (const View &) const;

  side_t hi, lo;

  // Collisions are handled here, not by the strings : a letter and its value are hidden
  // together, and highs and lows do not overlap
  bool collision = false;
  float scale = 1.0f;
  LabelCollision::labels_t labels;    // All the highs and lows, in the order of the grid
  std::vector<int> rank_hi, rank_lo;  // Rank of each high, of each low among them

  mutable LabelCollision last;        // Result for the last view
};

}
