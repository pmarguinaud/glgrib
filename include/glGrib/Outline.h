#pragma once

#include "glGrib/Object.h"
#include "glGrib/Options.h"

#include <glm/glm.hpp>
#include <vector>

namespace glGrib
{

// Outline of the map : edge of the plane projections, horizon of the globe. It depends on the
// view, and is computed again at each frame
class Outline : public Object3D
{
public:
  Outline () : VAID (this) {}
  void setup (const OptionsOutline &);
  void render (const View &, const OptionsLight &) const override;
  void reSize (const View &) override {}
  const OptionsOutline & getOptions () const { return opts; }
  float getScale () const override { return opts.scale; }
  void setupVertexAttributes () const;
private:
  const bool & getVisibleRef () const override
  {
    return opts.visible.on;
  }
  OptionsOutline opts;
  mutable std::vector<glm::vec3> points;
  mutable OpenGLBufferPtr<glm::vec3> buffer;
  mutable OpenGLVertexArray<Outline> VAID;
};

}
