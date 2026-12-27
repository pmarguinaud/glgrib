#pragma once

#include "glGrib/Options.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace glGrib
{

// The box of the lines (lonmin, lonmax, latmin, latmax) is LonLatSelection
// (LonLatSelection.h), which also skips records at read time (overlaps)

// The lat/lon box of the points of a grid (degrees), for --*.lines.fit.on :
// longitudes lonmin .. lonmin + width (lonmin in [-180, 180), width < 360) or all
// longitudes, latitudes latmin .. latmax; not on means no restriction (a global
// grid, or no grid at all)
class LonLatBox
{
public:
  bool on = false;
  bool alllon = false;
  float lonmin = 0.0f, width = 0.0f, latmin = 0.0f, latmax = 0.0f;

  bool operator== (const LonLatBox & b) const
  {
    if (on != b.on)
      return false;
    if (! on)
      return true;
    return (alllon == b.alllon) && (latmin == b.latmin) && (latmax == b.latmax)
        && (alllon || ((lonmin == b.lonmin) && (width == b.width)));
  }
  bool operator!= (const LonLatBox & b) const
  {
    return ! (*this == b);
  }

  // Box of points (degrees); the arc of longitudes is the complement of the
  // largest gap between the sorted longitudes : the points must be dense enough
  // (the boundary of a grid without a pole inside is enough). A gap of less than
  // 5 degrees means all longitudes; a pole inside the grid means all longitudes
  // and a latitude limit of 90
  static LonLatBox fromPoints (std::vector<float> lon, const std::vector<float> & lat,
                               bool npole = false, bool spole = false)
  {
    LonLatBox box;
    if (lon.size () == 0)
      return box;

    box.on = true;
    box.latmin = *std::min_element (lat.begin (), lat.end ());
    box.latmax = *std::max_element (lat.begin (), lat.end ());
    if (npole)
      box.latmax = 90.0f;
    if (spole)
      box.latmin = -90.0f;

    for (auto & l : lon)
      l = norm180 (l);
    std::sort (lon.begin (), lon.end ());

    // Largest gap, the one across 180 included
    float gap = lon.front () + 360.0f - lon.back (), west = lon.front ();
    for (size_t i = 1; i < lon.size (); i++)
      if (lon[i] - lon[i-1] > gap)
        {
          gap = lon[i] - lon[i-1];
          west = lon[i];
        }

    if (npole || spole || (gap < 5.0f))
      box.alllon = true;
    else
      {
        box.lonmin = west;
        box.width = 360.0f - gap;
      }

    box.check ();
    return box;
  }

  // Lat/lon band or arc, from the bounds of a regular grid
  static LonLatBox fromBounds (float lonmin, float width, float latmin, float latmax, bool alllon)
  {
    LonLatBox box;
    box.on = true;
    box.alllon = alllon || (width >= 355.0f);
    box.lonmin = box.alllon ? 0.0f : norm180 (lonmin);
    box.width = box.alllon ? 0.0f : width;
    box.latmin = std::min (latmin, latmax);
    box.latmax = std::max (latmin, latmax);
    box.check ();
    return box;
  }

  // Smallest box holding this box and b
  void merge (const LonLatBox & b)
  {
    if ((! on) || (! b.on))
      {
        on = false;
        return;
      }
    latmin = std::min (latmin, b.latmin);
    latmax = std::max (latmax, b.latmax);
    if (alllon || b.alllon)
      alllon = true;
    else
      {
        // The arc holding both starts at lonmin or at b.lonmin
        float da = norm360 (b.lonmin - lonmin), db = norm360 (lonmin - b.lonmin);
        float wa = std::max (width, da + b.width), wb = std::max (b.width, db + width);
        if (wb < wa)
          {
            lonmin = b.lonmin;
            wa = wb;
          }
        width = wa;
        alllon = width >= 355.0f;
      }
    check ();
  }

  // Does this box hold the box b ? A box that is not on holds every box
  bool contains (const LonLatBox & b) const
  {
    if (! on)
      return true;
    if (! b.on)
      return false;
    if ((b.latmin < latmin) || (b.latmax > latmax))
      return false;
    if (alllon)
      return true;
    if (b.alllon)
      return false;
    return norm360 (b.lonmin - lonmin) + b.width <= width;
  }

  // Intersection of this box and b; a box that is not on is no restriction. When the
  // longitude arcs meet in two pieces, or not at all, the result is this box (the reader
  // then reads more than needed, never less)
  LonLatBox intersect (const LonLatBox & b) const
  {
    if (! b.on)
      return *this;
    if (! on)
      return b;
    LonLatBox r = *this;
    r.latmin = std::max (latmin, b.latmin);
    r.latmax = std::min (latmax, b.latmax);
    if (r.latmin > r.latmax)
      return *this;
    if (alllon && b.alllon)
      r.alllon = true;
    else if (alllon || b.alllon)
      {
        const LonLatBox & a = alllon ? b : *this;
        r.alllon = false;
        r.lonmin = a.lonmin;
        r.width = a.width;
      }
    else
      {
        // Start of b in the arc of this box, start of this box in the arc of b
        const float db = norm360 (b.lonmin - lonmin), da = norm360 (lonmin - b.lonmin);
        const bool bin = db <= width, ain = da <= b.width;
        if (bin && ain && (db == 0.0f))
          {
            r.width = std::min (width, b.width);   // Same start
            r.check ();
            return r;
          }
        if (bin && ain)
          return *this;           // Two pieces (arcs covering opposite sides)
        if (bin)
          {
            r.lonmin = b.lonmin;
            r.width = std::min (b.width, width - db);
          }
        else if (ain)
          {
            r.lonmin = lonmin;
            r.width = std::min (width, b.width - da);
          }
        else
          return *this;           // No common longitude
        r.alllon = false;
      }
    r.check ();
    return r;
  }

  // This box widened by margin (degrees)
  LonLatBox widen (float margin) const
  {
    LonLatBox b = *this;
    if (! on)
      return b;
    b.latmin = std::max (-90.0f, latmin - margin);
    b.latmax = std::min (90.0f, latmax + margin);
    if ((! alllon) && (width + 2.0f * margin >= 355.0f))
      b.alllon = true;
    if (! b.alllon)
      {
        b.lonmin = norm180 (lonmin - margin);
        b.width = width + 2.0f * margin;
      }
    b.check ();
    return b;
  }

  // Bounds of the domain of the lines, widened by margin (degrees)
  void apply (OptionsLines * opts, float margin) const
  {
    if (! on)
      return;
    float south = std::max (-90.0f, latmin - margin), north = std::min (90.0f, latmax + margin);
    bool all = alllon || (width + 2.0f * margin >= 360.0f);
    if (all && (south <= -90.0f) && (north >= 90.0f))
      return;
    opts->latmin = south;
    opts->latmax = north;
    opts->lonmin = all ? -180.0f : lonmin - margin;
    opts->lonmax = all ?  180.0f : lonmin + width + margin;
  }
private:
  static float norm180 (float l)
  {
    while (l < -180.0f)
      l += 360.0f;
    while (l >= 180.0f)
      l -= 360.0f;
    return l;
  }
  static float norm360 (float l)
  {
    while (l < 0.0f)
      l += 360.0f;
    while (l >= 360.0f)
      l -= 360.0f;
    return l;
  }
  // A box covering the whole globe is no restriction
  void check ()
  {
    if (alllon)
      {
        lonmin = 0.0f;
        width = 0.0f;
        if ((latmin <= -90.0f) && (latmax >= 90.0f))
          on = false;
      }
  }
};

}
