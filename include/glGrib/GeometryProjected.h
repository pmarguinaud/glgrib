#pragma once

#include "glGrib/Geometry.h"
#include "glGrib/Options.h"
#include "glGrib/Handle.h"

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

namespace glGrib
{

// Regular grid of points on the plane of a map projection : rotated lat/lon (template 1),
// Mercator (10, 13), polar stereographic (20), Lambert conformal conic (30) and Lambert azimuthal
// equal area (140), on a sphere or on an ellipsoid. The grid is placed by its first point.
//
// Points are numbered row by row, from the top of the plane (largest y) to its bottom, each row
// by increasing x; see Scanning. The coordinates are always computed by the CPU, in double
// precision (gencoords.on has no effect).

class GeometryProjected : public Geometry
{
public:

  // Map projection, in double precision; angles in radians, lengths in units of the radius (or of
  // the semi-major axis) of the Earth
  class Projection
  {
  public:
    virtual ~Projection () {}
    // (lon, lat) to (x, y) and back
    virtual glm::dvec2 map (const glm::dvec2 &) const = 0;
    virtual glm::dvec2 unmap (const glm::dvec2 &) const = 0;
    // (x, y) to coordinates where angles are kept, and back : the same when the projection is conformal
    virtual glm::dvec2 conformal (const glm::dvec2 & xy) const { return xy; }
    virtual glm::dvec2 unconformal (const glm::dvec2 & c) const { return c; }
    // Are the axes of the conformal coordinates parallel to those of the plane ?
    virtual bool sameAxes () const { return true; }
    // x is a longitude, with a period of 2 pi
    virtual bool cylindrical () const { return false; }
  };

  explicit GeometryProjected (HandlePtr);
  static bool handles (long int gridDefinitionTemplateNumber);

  void setup (HandlePtr, const OptionsGeometry &) override;
  bool isEqual (const Geometry &) const override;
  void getPointNeighbours (int, std::vector<int> *) const override;
  int latlon2index (float, float) const override;
  void index2latlon (int, float *, float *) const override;
  int size () const override;
  void applyNormScale (glGrib::BufferPtr<float> &) const override {}
  void applyUVangle (glGrib::BufferPtr<float> &) const override;
  bool followsUVRelativeToGrid () const override { return true; }
  bool isConformal () const override { return proj->sameAxes (); }
  void applyConformalAngle (glGrib::BufferPtr<float> &) const override;
  float sample (std::vector<int> &, const int) const override;
  void sampleStep (std::vector<int> &, const int) const override;
  void sampleTriangle (BufferPtr<unsigned char> &, const unsigned char, const int) const override;
  float resolution (int = 0) const override;
  void getTriangleVertices (int, int [3]) const override;
  void getTriangleNeighbours (int, int [3], int [3], glm::vec3 [3]) const override;
  void getTriangleNeighbours (int, int [3], int [3], glm::vec2 [3]) const override;
  bool triangleIsEdge (int) const override;
  int getTriangle (float, float) const override;
  const glm::vec2 xyz2conformal (const glm::vec3 &) const override;
  const glm::vec3 conformal2xyz (const glm::vec2 &) const override;
  const glm::vec2 conformal2latlon (const glm::vec2 &) const override;
  void fixPeriodicity (const glm::vec2 &, glm::vec2 *, int) const override;
  float getLocalMeshSize (int) const override;
  void getView (View *) const override;

private:
  const std::string md5 () const override;
  LonLatBox computeLonLatBox () const override;
  void setupCoordinates ();
  void setupFrame ();
  void setupTriangles ();

  // Plane coordinates of a point of the grid; i and j may be fractional
  glm::dvec2 gridXY (double i, double j) const
  {
    return glm::dvec2 (x0 + i * dx, y0 - j * dy);
  }
  glm::dvec2 gridLonLat (double i, double j) const
  {
    return proj->unmap (gridXY (i, j));
  }
  glm::dvec3 gridXYZ (double i, double j) const;
  // Fractional column and row of a point; false when it cannot be mapped
  bool lonlat2ij (const glm::dvec2 &, double *, double *) const;
  // Conformal coordinates of a point of the plane, in meshes from the centre of the grid
  glm::dvec2 toConformal (const glm::dvec2 &) const;
  glm::dvec2 fromConformal (const glm::dvec2 &) const;
  void applyAngle (BufferPtr<float> &, bool) const;
  // Cells in a row
  int cells () const { return periodic ? Nx : Nx - 1; }
  // Corners of the cell of a triangle; returns whether it is the first triangle of the cell
  bool cell (int, int *, int *, int [4]) const;
  void neighbours (int, int [3], int [3], int [3], int [3]) const;

private:
  std::shared_ptr<const Projection> proj;
  std::vector<double> key;      // Everything which defines the grid
  int Nx = 0, Ny = 0;
  double x0 = 0.0, y0 = 0.0;    // First point (top left)
  double dx = 0.0, dy = 0.0;    // Mesh, positive
  glm::dvec2 center;            // Centre of the grid, conformal coordinates
  bool periodic = false;
};

}
