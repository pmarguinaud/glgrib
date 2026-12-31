#pragma once

#include "glGrib/OpenGL.h"
#include "glGrib/Program.h"
#include "glGrib/Options.h"
#include "glGrib/Projection.h"

#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>

namespace glGrib
{

// Coordinates :
// - geographic : unit vector, x towards (0E,0N), z towards the North pole
// - frame : geographic stretched (Schmidt, view.zoom) and rotated (view.trans)
// - XYZ : the frame is seen by a 3D camera
// - plane projections : the frame is projected on the map (X, Y), in Earth radii;
//   the map lies in the plane x = 0 of the 3D world, at (x, X, Y), x being used
//   for the depth only; a 2D affine transform maps (X, Y) to the screen
class View
{
public:
  enum transform_type
  {
    PERSPECTIVE=0,
    ORTHOGRAPHIC=1,
  };

  static transform_type typeFromString (std::string);

  void setMVP (Program *) const;
  void delMVP (Program *) const;
  void calcMVP ();
  void calcCoordm ();
  void setViewport (int, int);
  const glm::vec3 project (const glm::vec3 & xyz) const
  {
    return glm::project (xyz, view * model, projection, viewport);
  }
  const glm::vec3 unproject (const glm::vec3 & xyz) const
  {
    return glm::unProject (xyz, view * model, projection, viewport);
  }

  int getLatLonFromScreenCoords (float, float, float *, float *) const;
  int getScreenCoordsFromLatLon (float *, float *, float, float) const;
  int getScreenCoordsFromXYZ (float *, float *, const glm::vec3 &) const;
  // A point of the sphere faces the camera (always true for plane projections)
  bool isOnVisibleSide (const glm::vec3 &) const;
  // XYZ : (n, c) such that a point p of the unit sphere is hidden by the sphere if dot (p, n) < c
  glm::vec4 getFarSidePlane () const;
  // Closed line around the map, in the coordinates of MVP : edge of the plane projections, horizon
  // of the sphere of radius scale; empty if the camera is inside the sphere
  std::vector<glm::vec3> getOutline (float scale) const;
  int getXYZFromScreenCoords (float, float, glm::vec3 *) const;
  float pixelToDistAtNadir (float) const;
  float fracToDistAtNadir (float) const;

  void nextProjection ()
  {
    ps.next ();
    opts.projection = ps.currentName ();
    resetMeridian ();
  }
  Projection * getProjection () const { return ps.current (); }
  bool isPlane () const { return ps.current ()->isPlane (); }

  int getWidth () const { return width; }
  int getHeight () const { return height; }

  void toggleTransformType ();

  void setup (const OptionsView &);

  const glm::mat4 & getMVP () const { return MVP; }

  const OptionsView & getOptions () const { return opts; }
  void setOptions (const OptionsView &);
  float getRatio () const { return (float)width/(float)height; }
  void calcZoom ();

  // Plane projections : the orientation of polar projections is taken from the
  // centre of the view when this method is called (unless view.meridian.on)
  void resetMeridian ();

  // Move the centre of the view by (dx, dy) steps
  void move (OptionsView *, int, int) const;

  // Plane projections : several passes are needed to draw objects across the
  // cut of the map
  int getNumberOfPasses () const;
  // Maps with a cut : pass p draws a band of longitudes (see View::setMVP); it is
  // skipped when this band is not in the window
  bool isPassNeeded (int p) const;
  void setPass (int p) const { pass = p; }
  int getPass () const { return pass; }
  void enableClipping () const;
  void disableClipping () const;

  // Geographic coordinates <-> frame of the projection
  const glm::vec3 toFrame (const glm::vec3 &) const;
  const glm::vec3 fromFrame (const glm::vec3 &) const;

private:
  const glm::mat3 & getCoordm () const;
  void calcMVPPlane ();
  float getHalfHeight0 () const;
  // Limits of the plane projections (radians) : latitude of the cylindrical maps, latitude in the
  // other hemisphere of the maps around a point
  float getClipLat () const;
  float getClipPolar () const;
  OptionsView opts;
  int width = 1, height = 1;
  ProjectionSet ps;
  glm::mat4 model, view, projection, MVP;
  glm::mat3 zoom_roti, zoom_rotd;
  glm::vec4 viewport;
  glm::mat3 coordm = glm::mat3 (1.0f);

  // Plane projections
  float lonc = 0.0f;                 // Central meridian (radians, frame)
  float kc = 1.0f;                   // Scale factor at the centre of the view
  float halfHeight = 1.0f;           // Half height of the window, map units
  glm::vec2 centre = glm::vec2 (0.0f);
  float dlonminWindow = -1.0e+6f, dlonmaxWindow = +1.0e+6f; // Longitudes from the central meridian shown by the window
  glm::vec2 ndc2map = glm::vec2 (1.0f, 0.0f);         // Offset in normalized device units -> X offset
  float anchorLon = 0.0f, anchorLat = 0.0f; // Sets the meridian of polar projections
  mutable int pass = 0;
};


}
