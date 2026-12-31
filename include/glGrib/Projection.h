#pragma once

#include "glGrib/Options.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <vector>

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
    LATLON=4,
    MOLLWEIDE=5,
    ROBINSON=6,
    COLLIGNON=7,
    BONNE=8,
    LAMBERT=9,
    LAMBERT_AZIMUTHAL=10
  };
  virtual ~Projection () {}
  virtual int getType () const = 0;
  virtual bool isPlane () const { return true; }
  // Maps where X is the longitude from the central meridian
  virtual bool isCylindrical () const { return false; }
  // Maps cut along the meridian opposite to the central one : they are drawn in
  // several passes (see View::setMVP)
  virtual bool isCut () const { return false; }
  // The central meridian is the longitude of the centre of the view (otherwise
  // that of the view when the projection was chosen)
  virtual bool followsView () const { return false; }
  // Maps with a cut : longitudes from the central meridian shown by a window
  // given by its corners; the range may be larger, but not smaller
  virtual void getLonRange (const glm::vec2 [4], float * dlonmin, float * dlonmax) const
  {
    *dlonmin = -1.0e+6f; *dlonmax = +1.0e+6f;
  }
  // Latitudes (radians) of the standard parallels, or of the centre; throws when they
  // do not give a map. adjust : use the closest valid latitudes instead
  virtual void setParallels (float, float, bool) {}
  // Parameters for the shaders
  const glm::vec4 & getParameters () const { return par; }
  void setParameters (const glm::vec4 & p) { par = p; }
  // Map coordinates of p; lonc is the central meridian (radians)
  virtual const glm::vec2 map (const glm::vec3 & p, float lonc) const = 0;
  // Inverse; returns false if (X, Y) is outside the map
  virtual bool unmap (const glm::vec2 & xy, float lonc, glm::vec3 * p) const = 0;
  // Scale factor (map units per radian along the meridian) at p
  virtual float scale (const glm::vec3 & p) const = 0;
  // Edge of the map, a closed line. latmax : largest latitude of the cylindrical maps, latpolar : 
  // latitude where the maps around a point stop in the other hemisphere (radians; view.clip)
  virtual std::vector<glm::vec2> outline (float latmax, float latpolar) const = 0;
  static type typeFromString (std::string str);
protected:
  glm::vec4 par = glm::vec4 (0.0f);
};

class ProjectionXYZ : public Projection
{
public:
  int getType () const override { return Projection::XYZ; }
  bool isPlane () const override { return false; }
  const glm::vec2 map (const glm::vec3 &, float) const override { return glm::vec2 (0.0f, 0.0f); }
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override { return false; }
  std::vector<glm::vec2> outline (float, float) const override { return {}; }
  float scale (const glm::vec3 &) const override { return 1.0f; }
  // 3D : intersection of the line (xa, xb) with the unit sphere
  int unproject (const glm::vec3 & xa, const glm::vec3 & xb, glm::vec3 * xyz) const;
};

class ProjectionLatLon : public Projection
{
public:
  bool isCut () const override { return true; }
  bool followsView () const override { return true; }
  void getLonRange (const glm::vec2 [4], float *, float *) const override;
  int getType () const override { return Projection::LATLON; }
  std::vector<glm::vec2> outline (float, float) const override;
  bool isCylindrical () const override { return true; }
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override { return 1.0f; }
};

class ProjectionMercator : public Projection
{
public:
  bool isCut () const override { return true; }
  bool followsView () const override { return true; }
  void getLonRange (const glm::vec2 [4], float *, float *) const override;
  int getType () const override { return Projection::MERCATOR; }
  std::vector<glm::vec2> outline (float, float) const override;
  bool isCylindrical () const override { return true; }
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override;
};

class ProjectionPolar : public Projection
{
public:
  std::vector<glm::vec2> outline (float, float) const override;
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

// Other maps with a cut, given by functions of the longitude from the central
// meridian and of the latitude

class ProjectionCut : public Projection
{
public:
  bool isCut () const override { return true; }
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  // Equal area
  float scale (const glm::vec3 &) const override { return 1.0f; }
  std::vector<glm::vec2> outline (float, float) const override;
protected:
  // Range of the latitudes of the map
  virtual void getLatRange (float, float * latmin, float * latmax) const;
  virtual const glm::vec2 forward (float dlon, float lat) const = 0;
  virtual bool inverse (const glm::vec2 &, float * dlon, float * lat) const = 0;
};

// X = dlon * factor (lat), Y (lat)
class ProjectionPseudoCylindrical : public ProjectionCut
{
public:
  bool followsView () const override { return true; }
  void getLonRange (const glm::vec2 [4], float *, float *) const override;
protected:
  const glm::vec2 forward (float dlon, float lat) const override 
  { 
    return glm::vec2 (dlon * factor (lat), ordinate (lat)); 
  }
  bool inverse (const glm::vec2 &, float *, float *) const override;
  virtual float factor (float lat) const = 0;
  virtual float ordinate (float lat) const = 0;
  // Latitude of an ordinate in the range of the map
  virtual float latitude (float) const = 0;
};

class ProjectionMollweide : public ProjectionPseudoCylindrical
{
public:
  int getType () const override { return Projection::MOLLWEIDE; }
private:
  float factor (float) const override;
  float ordinate (float) const override;
  float latitude (float) const override;
};

class ProjectionRobinson : public ProjectionPseudoCylindrical
{
public:
  int getType () const override { return Projection::ROBINSON; }
  float scale (const glm::vec3 &) const override;
private:
  float factor (float) const override;
  float ordinate (float) const override;
  float latitude (float) const override;
};

class ProjectionCollignon : public ProjectionPseudoCylindrical
{
public:
  int getType () const override { return Projection::COLLIGNON; }
private:
  float factor (float) const override;
  float ordinate (float) const override;
  float latitude (float) const override;
};

class ProjectionBonne : public ProjectionCut
{
public:
  int getType () const override { return Projection::BONNE; }
  void setParallels (float, float, bool) override;
private:
  const glm::vec2 forward (float, float) const override;
  bool inverse (const glm::vec2 &, float *, float *) const override;
};

// Conformal conic
class ProjectionLambert : public ProjectionCut
{
public:
  int getType () const override { return Projection::LAMBERT; }
  void setParallels (float, float, bool) override;
  float scale (const glm::vec3 &) const override;
  void getLonRange (const glm::vec2 [4], float *, float *) const override;
private:
  void getLatRange (float, float *, float *) const override;
  const glm::vec2 forward (float, float) const override;
  bool inverse (const glm::vec2 &, float *, float *) const override;
};

// Azimuthal equal area
class ProjectionLambertAzimuthal : public Projection
{
public:
  int getType () const override { return Projection::LAMBERT_AZIMUTHAL; }
  std::vector<glm::vec2> outline (float, float) const override;
  void setParallels (float, float, bool) override;
  const glm::vec2 map (const glm::vec3 &, float) const override;
  bool unmap (const glm::vec2 &, float, glm::vec3 *) const override;
  float scale (const glm::vec3 &) const override { return 1.0f; }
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
    copy (ps);
  }
  ProjectionSet & operator= (const ProjectionSet & ps)
  {
    if (this != &ps)
      {
       setup ();
       copy (ps);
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
         if_type (MOLLWEIDE);
         if_type (ROBINSON);
         if_type (COLLIGNON);
         if_type (BONNE);
         if_type (LAMBERT);
         if_type (LAMBERT_AZIMUTHAL);
       }
#undef if_type
     return "";
  }
private:
  static const int nproj = 11;
  int current_ = Projection::XYZ;
  void copy (const ProjectionSet & ps)
  {
    current_ = ps.current_;
    for (int i = 0; i < nproj; i++)
      proj[i]->setParameters (ps.proj[i]->getParameters ());
  }
  void setup ()
  {
     proj[Projection::XYZ        ] = &proj_xyz;
     proj[Projection::POLAR_NORTH] = &proj_polar_north;
     proj[Projection::POLAR_SOUTH] = &proj_polar_south;
     proj[Projection::MERCATOR   ] = &proj_mercator;
     proj[Projection::LATLON     ] = &proj_latlon;
     proj[Projection::MOLLWEIDE  ] = &proj_mollweide;
     proj[Projection::ROBINSON   ] = &proj_robinson;
     proj[Projection::COLLIGNON  ] = &proj_collignon;
     proj[Projection::BONNE      ] = &proj_bonne;
     proj[Projection::LAMBERT    ] = &proj_lambert;
     proj[Projection::LAMBERT_AZIMUTHAL] = &proj_lambert_azimuthal;
  }
  Projection * proj[nproj];
  ProjectionXYZ         proj_xyz;
  ProjectionPolarNorth  proj_polar_north;
  ProjectionPolarSouth  proj_polar_south;
  ProjectionMercator    proj_mercator;
  ProjectionLatLon      proj_latlon;
  ProjectionMollweide   proj_mollweide;
  ProjectionRobinson    proj_robinson;
  ProjectionCollignon   proj_collignon;
  ProjectionBonne       proj_bonne;
  ProjectionLambert     proj_lambert;
  ProjectionLambertAzimuthal proj_lambert_azimuthal;
};



}
