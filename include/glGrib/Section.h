#pragma once

#include "glGrib/GeoPoints.h"
#include "glGrib/Object.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include "glGrib/Palette.h"
#include "glGrib/String.h"

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

namespace glGrib
{

class Field;

// Values of a vertical section, in the units of the axes; made by FieldVertical, drawn by Section.
// Missing values, unknown heights and points between two pieces are NaN
class SectionData
{
public:
  // An arc of great circle (radians)
  struct leg_t
  {
    float lon1, lat1, lon2, lat2;
    double length;   // km
    double start;    // Distance from the beginning of the part (km)
    int part;        // Legs which follow each other make a part
  };
  std::vector<leg_t> legs;
  int Nx = 0, Nz = 0;
  std::vector<int> leg;                        // Nx : leg of each point; -1 : between two pieces
  std::vector<float> x;                        // Nx : distance from the beginning of the part (km)
  std::vector<float> values;                   // Nx * Nz, level after level
  std::vector<float> pressure, height;         // Nx * Nz, hPa and km
  std::vector<float> gpressure, gheight;       // Nx : ground; empty if it is not known
  bool pressureLevels = false;                 // All the levels are given by their pressure
};

// Panel of a vertical section : distance along the section, and pressure or height
class Section : public Object2D
{
public:
  // Path of the section on the map
  class Path : public Object3D
  {
  public:
    void setup (const OptionsSection &, const SectionData &);
    void render (const View &, const OptionsLight &) const override;
    void reSize (const View &) override {}
    float getScale () const override { return 1.0f; }
  private:
    const bool & getVisibleRef () const override { return visible_; }
    bool visible_ = true;
    GeoTracks tracks;
  };

  Section () {}
  Section & operator= (const Section &);
  void setup (const OptionsSection &);
  // field : a vertical section, or nullptr (nothing is drawn)
  void update (const Field * field, const View &);
  void render (const glm::mat4 &) const override;
  void reSize (const View &) override {}
  Object2D::side_t getSide () const override { return Object2D::LEFT; }
  const OptionsSection & getOptions () const { return opts; }
  const Path & getPath () const { return path; }

private:
  // Triangles of one colour, or coloured by the palette; x, y (heights of the window), value
  class mesh_t
  {
  public:
    mesh_t () : VAID (this) {}
    mesh_t (const mesh_t &) = delete;
    void setupVertexAttributes () const;
    std::vector<glm::vec3> vertices;
    std::vector<unsigned int> indices;
    void addRect (float, float, float, float);
    void upload ();
    bool palette = false, clip = false;
    OptionColor color;
    int count = 0;
    OpenGLBufferPtr<glm::vec3> vertexbuffer;
    OpenGLBufferPtr<unsigned int> elementbuffer;
    OpenGLVertexArray<mesh_t> VAID;
  };
  typedef std::shared_ptr<mesh_t> mesh_p;

  struct tick_t
  {
    float pos;          // Window
    std::string label;
  };

  void build (const SectionData &, const std::string &);
  mesh_p newMesh (const OptionColor &, bool = false);

  OptionsSection opts;
  Path path;
  std::shared_ptr<const SectionData> data;   // What is drawn
  Palette palette;
  std::string title;
  int width = 0, height = 0;                 // Window (pixels)
  glm::vec4 box;                             // Inside of the frame : xmin, ymin, xmax, ymax
  std::vector<mesh_p> meshes;
  std::vector<String2D<0,0>> texts;
};

}
