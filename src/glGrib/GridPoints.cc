#include "glGrib/GridPoints.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace glGrib
{

namespace
{

// More points than this in the window cannot be read : the step is increased
const size_t maxPoints = 20000;

}

void GridPoints::setup (const options & o, const_GeometryPtr g, const BufferPtr<float> & d, float v)
{
  opts = o;
  geometry = g;
  data = d;
  valmis = v;
  sampled.npts = sampled.step = -1;
  chosen.done = false;
  warned = false;
}

void GridPoints::sample (int npts, int step)
{
  if ((npts == sampled.npts) && (step == sampled.step))
    return;

  std::vector<int> kept;
  if (step > 0)
    geometry->sampleStep (kept, step);
  else
    geometry->sample (kept, npts);

  sampled.npts = npts;
  sampled.step = step;
  sampled.index.clear ();

  for (int i : kept)
    {
      const float v = data[i];
      if ((v == valmis) || (! std::isfinite (v)))
        continue;
      if (! opts.keep (v))
        continue;
      sampled.index.push_back (i);
    }

  const int n = sampled.index.size ();
  sampled.xyz.resize (n);

#pragma omp parallel for
  for (int j = 0; j < n; j++)
    {
      float lon, lat;
      geometry->index2latlon (sampled.index[j], &lat, &lon);
      sampled.xyz[j] = lonlat2xyz (lon, lat);
    }
}

std::vector<int> GridPoints::cull (const View & view) const
{
  const int n = sampled.index.size ();
  const float width = view.getWidth (), height = view.getHeight ();
  // A symbol or a label may be seen when its point is just outside of the window
  const float margin = opts.margin * height;

  std::vector<char> in (n, 0);

#pragma omp parallel for
  for (int j = 0; j < n; j++)
    {
      const glm::vec3 & xyz = sampled.xyz[j];
      if (! view.isOnVisibleSide (xyz))
        continue;
      float x, y;
      view.getScreenCoordsFromXYZ (&x, &y, xyz);
      in[j] = (x > -margin) && (y > -margin) && (x < width + margin) && (y < height + margin);
    }

  std::vector<int> index;
  for (int j = 0; j < n; j++)
    if (in[j])
      index.push_back (j);

  return index;
}

bool GridPoints::choose (const View & view)
{
  const OptionsView & o = view.getOptions ();

  if (chosen.done && (chosen.MVP == view.getMVP ()) && (chosen.width == view.getWidth ()) 
   && (chosen.height == view.getHeight ()) && (chosen.lon == static_cast<float> (o.lon)) && (chosen.lat == static_cast<float> (o.lat)))
    return false;

  // Height of the window (radians), and points from pole to pole for opts.density points over it
  const float h = o.distance * deg2rad * o.fov;
  const int npts = std::max (1.0f, std::min (1.0e6f, static_cast<float> (pi) * opts.density / h));

  int step = opts.step;
  std::vector<int> in;
  while (true)
    {
      sample (step > 0 ? 0 : npts, step);
      in = cull (view);
      if (in.size () <= maxPoints)
        break;
      step = std::max (1, 2 * step);
    }

  if ((step != opts.step) && (! warned))
    {
      std::cerr << "Warning: too many " << opts.what << " in the window; " << opts.name 
                << " is raised to " << step << std::endl;
      warned = true;
    }

  std::vector<int> index (in.size ());
  for (size_t k = 0; k < in.size (); k++)
    index[k] = sampled.index[in[k]];

  const bool changed = (! chosen.done) || (index != chosen.index);

  chosen.done = true;
  chosen.MVP = view.getMVP ();
  chosen.width = view.getWidth ();
  chosen.height = view.getHeight ();
  chosen.lon = o.lon;
  chosen.lat = o.lat;
  chosen.in = in;
  chosen.index = index;

  return changed;
}

}
