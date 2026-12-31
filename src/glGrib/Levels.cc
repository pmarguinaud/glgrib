#include "glGrib/Levels.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <stdexcept>

namespace glGrib
{

namespace
{

const int max_levels = 1000;

}

void Levels::setInterval (double interval, double reference, float min, float max, 
                          bool hasmin, bool hasmax, const std::string & name)
{
  regular = true;

  // Also when the field has no value
  if (! (min <= max))
    return;

  // The limits given by the user are levels if they fall on the interval; the extreme values of the 
  // field are not, since a contour there would follow the noise of a flat area
  const double eps = 1e-4;
  const double k0 = std::ceil ((min - reference) / interval - eps);
  const double k1 = std::floor ((max - reference) / interval + eps);

  if (! (k1 - k0 < max_levels) || (std::abs (k0) > 1e9) || (std::abs (k1) > 1e9))
    {
      std::ostringstream str;
      str << name << ".interval " << interval << " is too small for values between " << min << " and " << max
          << " (" << max_levels << " levels at most)";
      throw std::runtime_error (str.str ());
    }

  for (int k = static_cast<int> (k0); k <= static_cast<int> (k1); k++)
    {
      const float level = static_cast<float> (reference + k * interval);
      if (((! hasmin) && (level <= min)) || ((! hasmax) && (level >= max)))
        continue;
      values.push_back (level);
      ranks.push_back (k);
    }
}

void Levels::setRanks (float reference)
{
  const std::set<float> sorted (values.begin (), values.end ());
  auto rank = [&sorted] (float v) { return static_cast<int> (std::distance (sorted.begin (), sorted.find (v))); };
  const int rank0 = sorted.count (reference) ? rank (reference) : 0;
  for (float v : values)
    ranks.push_back (rank (v) - rank0);
}

size_t Levels::getItem (size_t i, size_t size) const
{
  if ((! regular) || (size == 0))
    return std::min (i, size);
  const int n = static_cast<int> (size);
  return static_cast<size_t> (((ranks[i] % n) + n) % n);
}

}
