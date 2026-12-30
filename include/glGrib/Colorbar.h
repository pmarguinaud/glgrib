#pragma once

#include "glGrib/Palette.h"
#include "glGrib/FillClasses.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "glGrib/OpenGL.h"
#include "glGrib/Font.h"
#include "glGrib/String.h"
#include "glGrib/Options.h"
#include "glGrib/Program.h"

namespace glGrib
{

class Colorbar : public Object2D
{
public:
  Colorbar () : VAID (this) {}
  void setup (const OptionsColorbar &);
  void setupVertexAttributes () const;
  Colorbar & operator= (const Colorbar &);
  void render (const glm::mat4 &) const;
  const OptionsColorbar & getOptions () const { return d.opts; }
  // Classes : one box per class, with its pattern, instead of the palette
  void update (const Palette &, const FillClasses * = nullptr);
  void reSize (const View &) override {}
  Object2D::side_t getSide () const override { return Object2D::LEFT; }
private:
  void createLabels (std::vector<float> &, std::vector<float> &, 
                     std::vector<std::string> &, const std::vector<float> &, const bool);
  void updateLinear (const float, const float, std::vector<float> &, 
                     std::vector <float> &, std::vector<std::string> &);
  void updateNonLinear (const float, const float, std::vector<float> &, 
                        std::vector <float> &, std::vector<std::string> &);
  void updateClasses (std::vector<float> &, std::vector <float> &, std::vector<std::string> &);
  struct
  {
    OptionsColorbar opts;
    OpenGLBufferPtr<unsigned int> elementbuffer;
    int nt;
    std::vector<int> rank2rgba;
    String2D<0,1> label;
    Palette palette;
    FillClasses classes;
    OpenGLBufferPtr<glm::vec4> colorbuffer, patternbuffer;
    std::vector<String2D<0,0>> symbols;
  } d;
  OpenGLVertexArray<Colorbar> VAID;
};


}
