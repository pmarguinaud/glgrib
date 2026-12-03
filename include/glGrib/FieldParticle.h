#pragma once

#include "glGrib/Field.h"

#include <memory>

namespace glGrib
{

// Wind particles : particles advected on the GPU (compute shader) with fading trails;
// see share/doc/particles/PLAN.md
class FieldParticle : public Field
{
public:
  explicit FieldParticle (const Field::Privatizer) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  FieldParticle (const FieldParticle &) = delete;
  Field::kind getKind () const
  {
    return Field::PARTICLE;
  }
  FieldParticle * clone () const;
  void render (const View &, const OptionsLight &) const override;
  bool useColorBar () const override { return true; }
  int getSlotMax () const override
  {
    return (int)opts.path.size () / 2;
  }
private:
  void update (const View &) const;
  bool defined (const glm::vec3 &) const;
  void setWindUniforms (class Program *) const;

  class gl_object_t
  {
  public:
    ~gl_object_t ();
    GLuint texture = 0;   // Wind
    GLuint vao = 0;       // Empty vertex array, for the trail draws
  };

  struct
  {
    std::shared_ptr<gl_object_t> gl;
    OpenGLBufferPtr<float> state, trail;
    int N = 0, K = 0;
    int nx = 0, ny = 0;
    float lon0 = 0.0f, lat0 = 0.0f, dlon = 0.0f, dlat = 0.0f;
    bool periodic = false;
    std::vector<unsigned char> mask;   // Wind defined (texture points)
    float speedmax = 1.0f;
    mutable unsigned int frame = 0;
  } d;
};

}
