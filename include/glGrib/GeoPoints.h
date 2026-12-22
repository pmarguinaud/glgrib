#pragma once

#include "glGrib/Points.h"
#include "glGrib/View.h"
#include "glGrib/Options.h"
#include "glGrib/String.h"
#include <string>
#include <vector>
#include <memory>


namespace glGrib
{

class GeoPoints : public Points
{
public:
  void render (const View &, const OptionsLight &) const;
  void setup (const OptionsGeoPoints &);
  void update ();
  const OptionsGeoPoints & getOptions () const { return opts; }
  float getScale () const override { return opts.points.scale; }
  bool useColorBar () const { return true; }
  // Name, units, channel and level of the values
  const std::string & getTitle () const { return title; }
  GeoPoints * clone () const
  {
    GeoPoints * geopoint = new GeoPoints ();
    *geopoint = *this;
    return geopoint;
  }
private:
  OptionsGeoPoints opts;
  int time = 0;
  std::string title;
  std::shared_ptr<Points> rejectedPoints;  // qc : rejected observations, one colour
};


}
