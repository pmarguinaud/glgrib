#pragma once

#include <glm/glm.hpp>
#include "glGrib/OpenGL.h"
#include "glGrib/Font.h"
#include "glGrib/String.h"
#include "glGrib/Options.h"
#include "glGrib/Program.h"
#include "glGrib/View.h"
#include "glGrib/Object.h"

namespace glGrib
{

// Reference arrow of a vector field : an arrow of the reference speed, with its value
class ArrowKey : public Object2D
{
public:
  ArrowKey () : VAID (this) {}
  void setup (const OptionsArrowKey &);
  void setupVertexAttributes () const {}
  void render (const glm::mat4 &) const override;
  const OptionsArrowKey & getOptions () const { return opts; }
  void reSize (const View &) override {}
  // length : length of the arrow (distance on the sphere), speed : its speed,
  // head : head size (fraction of the length), head_min : minimum head size (pixels), width : width of the lines
  // (pixels, 0 : thin lines);
  // length <= 0 : nothing to show
  void update (const View &, float length, float speed, float head, float head_min, float width);
  Object2D::side_t getSide () const override { return Object2D::RIGHT; }
private:
  OptionsArrowKey opts;
  OpenGLVertexArray<ArrowKey> VAID;
  String2D<0,1> label;
  std::string label_str;
  float frac = 0.0f;   // Length of the arrow, fraction of the height of the window
  float hfrac = 0.0f;  // Head size, fraction of the height of the window
  float y0 = 0.0f;     // Ordinate of the arrow, at the centre of a row of pixels
  float aspect = 0.5f; // Aspect ratio of the glyphs of the font
  float width = 0.0f;  // Width of the lines, pixels
  glm::vec2 viewport = glm::vec2 (1.0f, 1.0f);
  float pad = 0.0f;    // Margin around the arrow and its label
};

}
