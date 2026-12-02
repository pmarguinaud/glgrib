#pragma once

#include "glGrib/Options.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>

namespace glGrib
{

// Plane projections map a unit vector p of the projection frame to map
// coordinates (X, Y) expressed in Earth radii; the same formulas are
// implemented in shaders/include/projection.h
class Projection
{
public:
  enum type
  {
    XYZ=0,
    POLAR_NORTH=1,
    POLAR_SOUTH=2,
    MERCATOR=3,
    LATLON=4
  };
  virtual ~Projection () {}
  virtual int getType () const = 0;
  virtual bool isPlane () const { return true; }
  // Cylindrical projections : the central meridian is the longitude of the
  // centre of the view, and the map is bounded in X by [-pi,pi]
  virtual bool isCylindrical () const { return false; }
  // Map coordinates of p; lonc is the central meridian (radians)
  virtual const glm::vec2 map (const glm::vec3 & p, float lonc) const = 0;
  // Inverse; returns false if (X, Y) is outside the map
  virtual bool unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const = 0;
  // Scale factor (map units per radian along the meridian) at p
  virtual float scale (const glm::vec3 & p) const = 0;
  static type typeFromString (std::string str);
};

class ProjectionXYZ : public Projection
{
public:
  int getType () const override { return Projection::XYZ; }
  bool isPlane () const override { return false; }
  const glm::vec2 map (const glm::vec3 &, float) const override { return glm::vec2 (0.0f, 0.0f); }
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override { return false; }
  float scale (const glm::vec3 &) const override { return 1.0f; }
  // 3D : intersection of the line (xa, xb) with the unit sphere
  int unproject (const glm::vec3 & xa, const glm::vec3 & xb, glm::vec3 * xyz) const;
};

class ProjectionLatLon : public Projection
{
public:
  int getType () const override { return Projection::LATLON; }
  bool isCylindrical () const override { return true; }
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override { return 1.0f; }
};

class ProjectionMercator : public Projection
{
public:
  int getType () const override { return Projection::MERCATOR; }
  bool isCylindrical () const override { return true; }
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override;
};

class ProjectionPolar : public Projection
{
public:
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override;
private:
  // +1 : North, -1 : South
  virtual float sign () const = 0;
};

class ProjectionPolarNorth : public ProjectionPolar
{
public:
  int getType () const override { return Projection::POLAR_NORTH; }
private:
  float sign () const override { return +1.0f; }
};

class ProjectionPolarSouth : public ProjectionPolar
{
public:
  int getType () const override { return Projection::POLAR_SOUTH; }
private:
  float sign () const override { return -1.0f; }
};

class ProjectionSet
{
public:
  ProjectionSet ()
  {
    setup ();
  }
  ProjectionSet (const ProjectionSet & ps)
  {
    setup ();
    current_ = ps.current_;
  }
  ProjectionSet & operator= (const ProjectionSet & ps)
  {
    if (this != &ps)
      {
       setup ();
       current_ = ps.current_;
      }
    return *this;
  }
  Projection * current () const
  {
    return proj[current_];
  }
  Projection * next ()
  {
    current_++; current_ %= nproj; return current ();
  }
  void setType (const Projection::type & type)
  {
    current_ = type;
  }
  virtual const std::string currentName () const
  {
 #define if_type(x) case Projection::x: return #x
     switch (current_)
       {
         if_type (XYZ);
         if_type (POLAR_NORTH);
         if_type (POLAR_SOUTH);
         if_type (MERCATOR);
         if_type (LATLON);
       }
#undef if_type
     return "";
  }
private:
  static const int nproj = 5;
  int current_ = Projection::XYZ;
  void setup ()
  {
     proj[Projection::XYZ        ] = &proj_xyz;
     proj[Projection::POLAR_NORTH] = &proj_polar_north;
     proj[Projection::POLAR_SOUTH] = &proj_polar_south;
     proj[Projection::MERCATOR   ] = &proj_mercator;
     proj[Projection::LATLON     ] = &proj_latlon;
  }
  Projection * proj[nproj];
  ProjectionXYZ         proj_xyz;
  ProjectionPolarNorth  proj_polar_north;
  ProjectionPolarSouth  proj_polar_south;
  ProjectionMercator    proj_mercator;
  ProjectionLatLon      proj_latlon;
};



}
