#pragma once

#include <string>
#include <vector>

namespace glGrib
{

// Levels of the contours and of the filled contours, from the options : a list, or an interval 
// from a reference level, or a number of levels between two limits

class Levels
{
public:
  std::vector<float> values;
  // Rank of each level counted from the reference level (negative below it); for a list or a number 
  // of levels, from the lowest level if the reference is not one of them
  std::vector<int> ranks;
  // Levels from an interval
  bool regular = false;

  // O : OptionsContour or OptionsIsofill; name : "contour" or "isofill", for the messages
  // Throws std::runtime_error when the interval gives too many levels
  template <typename O>
  Levels (const O & o, float valmin, float valmax, const std::string & name)
  {
    const bool hasmin = o.min != O::defaultMin (), hasmax = o.max != O::defaultMax ();
    const float min = hasmin ? o.min : valmin, max = hasmax ? o.max : valmax;
    if (o.levels.size () > 0)
      values = o.levels;
    else if (o.interval > 0.0f)
      setInterval (o.interval, o.reference, min, max, hasmin, hasmax, name);
    else
      for (int i = 0; i < o.number; i++)
        values.push_back (min + (i + 1) * (max - min) / (o.number + 1));
    if (! regular)
      setRanks (o.reference);
  }

  // Item of a list of the options for level i : one per level, repeated from the reference level 
  // if the levels come from an interval. Returns size when the list has no item for this level.
  size_t getItem (size_t i, size_t size) const;

private:
  void setInterval (double, double, float, float, bool, bool, const std::string &);
  void setRanks (float);
};

}
