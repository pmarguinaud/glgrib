#pragma once

#include "glGrib/Field.h"

namespace glGrib
{

class FieldIsoFill : public FieldPacked<8>
{
public:
  explicit FieldIsoFill (const Field::Privatizer) : d (this) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  Field::kind getKind () const 
  {
    return Field::ISOFILL;
  }
  FieldIsoFill * clone () const;
  void render (const View &, const OptionsLight &) const override;
  void setupVertexAttributes () const;
  bool useColorBar () const override { return true; }
  int getSlotMax () const override
  {
    return (int)opts.path.size ();
  }
private:

  void setupFragment (const BufferPtr<float> &, const FieldMetadata &, std::vector<float>);
  void renderFragment (const View &, const OptionsLight &) const;

  class _d
  {
  public:
    _d (FieldIsoFill * f) : VAID (f) {}
    // Triangles of the grid, band chosen per fragment
    OpenGLVertexArray<FieldIsoFill> VAID;

    // Values, levels (sorted), colors of the bands
    OpenGLBufferPtr<float> valuebuffer;
    OpenGLBufferPtr<float> levelbuffer;
    OpenGLBufferPtr<glm::vec4> bandcolorbuffer;
    int nlevels = 0;
    float valmis = 0.0f;
  };
  _d d;

};


}
