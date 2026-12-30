#pragma once

#include "glGrib/Field.h"
#include "glGrib/View.h"

namespace glGrib
{

class FieldVector : public FieldPacked<8>
{
public:
  explicit FieldVector (const Field::Privatizer) : scalar (this), vector (this) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  FieldVector (const FieldVector &) = delete;

  using T = typename FieldPackingType<8>::type;
  
  Field::kind getKind () const 
  {
    return Field::VECTOR;
  }
  FieldVector * clone () const;
  void renderArrow (const View &, const OptionsLight &) const;
  void renderNorms (const View &, const OptionsLight &) const;
  void render (const View &, const OptionsLight &) const override;
  void reSample (const View &);
  void toggleShowVector () { opts.vector.arrow.on = ! opts.vector.arrow.on; }
  void toggleShowNorm () { opts.vector.norm.on = ! opts.vector.norm.on; }
  void reSize (const View &) override;
  float getNormedMinValue () const override
  {
    std::vector<float> val = getMinValue ();
    return val[0];
  }
  float getNormedMaxValue () const override
  {
    std::vector<float> val = getMaxValue ();
    return val[0];
  }
  bool useColorBar () const override { return true; }
  // Colours from another field : its palette, unless the norm is drawn
  const Palette & getPalette () const override
  {
    return (d.packed_c.empty () || opts.vector.norm.on) ? palette : d.palette_c;
  }
  // Length of an arrow of the reference speed (distance on the sphere), and that speed
  float getArrowLength () const { return d.vscale; }
  float getArrowRef () const 
  { 
    return opts.vector.arrow.ref > 0.0f ? opts.vector.arrow.ref : getNormedMaxValue (); 
  }
  int getSlotMax () const override
  {
    return (int)opts.path.size () / 2;
  }
private:
  
  enum
  {
    SCALAR=0,
    VECTOR=1
  };
  template <int N>
  class field_t
  {
  public:
    explicit field_t (FieldVector * f) : field (f), VAID (this) {}
    field_t & operator= (const field_t & s)
    {   
      if (this != &s) 
        VAID = s.VAID;
      return *this;
    }   
    void setupVertexAttributes () const;
    void render (const glGrib::View &, const glGrib::OptionsLight &) const;
    FieldVector * field;
    // Filled arrow heads, kinds 1 and 2 (vector_t)
    OpenGLElements elements {{2, 1, 6, 2, 3, 4}, {0, 2, 1}};
    OpenGLVertexArray<field_t> VAID;
  };  
  using scalar_t = field_t<SCALAR>;
  using vector_t = field_t<VECTOR>;
  friend class field_t<SCALAR>;
  friend class field_t<VECTOR>;
  // Arrows kept by sample : copied to compact buffers, one instance per arrow
  void compact (const std::vector<int> &);
  void loadColors (Loader *);
  struct
  {
    OpenGLBufferPtr<T> buffer_n;            // Norm (norm field, height)
    std::vector<T> packed_n, packed_d;      // Norm and direction, packed, on the CPU
    std::vector<T> packed_h;                // Height, if it is not the norm
    std::vector<float> packed_c;            // Values of the colours, packed (vector.color.path)
    float min_c = 0.0f, max_c = 0.0f;       // Their range
    Palette palette_c;
    float vscale;
    int nkept = 0;                          // Number of arrows kept
    OpenGLBufferPtr<unsigned int> buffer_k; // Their grid point indices
    OpenGLBufferPtr<T> buffer_nk, buffer_dk;// Their norm and direction
    OpenGLBufferPtr<T> buffer_hk;           // Their height (if any)
    OpenGLBufferPtr<float> buffer_vk;       // Values of their colours (if any)
    OpenGLBufferPtr<float> buffer_ck;       // Their coordinates (if the geometry stores them)
  } d;
  scalar_t scalar;
  vector_t vector;
};


}
