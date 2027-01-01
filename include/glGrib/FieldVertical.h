#pragma once

#include "glGrib/Field.h"
#include "glGrib/Section.h"

#include <memory>

namespace glGrib
{

class FieldVertical : public Field
{
public:
  explicit FieldVertical (const Field::Privatizer) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  Field::kind getKind () const 
  {
    return Field::VERTICAL;
  }
  FieldVertical * clone () const;
  void render (const View &, const OptionsLight &) const override;
  void renderFront (const View &, const OptionsLight &) const override {} // No labels
  bool useColorBar () const override { return true; }
  int getSlotMax () const override
  {
    return 1;
  }
  void setupVertexAttributes () const;
  void reSize (const View &) override {}
  // Distances, pressures, heights and values, for the panel (--section)
  std::shared_ptr<const SectionData> getSectionData () const { return section; }
  FieldVertical (const FieldVertical &) = delete;
private:
  // Source of the heights of the levels
  enum height_mode
  {
    HEIGHT_UNIFORM,  // k x dz (Earth radii)
    HEIGHT_CONSTANT, // list of heights (Earth radii)
    HEIGHT_LEVEL,    // from the GRIB level of each file (one height per level)
    HEIGHT_FIELD,    // from geopotential or height fields (one height per point and level)
  };
  height_mode heightMode = HEIGHT_UNIFORM;
  float dz = 0.05f; // Uniform height step (Earth radii)

  int numberOfPoints;
  unsigned int numberOfTriangles;
  int Nx = -1, Nz = -1;
  std::shared_ptr<const SectionData> section;

  class vertical_vaid
  {
  public:
    vertical_vaid () : VAID (this) {}
    OpenGLBufferPtr<float> lonlatbuffer;
    OpenGLBufferPtr<float> valuesbuffer;
    OpenGLBufferPtr<float> heightbuffer;
    OpenGLElements elements {{0, 1, 2, 1, 2, 3}};
    OpenGLVertexArray<vertical_vaid> VAID;
    void setupVertexAttributes () const;
  };

  vertical_vaid d;
};


}
