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
#include "glGrib/Buffer.h"

#include <limits>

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
  // What the colour bar shows
  struct source_t
  {
    const Palette * palette = nullptr;
    const FillClasses * classes = nullptr;   // One box per class, with its pattern, instead of the palette
    BufferPtr<float> values;                 // For the histogram
    float valmis = std::numeric_limits<float>::quiet_NaN ();
    std::string title, units;
    float ratio = 1.0f;                      // Width of the window / height
  };
  void update (const source_t &);
  void reSize (const View &) override {}
  Object2D::side_t getSide () const override { return d.opts.side == "right" ? Object2D::RIGHT : Object2D::LEFT; }
private:
  void createLabels (std::vector<float> &, std::vector<float> &, 
                     std::vector<std::string> &, const std::vector<float> &, const bool);
  void updateLinear (const float, const float, std::vector<float> &, 
                     std::vector <float> &, std::vector<std::string> &);
  void updateNonLinear (const float, const float, std::vector<float> &, 
                        std::vector <float> &, std::vector<std::string> &);
  void updateClasses (std::vector<float> &, std::vector <float> &, std::vector<std::string> &);

  // A class (or an interval of a gradient)
  struct class_t
  {
    float lo, hi;                 // Not finite : no limit
    int rank = -1;                // Colour in the palette, or
    int fill = -1;                // class with a pattern
    float s0 = 0.0f, s1 = 1.0f;   // Position along the bar, from 0 to 1
  };
  // Rectangle drawn in one call
  struct rect_t
  {
    float x0, y0, x1, y1;
    int rank = -1, fill = -1;
    OptionColor color = OptionColor (0, 0, 0, 0), outline = OptionColor (0, 0, 0, 0);
  };

  bool isHorizontal () const { return d.opts.direction == "horizontal"; }
  bool isRight () const { return d.opts.side == "right"; }
  bool isBoxes () const { return d.opts.type == "boxes"; }
  std::string number (float) const;
  std::string className (const class_t &) const;
  std::vector<class_t> getClasses (int) const;
  void setLayout (size_t, const std::vector<class_t> &);
  void addSymbol (size_t, float, float, float);
  void addText (const std::string &, float, float, float, StringTypes::align_t, float = 0.0f);
  void addBoxes (const std::vector<class_t> &);
  void addClassLabels (const std::vector<class_t> &);
  void addHistogram (const std::vector<class_t> &);
  void addTitle ();
  void setRect (Program *, const rect_t &) const;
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
    std::vector<String2D<0,0>> texts;
    std::vector<rect_t> rects;
    source_t source;                                // palette and classes : see above
    float xmin, xmax, ymin, ymax;                   // Bar, or area of the boxes
    float bx0, by0, bx1, by1;                       // Everything, for the panel
  } d;
  OpenGLVertexArray<Colorbar> VAID;
};


}
