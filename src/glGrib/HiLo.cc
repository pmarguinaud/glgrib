#include "glGrib/HiLo.h"
#include "glGrib/Font.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <set>
#include <string>

namespace glGrib
{

namespace
{

// Number of rings of neighbours of jglo0 (up to radius) without a value greater (lo = false)
// or smaller (lo = true) than the value of jglo0; on a plateau, an equal value at a point of
// smaller index counts as greater (smaller), so that one point of the plateau only can be a
// high (low). Missing points are crossed but not compared.
int hiloCount (const_GeometryPtr geometry, BufferPtr<float> data,
               int jglo0, int radius, bool lo, float valmis)
{
  std::vector<int> neigh;
  std::set<int> seen;
  
  seen.insert (jglo0);

  std::set<int> seen1, * s2 = &seen1, seen2, * s1 = &seen2;

  // s1 : last inserted values
  // s2 : values being inserted
  s1->insert (jglo0);

  const float v0 = data[jglo0];

  for (int j = 1; j <= radius; j++)
    {

      s2->clear ();

      for (std::set<int>::iterator it = s1->begin (); it != s1->end (); ++it)
        {
          int jglo1 = *it;
          geometry->getPointNeighbours (jglo1, &neigh);
          for (size_t i = 0; i < neigh.size (); i++)
            {
              int jglo2 = neigh[i];
              if (seen.find (jglo2) != seen.end ())
                continue;
              const float v2 = data[jglo2];
              if (v2 != valmis)
                {
                  if ((v2 == v0) && (jglo2 < jglo0))
                    return j-1;
                  if (lo ? (v2 < v0) : (v2 > v0))
                    return j-1;
                }
              s2->insert (jglo2);
            }
        }


      for (std::set<int>::iterator it = s2->begin (); it != s2->end (); ++it)
        seen.insert (*it);

      std::swap (s1, s2);
    }

  return radius;
}

}

void HiLo::setup (const OptionsFieldHiLo & opts, const_GeometryPtr geometry, 
                  const BufferPtr<float> & data, float valmis)
{
  *this = HiLo ();

  const int np = geometry->getNumberOfPoints ();
  const float radius = deg2rad * opts.radius;

  auto keep = [] (const OptionsHiLoSide & o, float v) { return o.on && (v >= o.min) && (v <= o.max); };

  // Each point (0, 'H', 'L'): the labels are then pushed in the order of the grid,
  // whatever the order of the threads (collisions hide the later of two labels)
  std::vector<char> label (np, 0);

#pragma omp parallel for
  for (int jglo = 0; jglo < np; jglo++)
    {
      const float v = data[jglo];
      if (v == valmis)
        continue;

      const bool khi = keep (opts.hi, v), klo = keep (opts.lo, v);
      if (! (khi || klo))
        continue;

      const float mesh = geometry->getLocalMeshSize (jglo);
      const int r = std::max (1, static_cast<int> (radius / mesh));

      // A point alone among missing ones is a high, and never a low
      if (khi && (hiloCount (geometry, data, jglo, r, false, valmis) >= r))
        label[jglo] = 'H';
      else if (klo && (hiloCount (geometry, data, jglo, r, true, valmis) >= r)
           && (khi || (hiloCount (geometry, data, jglo, r, false, valmis) < r)))
        label[jglo] = 'L';
    }

  int n = 0;
  for (int jglo = 0; jglo < np; jglo++)
    if (label[jglo])
      {
        const bool lhi = label[jglo] == 'H';
        (lhi ? hi : lo).points.push_back (jglo);
        (lhi ? rank_hi : rank_lo).push_back (n++);
      }

  collision = opts.collision.on;
  labels.resize (n);

  setupSide (&hi, opts, opts.hi, geometry, data);
  setupSide (&lo, opts, opts.lo, geometry, data);

  auto add = [this] (const side_t & side, const std::vector<int> & rank)
  {
    if (side.letters.isReady ())
      side.letters.addLabels (&labels, rank);
    if (side.values.isReady ())
      side.values.addLabels (&labels, rank);
  };
  add (hi, rank_hi);
  add (lo, rank_lo);
}

void HiLo::setupSide (side_t * side, const OptionsFieldHiLo & opts, const OptionsHiLoSide & o, 
                      const_GeometryPtr geometry, const BufferPtr<float> & data)
{
  const size_t n = side->points.size ();
  if (n == 0)
    return;

  std::vector<float> X (n), Y (n), Z (n), A (n, 0.0f);
  std::vector<std::string> V (n);
  for (size_t i = 0; i < n; i++)
    {
      float lon, lat;
      geometry->index2latlon (side->points[i], &lat, &lon);
      lonlat2xyz (lon, lat, &X[i], &Y[i], &Z[i]);
      V[i] = opts.format.print (data[side->points[i]]);
    }

  const bool letter = opts.type != "value", value = opts.type != "letter";
  FontPtr font = getGlGribFontPtr (opts.font);
  const float size = opts.font.bitmap.scale;

  auto style = [&] (String3D<0,1> * str)
  {
    // No colour : that of the font
    str->setForegroundColor (o.color.a == 0 ? opts.font.color.foreground : o.color);
    str->setBackgroundColor (opts.font.color.background);
    str->setHalo (opts.font.halo.width);
  };

  if (letter)
    {
      side->letters.setup (font, std::vector<std::string> (n, o.text), X, Y, Z, A, size, StringTypes::C);
      style (&side->letters);
    }

  if (value && letter)
    {
      // Under the letter, which stays centred on the point
      const float dy = - (0.5f * (1.0f - font->getPosBelow () - font->getPosAbove ()) 
                       + 0.15f * opts.value.size) * size;
      side->values.setup (font, V, X, Y, Z, A, opts.value.size * size, StringTypes::N, 0.0f, dy);
      style (&side->values);
    }
  else if (value)
    {
      side->values.setup (font, V, X, Y, Z, A, size, StringTypes::C);
      style (&side->values);
    }
}

void HiLo::setScale (float s)
{
  scale = s;
  for (auto side : {&hi, &lo})
    {
      side->letters.setScale (s);
      side->values.setScale (s);
    }
}

void HiLo::collide (const View & view) const
{
  // Only when the view changed
  if (last.isUpToDate (view))
    return;

  last.update (view, labels, scale, 1.0f);

  auto show = [this] (const side_t & side, const std::vector<int> & rank)
  {
    std::vector<bool> visible (rank.size ());
    for (size_t i = 0; i < rank.size (); i++)
      visible[i] = last.getVisible ()[rank[i]];
    if (side.letters.isReady ())
      side.letters.setVisibility (visible);
    if (side.values.isReady ())
      side.values.setVisibility (visible);
  };
  show (hi, rank_hi);
  show (lo, rank_lo);
}

void HiLo::render (const View & view) const
{
  if (collision)
    collide (view);

  for (auto side : {&hi, &lo})
    {
      side->letters.render (view, OptionsLight ());
      side->values.render (view, OptionsLight ());
    }
}

}
