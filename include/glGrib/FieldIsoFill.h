#pragma once

#include "glGrib/Field.h"
#include "glGrib/FillClasses.h"
#include "glGrib/GridSymbols.h"

namespace glGrib
{

class FieldIsoFill : public Field
{
public:
  explicit FieldIsoFill (const Field::Privatizer) : d (this) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  Field::kind getKind () const 
  {
    return Field::ISOFILL;
  }
  FieldIsoFill * clone () const;
  void setScale (float s) override { Field::setScale (s); d.symbols.setScale (s); }
  void render (const View &, const OptionsLight &) const override;
  void renderFront (const View &, const OptionsLight &) const override;
  void setupVertexAttributes () const;
  bool useColorBar () const override { return true; }
  const FillClasses * getFillClasses () const override { return d.classes.empty () ? nullptr : &d.classes; }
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
    // Patterns and symbols of the bands (isofill.pattern.on, isofill.symbol.on, otherwise empty)
    FillClasses classes;
    OpenGLBufferPtr<glm::vec4> bandpatternbuffer;
    GridSymbols symbols;
    int nlevels = 0;
    float valmis = 0.0f;
  };
  _d d;

};


}
