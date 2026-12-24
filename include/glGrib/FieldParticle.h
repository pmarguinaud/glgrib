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
  // The palette goes from 0 to the maximum speed
  float getPaletteMinValue () const override { return 0.0f; }
  float getPaletteMaxValue () const override { return meta[0].valmax; }
private:
  void update (const View &) const;
  bool defined (const glm::vec3 &) const;
  glm::vec3 toComputational (const glm::vec3 &) const;
  glm::vec3 fromComputational (const glm::vec3 &) const;
  void setWindUniforms (class Program *) const;

  class gl_object_t
  {
  public:
    ~gl_object_t ();
    GLuint texture = 0;   // Wind (lon/lat texture or cube map)
    GLuint vao = 0;       // Empty vertex array, for the trail draws
    GLuint counts[2] = {0, 0};   // Particles per cell (even density), previous and current frames
  };

  struct
  {
    std::shared_ptr<gl_object_t> gl;
    OpenGLBufferPtr<float> state, trail;
    int N = 0, K = 0;
    int G = 0;            // Even density : G x G cells
    int nx = 0, ny = 0;
    float lon0 = 0.0f, lat0 = 0.0f, dlon = 0.0f, dlat = 0.0f;
    bool periodic = false;
    // Cube map on the computational sphere (Gaussian grids) : nf x nf texels per face;
    // computational to geographic : rotation rot, stretching omc2, opc2
    bool cube = false;
    int nf = 0;
    glm::mat3 rot = glm::mat3 (1.0f);
    float omc2 = 0.0f, opc2 = 2.0f;
    std::vector<unsigned char> mask;   // Wind defined (texels)
    float speedmax = 1.0f;
    mutable unsigned int frame = 0;
  } d;
};

}
